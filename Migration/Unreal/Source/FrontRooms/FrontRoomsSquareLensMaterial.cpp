#include "FrontRoomsSquareLensMaterial.h"

#if WITH_EDITOR

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsSquareLensMaterial
{
    namespace
    {
        constexpr TCHAR DepthMap[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Props/Troffer/Textures/Troffer_L11_LensDepth.Troffer_L11_LensDepth");
        constexpr TCHAR GainMap[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Props/Troffer/Textures/Troffer_L11_LensGain.Troffer_L11_LensGain");
        constexpr TCHAR Description[] = TEXT("Square lamp lens, its inside at two depths");

        UTexture2D* LoadMap(const TCHAR* Path) { return LoadObject<UTexture2D>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }

        bool PrepareMap(const TCHAR* Path, bool bSrgb)
        {
            auto* Texture = LoadMap(Path);
            if (!Texture) return false;
            if (Texture->SRGB == bSrgb && Texture->CompressionSettings == TC_EditorIcon && Texture->MipGenSettings == TMGS_NoMipmaps &&
                Texture->AddressX == TA_Clamp && Texture->AddressY == TA_Clamp && Texture->Filter == TF_Bilinear) return true;
            Texture->PreEditChange(nullptr);
            Texture->SRGB = bSrgb;
            Texture->CompressionSettings = TC_EditorIcon;
            Texture->MipGenSettings = TMGS_NoMipmaps;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->Filter = TF_Bilinear;
            Texture->PostEditChange();
            auto* Package = Texture->GetPackage();
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, Texture,
                *FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()), Args);
        }

        // Millimetres on the plate, x along U and y along the source's V, whose far end holds the sockets at -y. Constants and functions
        // are those of FrontRoomsTrofferLensDepth.hlsl and Troffer_L11_LensDepth.mat.
        constexpr TCHAR Shader[] = TEXT(R"FR(
struct FSquareLens
{
    float Curve(float light)
    {
        const float knots[12] = {.0266288, .0266288, .120679, .1377934, .162207, .2011354, .2474817, .3162281, .4272568, .6000641, .8925138, 1.0773377};
        float x = saturate(light) * 11.0;
        int i = min((int)x, 10);
        return lerp(knots[i], knots[i + 1], x - i);
    }

    float Overlap(float a0, float a1, float b0, float b1) { return max(min(a1, b1) - max(a0, b0), 0.0); }

    // Film, cone prisms, tray lip and lens clips dim the plate itself.
    float Marks(float2 p, float footprint)
    {
        float2 side = float2(255.0, 262.0) - abs(p);
        float film = saturate(exp(-side.x / 45.0) * .8 + .18);
        float corner = exp(-side.x / 55.0) * exp(-side.y / 55.0);
        float cone = saturate(1.0 - length(frac(p / 4.8) - .5) * 2.0);
        cone = lerp(cone, .2617994, saturate(footprint / 2.4 - .5));
        float e = (1.0 - .15 * film) * (1.0 - .10 * corner) * (.95 + .05 * (1.0 - cone));
        float wide = max(footprint, 1e-3), hw = wide * .5;
        float2 lip = float2(Overlap(side.x - hw, side.x + hw, 0.0, 2.5), Overlap(side.y - hw, side.y + hw, 0.0, 2.5)) / wide;
        float clipX = Overlap(side.x - hw, side.x + hw, 0.0, 9.0) * Overlap(p.y - hw, p.y + hw, -5.0, 5.0) / (wide * wide);
        float clipY = Overlap(side.y - hw, side.y + hw, 0.0, 9.0) * Overlap(p.x - hw, p.x + hw, -5.0, 5.0) / (wide * wide);
        return e * (1.0 - saturate(saturate(lip.x + lip.y - lip.x * lip.y) + clipX + clipY));
    }

    // How far the picture slides per millimetre of depth. The prisms spread a flat ray, and toward the sockets it slides less.
    float2 Slide(float2 eye)
    {
        float2 s = -eye / sqrt(max(1.2 - dot(eye, eye), .2));
        s.y *= s.y < 0.0 ? .75 : 1.0;
        return s;
    }

    float Inside(Texture2D map, SamplerState mapSampler, float2 p, float2 slide)
    {
        const float2 lo = float2(-262.0, -295.0), hi = float2(262.0, 295.0);
        float2 tm = clamp(p + slide * 61.25, lo, hi) / 600.0 + .5;
        float2 tb = clamp(p + slide * 91.45, lo, hi) / 600.0 + .5;
        float4 mid = Texture2DSampleLevel(map, mapSampler, float2(tm.x, 1.0 - tm.y), 0);
        float4 back = Texture2DSampleLevel(map, mapSampler, float2(tb.x, 1.0 - tb.y), 0);
        float light = mid.r + back.b * (1.0 - mid.g);
        float over = light - .16;
        float lifted = .5 * (light + .16 + sqrt(over * over + .06 * .06));
        return lerp(light, lifted, saturate(dot(slide, slide) * 4.0));
    }

    // Keeps the plate's mean at every view. High and low byte of gain / 4 over slides of -2.25 to 2.25.
    float Gain(Texture2D map, SamplerState mapSampler, float2 slide)
    {
        float2 at = .5 + slide / 2.25 * (60.0 / 122.0);
        float2 bytes = Texture2DSampleLevel(map, mapSampler, float2(at.x, 1.0 - at.y), 0).rg;
        float gain = (bytes.r * 65280.0 + bytes.g * 255.0) * (4.0 / 65535.0);
        return gain > .01 ? gain : 1.0;
    }
};

float2 on = (float2(Uv.x, 1.0 - Uv.y) - .0004883) / float2(.7724609, .9990234);
float2 plate = (on - .5) * float2(510.0, 524.0);
float2 across = DDX(plate), down = DDY(plate);
float3 px = DDX(Position), py = DDY(Position);
float footprint = max(length(across), length(down));
float close = 1.0 - smoothstep(16.0, 32.0, footprint);
float area = across.x * down.y - across.y * down.x;
if (any(on < 0.0) || any(on > 1.0) || close <= 0.0 || abs(area) < 1e-8) return Flat;
float3 right = normalize((px * down.y - py * across.y) * sign(area));
float3 up = normalize((py * across.x - px * down.x) * sign(area));
FSquareLens lens;
float2 slide = lens.Slide(float2(dot(Eye, right), dot(Eye, up)));
float level = lens.Curve(lens.Inside(Depth, DepthSampler, plate, slide)) * lens.Marks(plate, footprint) *
    lens.Gain(ViewGain, ViewGainSampler, slide);
return lerp(Flat, level.xxx, close);
)FR");

        template<typename T>
        T* Add(UMaterial& Material, int32 Y)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Expression->MaterialExpressionEditorX = -1350;
            Expression->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        void Connect(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression& Source)
        {
            auto& Input = Custom.Inputs.AddDefaulted_GetRef();
            Input.InputName = Name;
            Input.Input.Connect(0, &Source);
        }
    }

    bool PrepareMaps()
    {
        const bool bDepth = PrepareMap(DepthMap, true);
        return PrepareMap(GainMap, false) && bDepth;
    }

    UMaterialExpression* AddDepth(UMaterial& Material, UMaterialExpressionTextureSample& Flat)
    {
        auto* Depth = LoadMap(DepthMap);
        auto* Gain = LoadMap(GainMap);
        if (!Depth || !Gain) return &Flat;
        auto* Lens = Add<UMaterialExpressionCustom>(Material, 1900);
        Lens->OutputType = CMOT_Float3;
        Lens->Description = Description;
        Lens->Code = Shader;
        Lens->Inputs.Reset();
        Connect(*Lens, TEXT("Flat"), Flat);
        Connect(*Lens, TEXT("Uv"), *Add<UMaterialExpressionTextureCoordinate>(Material, 2000));
        auto* Position = Add<UMaterialExpressionWorldPosition>(Material, 2100);
        Position->WorldPositionShaderOffset = WPT_CameraRelativeNoOffsets;
        Connect(*Lens, TEXT("Position"), *Position);
        Connect(*Lens, TEXT("Eye"), *Add<UMaterialExpressionCameraVectorWS>(Material, 2200));
        for (const auto& [Name, Map] : {TPair<const TCHAR*, UTexture2D*>(TEXT("Depth"), Depth), TPair<const TCHAR*, UTexture2D*>(TEXT("ViewGain"), Gain)})
        {
            auto* Object = Add<UMaterialExpressionTextureObject>(Material, 2300);
            Object->Texture = Map;
            Object->AutoSetSampleType();
            Connect(*Lens, Name, *Object);
        }
        Lens->RebuildOutputs();
        return Lens;
    }

    bool IsDepth(const UMaterialExpression* Expression)
    {
        const auto* Lens = Cast<UMaterialExpressionCustom>(Expression);
        return Lens && Lens->Description == Description;
    }
}
#endif
