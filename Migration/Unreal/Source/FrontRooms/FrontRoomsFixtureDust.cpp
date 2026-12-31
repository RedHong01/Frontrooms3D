#include "FrontRoomsFixtureDust.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/VolumeTexture.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTwoSidedSign.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsFixtureDust
{
    namespace
    {
        constexpr TCHAR MaterialPackage[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_FrontRoomsFixtureDust");
        constexpr TCHAR MaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_FrontRoomsFixtureDust.M_FrontRoomsFixtureDust");
        constexpr double Length = 1.7;
        constexpr double Tail = 2.2 * (0.05 + .24 * Length);

        // How thick the lit dust under a lamp is, and how much of it comes and goes in clouds. The owner chose it softer than
        // the original's .1 and .8, which hung round the lamps like smoke.
        void ShowLook(IConsoleVariable*);
        TAutoConsoleVariable<float> CVarDensity(TEXT("FrontRooms.LampDust.Density"), .07f,
            TEXT("Thickness of the lit dust under a lamp."), FConsoleVariableDelegate::CreateStatic(&ShowLook));
        TAutoConsoleVariable<float> CVarClouds(TEXT("FrontRooms.LampDust.Clouds"), .4f,
            TEXT("Share of the dust under a lamp that comes and goes in clouds; 0 is an even haze."),
            FConsoleVariableDelegate::CreateStatic(&ShowLook));

        void SetLook(UMaterialInstanceDynamic& Instance)
        {
            Instance.SetVectorParameterValue(TEXT("DustLook"), FLinearColor(FMath::Max(CVarDensity.GetValueOnGameThread(), 0.f),
                FMath::Clamp(CVarClouds.GetValueOnGameThread(), 0.f, 1.f), 0.f, 0.f));
        }

        void ShowLook(IConsoleVariable*)
        {
            if (!UObjectInitialized()) return;
            for (TObjectIterator<UMaterialInstanceDynamic> It; It; ++It)
                if (It->Parent && It->Parent->GetPathName() == MaterialPath) SetLook(**It);
        }
    }

    UStaticMeshComponent* Create(AActor& Owner, USceneComponent& Parent, FVector LensLocal, FLinearColor Tint,
        FVector2D SourceLensMetres, FVector2D LensHalfMetres, int32 SeedOffset)
    {
        UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, MaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        if (!Source || !Cube) return nullptr;

        // Unity X/Z become UE Y/X; the 100 cm box encloses the actual shaft profile.
        auto* Volume = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Volume);
        Volume->SetupAttachment(&Parent);
        Volume->SetMobility(EComponentMobility::Movable);
        Volume->SetRelativeLocation(LensLocal - FVector(0.0, 0.0, Length * 50.0));
        Volume->SetRelativeScale3D(FVector(2.0 * (LensHalfMetres.X + Tail), 2.0 * (LensHalfMetres.Y + Tail), Length));
        Volume->SetStaticMesh(Cube);
        Volume->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Volume->SetCastShadow(false);
        Volume->SetCanEverAffectNavigation(false);
        Volume->bAffectDistanceFieldLighting = false;
        Volume->bVisibleInRayTracing = false;
        auto* Instance = UMaterialInstanceDynamic::Create(Source, Volume);
        const int32 Seed = (FMath::FloorToInt(SourceLensMetres.X * 7.31) * 31 +
            FMath::FloorToInt(SourceLensMetres.Y * 5.17) * 17 + SeedOffset) & 255;
        const auto Quantize = [](float Value, int32 Steps)
        {
            return static_cast<float>(FMath::RoundToInt(FMath::Clamp(Value, 0.f, 1.f) * Steps)) / Steps;
        };
        Instance->SetVectorParameterValue(TEXT("DustTintSeed"),
            FLinearColor(Quantize(Tint.R, 31), Quantize(Tint.G, 63), Quantize(Tint.B, 31), static_cast<float>(Seed)));
        Instance->SetVectorParameterValue(TEXT("DustLensHalf"), FVector(LensHalfMetres, 0.0));
        SetLook(*Instance);
        Volume->SetMaterial(0, Instance);
        Volume->RegisterComponent();
        return Volume;
    }

    void Drive(UStaticMeshComponent& Volume, float Level)
    {
        const float Quantized = FMath::RoundToFloat(FMath::Clamp(Level, 0.f, 1.f) * 255.f) / 255.f;
        if (auto* Instance = Cast<UMaterialInstanceDynamic>(Volume.GetMaterial(0)))
            Instance->SetScalarParameterValue(TEXT("DustLevel"), Quantized);
    }

#if WITH_EDITOR
    namespace
    {
        constexpr int32 NoiseSize = 32;
        constexpr TCHAR NoisePackage[] = TEXT("/Game/FrontRooms/UnityImported/Textures/T_FrontRoomsDustNoise");
        constexpr TCHAR NoisePath[] =
            TEXT("/Game/FrontRooms/UnityImported/Textures/T_FrontRoomsDustNoise.T_FrontRoomsDustNoise");

        constexpr TCHAR ShaftShader[] = TEXT(R"FR(
if (DustLevel <= 0.0 || FaceSign > 0.0) return float3(0, 0, 0);

float3 lens = LWCToFloat(BoxCm) * .01 + float3(0, 0, .85);
float3 eye = LWCToFloat(CameraCm) * .01;
float3 surface = LWCToFloat(WorldCm) * .01;
float3 delta = surface - eye;
float tSurface = length(delta);
if (tSurface <= .001) return float3(0, 0, 0);
float3 ray = delta / tSurface;
float3 origin = eye - lens;

const float lengthM = 1.7;
float2 lensHalf = DustLensHalf.xy;
float2 boxHalf = lensHalf + (2.2 * (.05 + .24 * lengthM));
float3 safeRay = lerp(ray, float3(1e-6, 1e-6, 1e-6), abs(ray) < 1e-6);
float3 tA = (float3(-boxHalf, -lengthM) - origin) / safeRay;
float3 tB = (float3(boxHalf, 0.0) - origin) / safeRay;
float3 lo = min(tA, tB);
float3 hi = max(tA, tB);
float tNear = max(max(max(lo.x, lo.y), lo.z), 0.0);
float depthAlongRay = SceneDepthCm * tSurface / max(PixelDepthCm, .001);
float tFar = min(min(min(hi.x, hi.y), hi.z), depthAlongRay);
if (tFar <= tNear) return float3(0, 0, 0);

float2 screenPixel = Parameters.SvPosition.xy + View.TemporalAAParams.x * float2(32.665, 11.815);
float jitter = frac(52.9829189 * frac(dot(screenPixel, float2(.06711056, .00583715))));
float stepM = (tFar - tNear) / 8.0;
float t = tNear + jitter * stepM;
float drift = .04 * .6 * Clock;
float3 n1 = frac(float3(.137, .611, .291) * DustTintSeed.a) + float3(.60, .06, .25) * drift;
float3 n2 = frac(float3(.733, .197, .859) * DustTintSeed.a) + float3(-.31, .04, .47) * (drift * 1.6);
float sum = 0.0;
[unroll] for (int s = 0; s < 8; ++s)
{
    float3 p = origin + ray * t;
    float h = -p.z;
    float2 d = max(abs(p.xy) - lensHalf, 0.0) / (.05 + .24 * h);
    float2 l = 1.0 + d*d;
    float2 window = 1.0 - smoothstep(.75 * boxHalf, boxHalf, abs(p.xy));
    float side = (window.x * window.y) / (l.x*l.x*l.y*l.y);
    float down = smoothstep(0.0, .06, h) * (1.0 - smoothstep(.55 * lengthM, lengthM, h));
    float3 closest = float3(clamp(p.xy, -lensHalf, lensHalf), 0.0);
    float3 wi = normalize(p - closest + float3(0, 0, -.02));
    const float g = .35;
    float x = (1.0 + g*g) / max(1.0 + g*g + 2.0*g*dot(wi, ray), .001);
    // Sample the original noise volume in Unity's XYZ order and squash its vertical layers.
    float3 q = float3(p.y, p.z * 1.7, p.x) * .6;
    float w = .62 * Texture3DSampleLevel(DustNoise, DustNoiseSampler, q + n1, 0).r
            + .38 * Texture3DSampleLevel(DustNoise, DustNoiseSampler, q * 2.7 + n2, 0).r;
    float dust = lerp(1.0, 2.0 * smoothstep(.30, .80, w), DustLook.y);
    sum += side * down / (1.0 + (h*h) / .25) * x * sqrt(x) * dust * smoothstep(.05, .35, t);
    t += stepM;
}
return DustTintSeed.rgb * (DustLevel * DustLook.x * sum * stepM);
)FR");

        float Lattice(int32 X, int32 Y, int32 Z, uint32 Salt)
        {
            uint32 H = static_cast<uint32>(X) * 73856093u ^ static_cast<uint32>(Y) * 19349663u ^
                static_cast<uint32>(Z) * 83492791u ^ Salt * 668265263u;
            H ^= H >> 13;
            H *= 0x5bd1e995u;
            H ^= H >> 15;
            return static_cast<float>(H & 0xffffu) / 65535.f;
        }

        float Octave(int32 X, int32 Y, int32 Z, int32 Period, uint32 Salt)
        {
            const auto Fraction = [Period](int32 Coord)
            {
                const float T = static_cast<float>(Coord % Period) / static_cast<float>(Period);
                return T * T * (3.f - 2.f * T);
            };
            const int32 Cells = NoiseSize / Period;
            const int32 X0 = X / Period, Y0 = Y / Period, Z0 = Z / Period;
            const int32 X1 = (X0 + 1) % Cells, Y1 = (Y0 + 1) % Cells, Z1 = (Z0 + 1) % Cells;
            const float FX = Fraction(X), FY = Fraction(Y);
            const auto Layer = [&](int32 Slice)
            {
                return FMath::Lerp(FMath::Lerp(Lattice(X0, Y0, Slice, Salt), Lattice(X1, Y0, Slice, Salt), FX),
                    FMath::Lerp(Lattice(X0, Y1, Slice, Salt), Lattice(X1, Y1, Slice, Salt), FX), FY);
            };
            return FMath::Lerp(Layer(Z0), Layer(Z1), Fraction(Z));
        }

        bool Save(UPackage& Package, UObject& Object, const TCHAR* PackagePath, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Object);
            Package.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(&Package, &Object,
                *FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()), Args);
        }

        UVolumeTexture* NoiseTexture()
        {
            auto* Package = CreatePackage(NoisePackage);
            auto* Texture = LoadObject<UVolumeTexture>(nullptr, NoisePath, nullptr, LOAD_NoWarn);
            if (Texture) return Texture;
            Texture = NewObject<UVolumeTexture>(Package, FName(TEXT("T_FrontRoomsDustNoise")), RF_Public | RF_Standalone);
            TArray<uint8> Data;
            Data.AddUninitialized(NoiseSize * NoiseSize * NoiseSize);
            for (int32 Z = 0; Z < NoiseSize; ++Z)
            for (int32 Y = 0; Y < NoiseSize; ++Y)
            for (int32 X = 0; X < NoiseSize; ++X)
            {
                const float Value = .62f * Octave(X, Y, Z, 4, 17) + .38f * Octave(X, Y, Z, 2, 101);
                Data[(Z * NoiseSize + Y) * NoiseSize + X] = static_cast<uint8>(FMath::RoundToInt(Value * 255.f));
            }
            Texture->Source.Init(NoiseSize, NoiseSize, NoiseSize, 1, TSF_G8, Data.GetData());
            Texture->SRGB = false;
            Texture->CompressionSettings = TC_Grayscale;
            Texture->MipGenSettings = TMGS_NoMipmaps;
            Texture->Filter = TF_Bilinear;
            Texture->AddressMode = TA_Wrap;
            Texture->PostEditChange();
            return Save(*Package, *Texture, NoisePackage, true) ? Texture : nullptr;
        }

        template<typename T>
        T* Add(UMaterial& Material, int32 Y = 0)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->MaterialExpressionEditorX = -500;
            Expression->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        void Connect(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression& Source, int32 Pin = 0)
        {
            auto& Input = Custom.Inputs.AddDefaulted_GetRef();
            Input.InputName = Name;
            Input.Input.Connect(Pin, &Source);
        }
    }

    bool Generate()
    {
        UVolumeTexture* Noise = NoiseTexture();
        if (!Noise) return false;
        UPackage* Package = CreatePackage(MaterialPackage);
        auto* Material = LoadObject<UMaterial>(nullptr, MaterialPath, nullptr, LOAD_NoWarn);
        const bool bNew = Material == nullptr;
        if (bNew) Material = NewObject<UMaterial>(Package, FName(TEXT("M_FrontRoomsFixtureDust")), RF_Public | RF_Standalone);
        Material->PreEditChange(nullptr);
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendMode = BLEND_Additive;
        Material->TwoSided = true;
        Material->bDisableDepthTest = true;
        Material->bUseTranslucencyVertexFog = false;
        Material->GetExpressionCollection().Empty();
        auto* Custom = Add<UMaterialExpressionCustom>(*Material);
        Custom->MaterialExpressionEditorX = -110;
        Custom->Description = TEXT("FrontRooms lens dust volume");
        Custom->OutputType = CMOT_Float3;
        Custom->Code = ShaftShader;
        Connect(*Custom, TEXT("WorldCm"), *Add<UMaterialExpressionWorldPosition>(*Material, -450));
        Connect(*Custom, TEXT("CameraCm"), *Add<UMaterialExpressionCameraPositionWS>(*Material, -360));
        Connect(*Custom, TEXT("BoxCm"), *Add<UMaterialExpressionObjectPositionWS>(*Material, -270));
        Connect(*Custom, TEXT("SceneDepthCm"), *Add<UMaterialExpressionSceneDepth>(*Material, -180));
        Connect(*Custom, TEXT("PixelDepthCm"), *Add<UMaterialExpressionPixelDepth>(*Material, -90));
        Connect(*Custom, TEXT("FaceSign"), *Add<UMaterialExpressionTwoSidedSign>(*Material, 0));
        Connect(*Custom, TEXT("Clock"), *Add<UMaterialExpressionTime>(*Material, 90));
        auto* Tint = Add<UMaterialExpressionVectorParameter>(*Material, 180);
        Tint->ParameterName = TEXT("DustTintSeed");
        Tint->DefaultValue = FLinearColor(1.f, 1.f, 1.f, 0.f);
        Connect(*Custom, TEXT("DustTintSeed"), *Tint, 5);
        auto* LensHalf = Add<UMaterialExpressionVectorParameter>(*Material, 450);
        LensHalf->ParameterName = TEXT("DustLensHalf");
        LensHalf->DefaultValue = FLinearColor(LongLensHalfMetres.X, LongLensHalfMetres.Y, 0.f);
        Connect(*Custom, TEXT("DustLensHalf"), *LensHalf);
        auto* Look = Add<UMaterialExpressionVectorParameter>(*Material, 225);
        Look->ParameterName = TEXT("DustLook");
        Look->DefaultValue = FLinearColor(.1f, .8f, 0.f, 0.f);
        Connect(*Custom, TEXT("DustLook"), *Look, 5);
        auto* Level = Add<UMaterialExpressionScalarParameter>(*Material, 270);
        Level->ParameterName = TEXT("DustLevel");
        Connect(*Custom, TEXT("DustLevel"), *Level);
        auto* Texture = Add<UMaterialExpressionTextureObjectParameter>(*Material, 360);
        Texture->Texture = Noise;
        Texture->SamplerType = SAMPLERTYPE_Grayscale;
        Texture->ParameterName = TEXT("DustNoise");
        Connect(*Custom, TEXT("DustNoise"), *Texture);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Custom);
        Material->PostEditChange();
        return Save(*Package, *Material, MaterialPackage, bNew);
    }
#endif
}
