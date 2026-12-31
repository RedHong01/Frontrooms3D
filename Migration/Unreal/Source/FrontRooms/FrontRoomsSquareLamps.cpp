#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsLampSpecialMaterials.h"

#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

namespace FrontRoomsSquareLamps
{
    namespace
    {
        TAutoConsoleVariable<int32> CVarSquare(TEXT("FrontRooms.Lamps.Square"), 1,
            TEXT("1 hangs two square lamps over every cell below the tall halls that has a troffer. 0 hangs the long lamp.\n")
            TEXT("The map follows at once, a title room when it is built."));
        TAutoConsoleVariable<float> CVarBounce(TEXT("FrontRooms.Lamps.SquareBounce"), .4f,
            TEXT("Share of a traced square lamp's light that bounces. 1 is all of it."));

        template<class T>
        T* LoadPart(const TCHAR* Path)
        {
            return LoadObject<T>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        bool HasPair(const ULightComponent& Light)
        {
            const auto* Function = Cast<UMaterialInstanceDynamic>(Light.LightFunctionMaterial);
            FLinearColor Pair;
            return Function && Function->GetVectorParameterValue(FunctionParameter, Pair) && Pair.R > 0.f;
        }

        /** Both lenses' light, for one candela, before the range takes its part. A lens behind the surface gives none. */
        float Lenses(const FVector3f& D, const FVector3f& Normal)
        {
            const float HalfOffset = FunctionPair.R, Y = D.Y + FunctionPair.B;
            float Sum = 0.f;
            for (const float Z : {D.Z - HalfOffset, D.Z + HalfOffset})
            {
                const float Inv = FMath::InvSqrt(D.X * D.X + Y * Y + Z * Z + .12f);
                const float Cosine = FMath::Clamp(Y * Inv, 0.f, 1.f);
                Sum += .5f * 1.274f * FMath::Pow(Cosine, 1.25f) * Inv * Inv * Inv * FMath::Max(Normal.Dot(FVector3f(D.X, Y, Z)), 0.f);
            }
            return Sum;
        }

        /** The share of it that the spot carries. It fades over the last three degrees of the cone. */
        float InCone(const FVector3f& D)
        {
            return FMath::SmoothStep(.156434f, .207912f, D.Y * FMath::InvSqrt(FMath::Max(D.SizeSquared(), 1e-4f)));
        }
    }

    float FogShare()
    {
        return ConeFlux / (Headroom * (1.f - FMath::Cos(FMath::DegreesToRadians(OuterDegrees))));
    }

    void SetCone(USpotLightComponent& Light, bool bPair)
    {
        Light.SetOuterConeAngle(OuterDegrees);
        Light.SetInnerConeAngle(bPair ? PairInnerDegrees : InnerDegrees);
        Light.SetAffectTranslucentLighting(!bPair);
    }

    void SetFunction(UMaterialInstanceDynamic& Function, bool bPair)
    {
        FLinearColor Baked;
        if (!Function.Parent || !Function.Parent->GetVectorParameterValue(FunctionParameter, Baked)) return;
        Function.SetVectorParameterValue(FunctionParameter, bPair ? FunctionPair : FLinearColor::Transparent);
    }

    bool DrawsPair(const ULightComponent& Light)
    {
        static const IConsoleVariable* const Functions = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LightFunctionQuality"));
        return (!Functions || Functions->GetInt() > 0) && HasPair(Light);
    }

    float CandelaShare(const ULightComponent& Light)
    {
        return DrawsPair(Light) ? Headroom : 1.f;
    }

    void BindPair(USpotLightComponent& Light)
    {
        if (auto* Function = Cast<UMaterialInstanceDynamic>(Light.LightFunctionMaterial)) SetFunction(*Function, true);
        MatchCone(Light);
    }

    void MatchCone(USpotLightComponent& Light)
    {
        if (HasPair(Light)) SetCone(Light, DrawsPair(Light));
    }

    FKit LoadKit()
    {
        using namespace FrontRoomsLampSpecialMaterials;
        FKit Kit;
        Kit.Lens = LoadPart<UStaticMesh>(TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11/Troffer_L11_Lens.Troffer_L11_Lens"));
        if (!Kit.Lens) return Kit;
        Kit.HousingNear = LoadPart<UStaticMesh>(
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11/Troffer_L11_Housing_L0.Troffer_L11_Housing_L0"));
        Kit.HousingFar = LoadPart<UStaticMesh>(
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11/Troffer_L11_Housing_L1.Troffer_L11_Housing_L1"));
        Kit.LensMaterial = LoadPart<UMaterialInterface>(
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L11_Lens.M_Troffer_L11_Lens"));
        Kit.Soil = LoadMesh(EPart::SquareSoil);
        Kit.SoilMaterial = LoadMaterial(EPart::SquareSoil);
        return Kit;
    }

    bool Enabled()
    {
        if (CVarSquare.GetValueOnAnyThread() == 0) return false;   // the title's rooms are also read on a worker
        static const bool bComplete = LoadKit().IsComplete();
        return bComplete;
    }

    float TracedBounce()
    {
        return FMath::Clamp(CVarBounce.GetValueOnGameThread(), 0.f, 1.f);
    }

    void ApplyRenderLimits(bool bPairs)
    {
        const auto Find = [](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name); };
        static IConsoleVariable* const Limits[] = {
            Find(TEXT("r.LumenScene.DirectLighting.MaxLightsPerTile")), Find(TEXT("r.MegaLights.MaxShadingWeight"))};
        static const IConsoleVariable* const Quality = Find(TEXT("sg.GlobalIlluminationQuality"));
        static const FName Tag(TEXT("FrontRooms.Lamps.Square"));
        static int32 Applied = INDEX_NONE;
        // The quality level sets the limits for single lamps.
        const int32 Wanted = bPairs ? FMath::Max(Quality ? Quality->GetInt() : 0, 0) : INDEX_NONE;
        if (Wanted == Applied) return;
        Applied = Wanted;
        for (IConsoleVariable* Limit : Limits)
        {
            if (!Limit) continue;
            Limit->Unset(ECVF_SetByGameSetting, Tag);
            if (bPairs && (Limit->GetFlags() & ECVF_SetByMask) <= ECVF_SetByGameSetting)
                Limit->Set(2.f * Limit->GetFloat(), IConsoleVariable::FSetContext(ECVF_SetByGameSetting, Tag));
        }
    }

    float Share(const FVector3f& ToLight, const FVector3f& Normal)
    {
        const float InvDistance = FMath::InvSqrt(FMath::Max(ToLight.SizeSquared(), 1e-4f));
        const float One = FMath::Max(Normal.Dot(ToLight) * InvDistance, .02f) * InvDistance * InvDistance;
        return FMath::Clamp(Lenses(ToLight, Normal) * InCone(ToLight) / (One * Headroom), 0.f, 1.f);
    }

    float Strip(const FVector3f& ToLight, const FVector3f& Normal, float RangeMetres)
    {
        const FVector3f& D = ToLight;
        const float Across = D.X * D.X + D.Z * D.Z, Lift = FunctionPair.B, Height = FunctionPair.A;
        if (Normal.Y <= -.95f || Across >= 36.f || D.Y <= -.1f || D.Y >= Height) return 0.f;
        const float Window = FMath::Square(FMath::Clamp(1.f - FMath::Square(D.SizeSquared() / FMath::Square(RangeMetres)), 0.f, 1.f));
        return FMath::Min(Lenses(D, Normal) * Window, 1.f) * (1.f - InCone(D)) * FMath::Clamp((Height - D.Y - Lift) * 4.f, 0.f, 1.f) *
            FMath::Clamp((36.f - Across) / 14.f, 0.f, 1.f);
    }

    FReach PaintedLight(const UWorld& World, const FVector& At, const AActor* Through)
    {
        FReach Reach;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsPaintedLight), false, Through);
        for (TObjectIterator<USpotLightComponent> It; It; ++It)
        {
            const auto& Light = **It;
            const FVector To = Light.GetComponentLocation() - At;
            const float Far = static_cast<float>(To.SizeSquared() / FMath::Square(FMath::Max(double(Light.AttenuationRadius), 1.)));
            if (Far >= 1.f || Light.GetWorld() != &World || !Light.IsRegistered() || !Light.IsVisible() || Light.Intensity <= 0.f ||
                !DrawsPair(Light)) continue;
            // The light function's value times the spot's own light, for a surface that faces the lamp.
            const FVector3f D(To.Y * .01, To.Z * .01, To.X * .01);
            const float Share = Lenses(D, D.GetSafeNormal()) * InCone(D) * FMath::Square(1.f - FMath::Square(Far));
            if (Share <= 0.f || World.LineTraceTestByChannel(At, At + To * .97, ECC_Visibility, Query)) continue;
            constexpr float SquareCmPerMetre = 1e4f;
            const FLinearColor Sent = Light.GetColoredLightBrightness() * (Share / (Headroom * SquareCmPerMetre * UE_PI));
            Reach.Sum += Sent;
            Reach.Pull += To.GetSafeNormal() * Sent.GetLuminance();
        }
        return Reach;
    }

#if WITH_EDITOR
    // The engine multiplies a light function by the spot's own candela over the squared distance, the surface's cosine and the range
    // window. Dividing them out here leaves the pair's light. pair is FunctionPair.
    const TCHAR* const ShaderText = TEXT(R"FR(
struct FSquarePair
{
    // Both lenses' light against the surface, for one candela. A lens behind the surface gives none.
    float Lenses(float3 d, float3 n, float4 pair)
    {
        float y = d.y + pair.z;
        float2 z = d.z + float2(-pair.x, pair.x);
        float2 inv = rsqrt(d.x * d.x + y * y + z * z + .12);
        float2 c = saturate(y * inv);
        float2 fall = c * sqrt(sqrt(c)) * inv * inv * inv;
        return .5 * 1.274 * dot(fall, max(n.x * d.x + n.y * y + n.z * z, 0.0));
    }

    // The share of it that the spot carries: all of it up to three degrees from the cone's edge.
    float InCone(float3 d)
    {
        float cone = saturate((d.y * rsqrt(max(dot(d, d), 1e-4)) - .156434) / (.207912 - .156434));
        return cone * cone * (3.0 - 2.0 * cone);
    }

    float Share(float3 d, float3 n, float4 pair)
    {
        float invDistance = rsqrt(max(dot(d, d), 1e-4));
        float one = max(dot(n, d) * invDistance, .02) * invDistance * invDistance;
        return saturate(Lenses(d, n, pair) * InCone(d) / (one * pair.y));
    }

    // What the cone leaves out of the strip below the ceiling, soft at the strip's lower edge and at its farthest lamps.
    float Strip(float3 d, float3 n, float4 pair, float inverseRange2)
    {
        float across = dot(d.xz, d.xz);
        if (n.y <= -.95 || across >= 36.0 || d.y <= -.1 || d.y >= pair.w) return 0.0;
        float q = dot(d, d) * inverseRange2;
        float window = saturate(1.0 - q * q);
        return saturate(Lenses(d, n, pair) * window * window) * (1.0 - InCone(d)) * saturate((pair.w - d.y - pair.z) * 4.0) *
            saturate((36.0 - across) / 14.0);
    }

    // The normal the surface is shaded with. Only the deferred pass has it; elsewhere the surface is taken to face the lamp.
    float3 Normal(float4 screenPosition, float3 d)
    {
#if PIXELSHADER && SHADING_PATH_DEFERRED && !INJECTION_PIXEL_SHADER && !defined(LIGHT_FUNCTION_ATLAS)
        float2 uv = ScreenPositionToBufferUV(screenPosition);
        float3 n = DecodeNormal(Texture2DSampleLevel(SceneTexturesStruct.GBufferATexture, SceneTexturesStruct_GBufferATextureSampler, uv, 0).xyz).yzx;
        return n * rsqrt(max(dot(n, n), 1e-6));
#else
        return d * rsqrt(max(dot(d, d), 1e-6));
#endif
    }

    // One lamp keeps its own light: pair is zero for it.
    float Light(float3 d, float4 screenPosition, float4 pair)
    {
        return pair.x > 0.0 ? Share(d, Normal(screenPosition, d), pair) : 1.0;
    }
};
)FR");
#endif

#if WITH_DEV_AUTOMATION_TESTS
    FForTest::FForTest(bool bSquare) : Before(CVarSquare.GetValueOnGameThread())
    {
        CVarSquare->Set(bSquare ? 1 : 0, ECVF_SetByConsole);
    }

    FForTest::~FForTest()
    {
        CVarSquare->Set(Before, ECVF_SetByConsole);
    }
#endif
}
