#include "FrontRoomsTitleEffectsMaterial.h"

#if WITH_EDITOR
#include "FrontRoomsPoolAmbientRipples.h"
#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsTitleVignetteArt.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "UObject/MetaData.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"
#include "UObject/SavePackage.h"

namespace
{
    using FRecord = TSharedPtr<FJsonObject>;
    using FList = TArray<TSharedPtr<FJsonValue>>;
    constexpr TCHAR AssetFolder[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
    constexpr TCHAR TextureFolder[] = TEXT("/Game/FrontRooms/UnityImported/Textures/");

    const FList& List(const FRecord& Object, const TCHAR* Key)
    {
        static const FList Empty;
        const FList* Out = nullptr;
        return Object && Object->TryGetArrayField(Key, Out) ? *Out : Empty;
    }

    FRecord Child(const FRecord& Object, const TCHAR* Key)
    {
        const FRecord* Out = nullptr;
        return Object && Object->TryGetObjectField(Key, Out) ? *Out : FRecord();
    }

    FString String(const FRecord& Object, const TCHAR* Key)
    {
        FString Out;
        if (Object) Object->TryGetStringField(Key, Out);
        return Out;
    }

    float Number(const FRecord& Object, const TCHAR* Key, float Fallback)
    {
        double Out;
        return Object && Object->TryGetNumberField(Key, Out) ? static_cast<float>(Out) : Fallback;
    }

    FRecord Property(const FRecord& Record, const TCHAR* Group, const TCHAR* Name)
    {
        for (const auto& Item : List(Record, Group))
        {
            const auto Object = Item->AsObject();
            if (String(Object, TEXT("name")) == Name) return Object;
        }
        return {};
    }

    float Scalar(const FRecord& Record, const TCHAR* Name, float Fallback)
    {
        return Number(Property(Record, TEXT("scalars"), Name), TEXT("value"), Fallback);
    }

    FLinearColor Vector(const FRecord& Record, const TCHAR* Name, FLinearColor Fallback)
    {
        const auto Object = Child(Property(Record, TEXT("vectors"), Name), TEXT("value"));
        return FLinearColor(Number(Object, TEXT("x"), Fallback.R), Number(Object, TEXT("y"), Fallback.G),
            Number(Object, TEXT("z"), Fallback.B), Number(Object, TEXT("w"), Fallback.A));
    }

    UTexture2D* LoadTexture(const FString& Relative)
    {
        const FString Package = TextureFolder + Relative;
        return LoadObject<UTexture2D>(nullptr, *(Package + TEXT(".") + FPackageName::GetLongPackageAssetName(Package)),
            nullptr, LOAD_NoWarn);
    }

    UTexture2D* Texture(const FRecord& Record, const TCHAR* Name, const TCHAR* Explicit = nullptr)
    {
        if (Explicit) return LoadTexture(Explicit);
        const FString Key = String(Child(Property(Record, TEXT("textures"), Name), TEXT("asset")), TEXT("name"));
        return Key.IsEmpty() ? nullptr : LoadTexture(Key);
    }

    template<class T>
    T* Node(UMaterial& Material)
    {
        auto* Result = NewObject<T>(&Material);
        Result->Material = &Material;
        Material.GetExpressionCollection().AddExpression(Result);
        return Result;
    }

    UMaterialExpression* Constant(UMaterial& Material, float Value)
    {
        auto* Output = Node<UMaterialExpressionConstant>(Material);
        Output->R = Value;
        return Output;
    }

    UMaterialExpression* Constant(UMaterial& Material, FLinearColor Value, bool bAlpha = false)
    {
        if (bAlpha)
        {
            auto* Output = Node<UMaterialExpressionConstant4Vector>(Material);
            Output->Constant = Value;
            return Output;
        }
        auto* Output = Node<UMaterialExpressionConstant3Vector>(Material);
        Output->Constant = Value;
        return Output;
    }

    UMaterialExpression* Parameter(UMaterial& Material, FName Name, float Value)
    {
        auto* Output = Node<UMaterialExpressionScalarParameter>(Material);
        Output->ParameterName = Name;
        Output->DefaultValue = Value;
        return Output;
    }

    UMaterialExpressionTextureObject* TextureNode(UMaterial& Material, UTexture2D& Texture)
    {
        auto* Result = Node<UMaterialExpressionTextureObject>(Material);
        Result->Texture = &Texture;
        Result->AutoSetSampleType();
        return Result;
    }

    void Input(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression* Expression)
    {
        auto& Row = Custom.Inputs.AddDefaulted_GetRef();
        Row.InputName = FName(Name);
        Row.Input.Connect(0, Expression);
    }

    UMaterialExpressionCustom* Code(UMaterial& Material, const TCHAR* Name, const TCHAR* Source)
    {
        auto* Result = Node<UMaterialExpressionCustom>(Material);
        Result->Description = Name;
        Result->Inputs.Reset();
        Result->OutputType = CMOT_Float3;
        Result->Code = Source;
        return Result;
    }

    void Output(UMaterialExpressionCustom& Custom, const TCHAR* Name, ECustomMaterialOutputType Type)
    {
        auto& Row = Custom.AdditionalOutputs.AddDefaulted_GetRef();
        Row.OutputName = FName(Name);
        Row.OutputType = Type;
    }

    bool PoolWater(UMaterial& Material)
    {
        Material.BlendMode = BLEND_Opaque;
        Material.bTangentSpaceNormal = false;
        Material.SetShadingModel(MSM_SingleLayerWater);
        auto* Position = Node<UMaterialExpressionWorldPosition>(Material);
        auto* Clock = Parameter(Material, FrontRoomsTitleVignetteArt::WaterRippleClockParameter, 0.f);
        auto* Ripple = FrontRoomsPoolAmbientRipples::Build(Material, *Position, *Clock);
        if (!Ripple) return false;

        auto& Editor = *Material.GetEditorOnlyData();
        Editor.BaseColor.Connect(0, Constant(Material, FLinearColor::Black));
        Editor.Normal.Connect(0, Ripple);
        Editor.Roughness.Connect(1, Ripple);
        Editor.Specular.Connect(0, Constant(Material, .255f));
        Editor.Opacity.Connect(0, Constant(Material, .012f));
        FrontRoomsPoolRouteWater::BendBelow(Material, *Ripple);
        auto* Water = Node<UMaterialExpressionSingleLayerWaterMaterialOutput>(Material);
        Water->AbsorptionCoefficients.Connect(0, Constant(Material, FLinearColor(.0116f, .00192f, .00024f)));
        Water->ScatteringCoefficients.Connect(0, Constant(Material, FLinearColor::Black));
        Water->PhaseG.Connect(0, Constant(Material, 0.f));
        Water->ColorScaleBehindWater.Connect(0, Constant(Material, FLinearColor::White));
        return true;
    }

    bool TileSurface(UMaterial& Material, const FRecord& Data)
    {
        auto* Base = Texture(Data, TEXT("_BaseMap"));
        auto* Mask = Texture(Data, TEXT("_MaskMap"));
        auto* Normal = Texture(Data, TEXT("_BumpMap"));
        if (!Base || !Mask || !Normal) return false;
        Material.bTangentSpaceNormal = false;
        auto* Tile = Code(Material, TEXT("Packed ceramic glaze, joints and wet band"), TEXT(R"FR(
struct Lot
{
    float Hash(uint2 c, uint salt)
    {
        uint x = c.x * 73856093u ^ c.y * 19349663u ^ salt * 83492791u;
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return (x & 0xffffu) / 65535.0;
    }
};
Lot tile;
float3 p = LWCToFloat(PositionCm).yzx * 0.01;
float3 n = normalize(GeoN.yzx);
float3 a = abs(n);
float3 tangent = a.y >= a.x && a.y >= a.z ? float3(1,0,0) : a.x >= a.z ? float3(0,0,1) : float3(1,0,0);
float3 bitangent = a.y >= a.x && a.y >= a.z ? float3(0,0,1) : float3(0,1,0);
float2 metres = MeshUV > 0.5 ? float2(Uv.x, 1.0 - Uv.y) : float2(dot(p, tangent), dot(p, bitangent));
float2 uv = metres / max(TileSpan.xy, 1e-3);
float4 d = Texture2DSample(Base, BaseSampler, uv);
float4 s = Texture2DSample(Mask, MaskSampler, uv);
if (BaseSrgb > 0.5)
    d.rgb = lerp(12.92 * d.rgb, 1.055 * pow(max(d.rgb, 0.0), 1.0 / 2.4) - 0.055, step(0.0031308, d.rgb));
if (MaskSrgb > 0.5)
    s.rgb = lerp(12.92 * s.rgb, 1.055 * pow(max(s.rgb, 0.0), 1.0 / 2.4) - 0.055, step(0.0031308, s.rgb));
float2 cellF = floor(uv * Grid.xy);
float2 period = max(round(192.0 / max(TileSpan.xy, 1e-3) * Grid.xy), 1.0);
uint2 cell = (uint2)(cellF - period * floor(cellF / period));
float grd = d.b, glaze = 1.0 - grd;
float jitter = Grid.w * (tile.Hash(cell, 1u) * 2.0 - 1.0);
float odd = tile.Hash(cell, 2u) < LotShift.x ? 1.0 : 0.0;
float3 shift = tile.Hash(cell, 3u) < 0.5 ? float3(-0.55,0,0.75) : float3(0.45,0.2,-0.65);
float chips = s.a * Wear * glaze;
float dirt = saturate(s.b * Wear);
float3 c = lerp(lerp(EdgeInk, Ink, d.g * (1.0 - chips)) * (1.0 + jitter + odd * LotShift.y * shift), Grout, grd);
c = lerp(c * (0.75 + 0.5 * d.r), Dirt, dirt * 0.55);
float2 slope = Texture2DSample(NormalTex, NormalTexSampler, uv).rg * 2.0 - 1.0;
slope += (float2(tile.Hash(cell, 4u), tile.Hash(cell, 5u)) * 2.0 - 1.0) * tan(radians(Grid.z)) * glaze;
float wall = 1.0 - saturate(a.y * 2.0);
c *= 1.0 + Shade * slope.y * wall * glaze;
float smoothness = lerp(s.r, 0.35, chips) * (1.0 - 0.04 * Wear * glaze) - dirt * 0.18;
float porous = max(grd, saturate((0.55 - smoothness) / 0.4));
smoothness *= SmoothnessGain;
if (WaterHeight > -999.0)
{
    float above = p.y - WaterHeight;
    float wobble = Line.z * (sin(metres.x * 7.3) * 0.6 + sin(metres.x * 17.9 + 1.7) * 0.4);
    float wet = above <= 0.0 ? 1.0 : 1.0 - smoothstep(Band.x + wobble, Band.x + Band.y + wobble, above);
    c *= 1.0 - 0.42 * wet * porous * Band.z;
    float film = above > 0.0 ? wet : 0.0;
    smoothness = lerp(smoothness, max(smoothness, 0.90), film * (0.35 + 0.65 * porous));
    slope = lerp(slope, 0.0, film * porous * 0.6);
    float scale = Line.x * saturate(1.0 - abs(above - Line.y * 0.35) / max(Line.y, 1e-4)) * wall;
    c = lerp(c, float3(0.40,0.39,0.34), scale * 0.45);
    smoothness = lerp(smoothness, 0.40, scale * 0.8);
    float px = max(fwidth(p.y), 1e-5);
    float meniscus = Band.w * saturate(1.0 - abs(above - 0.0014) / (0.0014 + px)) * saturate(0.0028 / px) * wall;
    smoothness = lerp(smoothness, 0.97, meniscus);
    slope = lerp(slope, float2(0.0, 0.75), meniscus);
}
float3 worldN = normalize(n + tangent * slope.x + bitangent * slope.y);
TileNormal = worldN.zxy;
TileRoughness = saturate(1.0 - smoothness);
TileAO = lerp(1.0, s.g, AOScale);
return max(c, 0.0);
)FR"));
        Input(*Tile, TEXT("PositionCm"), Node<UMaterialExpressionWorldPosition>(Material));
        auto* Geo = Node<UMaterialExpressionVertexInterpolator>(Material);
        Geo->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>(Material));
        Input(*Tile, TEXT("GeoN"), Geo);
        Input(*Tile, TEXT("Uv"), Node<UMaterialExpressionTextureCoordinate>(Material));
        Input(*Tile, TEXT("Base"), TextureNode(Material, *Base));
        Input(*Tile, TEXT("Mask"), TextureNode(Material, *Mask));
        Input(*Tile, TEXT("NormalTex"), TextureNode(Material, *Normal));
        Input(*Tile, TEXT("BaseSrgb"), Constant(Material, Base->SRGB ? 1.f : 0.f));
        Input(*Tile, TEXT("MaskSrgb"), Constant(Material, Mask->SRGB ? 1.f : 0.f));
        Input(*Tile, TEXT("TileSpan"), Constant(Material, Vector(Data, TEXT("_TileSize"), FLinearColor(1,1,0))));
        Input(*Tile, TEXT("Ink"), Constant(Material, Vector(Data, TEXT("_BaseColor"), FLinearColor::White)));
        Input(*Tile, TEXT("Grout"), Constant(Material, Vector(Data, TEXT("_GroutColor"), FLinearColor(.4f,.38f,.35f))));
        Input(*Tile, TEXT("Dirt"), Constant(Material, Vector(Data, TEXT("_DirtColor"), FLinearColor(.25f,.2f,.15f))));
        Input(*Tile, TEXT("EdgeInk"), Constant(Material, Vector(Data, TEXT("_EdgeColor"), FLinearColor(.85f,.8f,.7f))));
        Input(*Tile, TEXT("Grid"), Constant(Material, Vector(Data, TEXT("_TileGrid"), FLinearColor(8,8,1,.06f)), true));
        Input(*Tile, TEXT("LotShift"), Constant(Material, Vector(Data, TEXT("_TileLot"), FLinearColor(.08f,.08f,0))));
        Input(*Tile, TEXT("Band"), Constant(Material, Vector(Data, TEXT("_WetBand"), FLinearColor(.03f,.05f,1,1)), true));
        Input(*Tile, TEXT("Line"), Constant(Material, Vector(Data, TEXT("_WaterLine"), FLinearColor(0,.012f,.003f))));
        Input(*Tile, TEXT("Wear"), Constant(Material, Scalar(Data, TEXT("_TileWear"), 1.f)));
        Input(*Tile, TEXT("Shade"), Constant(Material, Scalar(Data, TEXT("_TileShade"), 1.f)));
        Input(*Tile, TEXT("SmoothnessGain"), Constant(Material, Scalar(Data, TEXT("_Smoothness"), 1.f)));
        Input(*Tile, TEXT("AOScale"), Constant(Material, Scalar(Data, TEXT("_OcclusionStrength"), 1.f)));
        Input(*Tile, TEXT("MeshUV"), Constant(Material, Scalar(Data, TEXT("_MeshUV"), 0.f)));
        Input(*Tile, TEXT("WaterHeight"), Constant(Material, Scalar(Data, TEXT("_WaterY"), -1000.f)));
        Output(*Tile, TEXT("TileNormal"), CMOT_Float3);
        Output(*Tile, TEXT("TileRoughness"), CMOT_Float1);
        Output(*Tile, TEXT("TileAO"), CMOT_Float1);
        Tile->RebuildOutputs();
        auto& Editor = *Material.GetEditorOnlyData();
        Editor.BaseColor.Connect(0, Tile);
        Editor.Normal.Connect(1, Tile);
        Editor.Roughness.Connect(2, Tile);
        Editor.AmbientOcclusion.Connect(3, Tile);
        return true;
    }

    bool Plastic(UMaterial& Material, const FRecord& Data)
    {
        auto& Editor = *Material.GetEditorOnlyData();
        Editor.BaseColor.Connect(0, Constant(Material, Vector(Data, TEXT("_BaseColor"), FLinearColor::White)));
        Editor.Roughness.Connect(0, Constant(Material, 1.f - Scalar(Data, TEXT("_Smoothness"), .5f)));
        Editor.Metallic.Connect(0, Constant(Material, Scalar(Data, TEXT("_Metallic"), 0.f)));
        return true;
    }

    bool TrofferSoil(UMaterial& Material)
    {
        auto* Soil = LoadTexture(TEXT("Props/Troffer/Textures/Troffer_L03_Soil_A"));
        if (!Soil) return false;
        Material.BlendMode = BLEND_Modulate;
        Material.SetShadingModel(MSM_Unlit);
        auto* Output = Code(Material, TEXT("L03 authored multiply grime"), TEXT(R"FR(
float4 soil = Texture2DSample(Soil, SoilSampler, Uv);
return lerp(float3(1,1,1), soil.rgb, soil.a);
)FR"));
        Input(*Output, TEXT("Uv"), Node<UMaterialExpressionTextureCoordinate>(Material));
        Input(*Output, TEXT("Soil"), TextureNode(Material, *Soil));
        auto& Editor = *Material.GetEditorOnlyData();
        Editor.EmissiveColor.Connect(0, Output);
        Editor.Opacity.Connect(0, Constant(Material, 1.f));
        return true;
    }

    bool DockConcrete(UMaterial& Material, const FRecord& Data)
    {
        auto* Base = Texture(Data, TEXT("_BaseMap"));
        auto* Mask = Texture(Data, TEXT("_MaskMap"));
        auto* Normal = Texture(Data, TEXT("_BumpMap"));
        auto* Macro = Texture(Data, TEXT("_MacroMap"));
        if (!Base || !Mask || !Normal || !Macro) return false;
        Material.bTangentSpaceNormal = false;
        auto* Concrete = Code(Material, TEXT("Dock stair and truck well concrete"), TEXT(R"FR(
float3 p = LWCToFloat(PositionCm).yzx * 0.01;
float3 n = normalize(GeoN.yzx);
float3 a = abs(n);
float3 u = a.y >= a.x && a.y >= a.z ? float3(1,0,0) : a.x >= a.z ? float3(0,0,1) : float3(1,0,0);
float3 v = a.y >= a.x && a.y >= a.z ? float3(0,0,1) : float3(0,1,0);
float2 metres = float2(dot(p,u),dot(p,v));
float2 uv = metres / max(TileSpan.xy, 1e-3);
float4 s = Texture2DSample(Mask, MaskSampler, uv);
float2 m1 = Texture2DSample(Macro, MacroSampler, metres / 8.0).rg;
float2 m2 = Texture2DSample(Macro, MacroSampler, float2(metres.y,-metres.x) / 12.8).rg;
float tone = lerp(1.0, 0.84 + 0.30 * m1.r * m2.r, MacroTone);
float dirt = 1.0 - MacroDirt * smoothstep(0.55,0.95,m1.g * 0.6 + m2.g * 0.4);
float2 slope = (Texture2DSample(NormalTex, NormalTexSampler, uv).rg * 2.0 - 1.0) * Bump;
float3 worldN = normalize(n + u * slope.x + v * slope.y);
ConcreteNormal = worldN.zxy;
ConcreteRoughness = saturate(1.0 - s.r * SmoothnessGain);
ConcreteAO = lerp(1.0, s.g, AOScale);
return Texture2DSample(Base, BaseSampler, uv).rgb * Ink * tone * dirt;
)FR"));
        auto* Geo = Node<UMaterialExpressionVertexInterpolator>(Material);
        Geo->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>(Material));
        Input(*Concrete, TEXT("GeoN"), Geo);
        Input(*Concrete, TEXT("PositionCm"), Node<UMaterialExpressionWorldPosition>(Material));
        Input(*Concrete, TEXT("Base"), TextureNode(Material, *Base));
        Input(*Concrete, TEXT("Mask"), TextureNode(Material, *Mask));
        Input(*Concrete, TEXT("NormalTex"), TextureNode(Material, *Normal));
        Input(*Concrete, TEXT("Macro"), TextureNode(Material, *Macro));
        Input(*Concrete, TEXT("Ink"), Constant(Material, Vector(Data, TEXT("_BaseColor"), FLinearColor::White)));
        Input(*Concrete, TEXT("TileSpan"), Constant(Material, Vector(Data, TEXT("_TileSize"), FLinearColor(1,1,0))));
        Input(*Concrete, TEXT("MacroTone"), Constant(Material, Scalar(Data, TEXT("_MacroTone"), 0.f)));
        Input(*Concrete, TEXT("MacroDirt"), Constant(Material, Scalar(Data, TEXT("_MacroDirt"), 0.f)));
        Input(*Concrete, TEXT("Bump"), Constant(Material, Scalar(Data, TEXT("_BumpScale"), 1.f)));
        Input(*Concrete, TEXT("SmoothnessGain"), Constant(Material, Scalar(Data, TEXT("_Smoothness"), 1.f)));
        Input(*Concrete, TEXT("AOScale"), Constant(Material, Scalar(Data, TEXT("_OcclusionStrength"), 1.f)));
        Output(*Concrete, TEXT("ConcreteNormal"), CMOT_Float3);
        Output(*Concrete, TEXT("ConcreteRoughness"), CMOT_Float1);
        Output(*Concrete, TEXT("ConcreteAO"), CMOT_Float1);
        Concrete->RebuildOutputs();
        auto& Editor = *Material.GetEditorOnlyData();
        Editor.BaseColor.Connect(0, Concrete);
        Editor.Normal.Connect(1, Concrete);
        Editor.Roughness.Connect(2, Concrete);
        Editor.AmbientOcclusion.Connect(3, Concrete);
        return true;
    }

    bool Glow(UMaterial& Material, const FRecord& Data, bool bSoffit)
    {
        Material.BlendMode = BLEND_Additive;
        Material.SetShadingModel(MSM_Unlit);
        auto* GlowNode = Code(Material, TEXT("Authored lamp glow driven by fixture output"), bSoffit ? TEXT(R"FR(
float2 p = (Uv - 0.5) * 2.0;
float2 q = max(abs(p) - float2(0.55, 0.12), 0.0);
float2 d = q * float2(1.0, 0.55 * Aspect);
float d2 = dot(d,d);
float nearGlow = 1.0 / (1.0 + d2 * 90.0);
float tail = exp(-d2 * 5.0) * 0.35;
float edge = 1.0 - smoothstep(0.80, 1.0, max(abs(p.x), abs(p.y)));
return Tint * saturate(nearGlow + tail) * edge * SourceGain * LampLevel;
)FR") : TEXT(R"FR(
float2 uv = float2(Uv.x, 1.0 - Uv.y);
float2 d = (uv - Shape.xy) / max(Shape.zw,1e-3);
float d2 = dot(d,d);
float s = exp(-d2) * (1.0 - Hot) + Hot * exp(-6.0 * d2);
float2 fade = lerp(1.0, smoothstep(0.0, 0.10, min(uv,1.0-uv)), Edge.xy);
float dash = lerp(1.0, 0.5 + 0.5*cos(6.2831853*uv.y*Edge.z), Edge.w);
return Tint * SourceGain * s * fade.x * fade.y * dash * LampLevel;
)FR"));
        Input(*GlowNode, TEXT("Uv"), Node<UMaterialExpressionTextureCoordinate>(Material));
        Input(*GlowNode, TEXT("LampLevel"), Parameter(Material, TEXT("TitleLampLevel"), 0.f));
        Input(*GlowNode, TEXT("Tint"), Constant(Material, Vector(Data, bSoffit ? TEXT("_Color") : TEXT("_EmissionColor"), FLinearColor::White)));
        Input(*GlowNode, TEXT("SourceGain"), Constant(Material, Scalar(Data, bSoffit ? TEXT("_Density") : TEXT("_Gain"), 1.f)));
        if (bSoffit) Input(*GlowNode, TEXT("Aspect"), Constant(Material, Scalar(Data, TEXT("_Aspect"), 2.2f)));
        else
        {
            Input(*GlowNode, TEXT("Shape"), Constant(Material, Vector(Data, TEXT("_Shape"), FLinearColor(.5f,.5f,.3f,.3f)), true));
            Input(*GlowNode, TEXT("Edge"), Constant(Material, Vector(Data, TEXT("_Edge"), FLinearColor(1,1,0,0)), true));
            Input(*GlowNode, TEXT("Hot"), Constant(Material, Scalar(Data, TEXT("_Hot"), .3f)));
        }
        auto& Editor = *Material.GetEditorOnlyData();
        Editor.EmissiveColor.Connect(0, GlowNode);
        Editor.Opacity.Connect(0, Constant(Material, 1.f));
        return true;
    }
}

UMaterialInterface* FrontRoomsTitleEffectsMaterial::Bake(const TSharedPtr<FJsonObject>& Record)
{
    const auto Identity = Child(Record, TEXT("asset"));
    const FString Shader = String(Record, TEXT("shader"));
    const FString Original = String(Identity, TEXT("name"));
    const bool bWater = Shader == TEXT("FrontRooms/Water");
    const bool bTile = Shader == TEXT("FrontRooms/Surface") && Original.StartsWith(TEXT("Prop_PoolTile_"));
    const bool bHalo = Shader == TEXT("FrontRooms/RunB/SoffitHalo");
    const bool bGlow = Shader == TEXT("FrontRooms/LampGlow");
    const bool bPlastic = Shader == TEXT("Universal Render Pipeline/Lit") &&
        (Original == TEXT("Prop_NylonIvory") || Original == TEXT("Prop_ThermosetIvory"));
    const bool bSoil = Shader == TEXT("Universal Render Pipeline/Unlit") && Original == TEXT("Troffer_L03_Soil");
    const bool bConcrete = Shader == TEXT("FrontRooms/Surface") && Original == TEXT("Stair_Fill (scene 4, scene lights)");
    if (!bWater && !bTile && !bHalo && !bGlow && !bPlastic && !bSoil && !bConcrete) return nullptr;

    const FString Name = bWater ? TEXT("M_TitlePoolWater") :
        bHalo ? TEXT("M_TitleSoffitHalo") : TEXT("M_TitleEffect_") + FMD5::HashAnsiString(*Original);
    const FString Path = AssetFolder + Name;
    auto* Material = LoadObject<UMaterial>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn);
    const bool bNew = !Material;
    if (!bWater && Material) return Material;

    FString WaterFingerprint;
    const FName WaterKey(TEXT("FrontRooms.TitleWater.Source"));
    if (bWater)
    {
        const auto SourceFingerprint = FrontRoomsPoolAmbientRipples::SourceFingerprint();
        // The shared assets validate their atlas IDs independently, even when this graph can be reused.
        if (SourceFingerprint.IsEmpty() || !FrontRoomsPoolAmbientRipples::Prepare()) return nullptr;
        WaterFingerprint = TEXT("DesktopTitleRipples/4/") + SourceFingerprint;
        if (Material && WaterFingerprint == Material->GetOutermost()->GetMetaData().GetValue(Material, WaterKey))
            return Material;
    }

    UPackage* Package = bNew ? CreatePackage(*Path) : Material->GetOutermost();
    if (bNew) Material = NewObject<UMaterial>(Package, FName(*Name), RF_Public | RF_Standalone);
    Material->PreEditChange(nullptr);
    if (!bNew) Material->GetExpressionCollection().Empty();
    bool bAuthored;
    if (bWater) bAuthored = PoolWater(*Material);
    else if (bTile) bAuthored = TileSurface(*Material, Record);
    else if (bPlastic) bAuthored = Plastic(*Material, Record);
    else if (bSoil) bAuthored = TrofferSoil(*Material);
    else if (bConcrete) bAuthored = DockConcrete(*Material, Record);
    else bAuthored = Glow(*Material, Record, bHalo);
    if (!bAuthored)
    {
        UE_LOG(LogTemp, Warning, TEXT("Missing imported PBR or ripple texture for title effect %s."), *Original);
        if (bNew) Material->ClearFlags(RF_Public | RF_Standalone);
        return nullptr;
    }

    Material->PostEditChange();
    if (bWater) Package->GetMetaData().SetValue(Material, WaterKey, *WaterFingerprint);
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(Package, Material, *File, Args) ? Material : nullptr;
}

UMaterialInterface* FrontRoomsTitleEffectsMaterial::BakeWater()
{
    const auto Record = MakeShared<FJsonObject>();
    Record->SetStringField(TEXT("shader"), TEXT("FrontRooms/Water"));
    return Bake(Record);
}
#endif
