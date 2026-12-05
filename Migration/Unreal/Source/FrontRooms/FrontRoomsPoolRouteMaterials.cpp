#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsSurfaceBinding.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolRouteMaterials
{
    const FName WaterHeightParameter(TEXT("PoolRouteWaterY"));

    namespace
    {
        constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        constexpr const TCHAR* FinishNames[] = {
            TEXT("M_RoutePoolField"),
            TEXT("M_RoutePoolCourse"),
            TEXT("M_RoutePoolFireStairBlock"), TEXT("M_RoutePoolNosing")
        };

        const TCHAR* MaterialName(EFinish Finish)
        {
            const auto Index = static_cast<uint8>(Finish);
            return Index < UE_ARRAY_COUNT(FinishNames) ? FinishNames[Index] : nullptr;
        }
    }

    UMaterialInterface* Load(EFinish Finish)
    {
        const TCHAR* NameOfFinish = MaterialName(Finish);
        if (!NameOfFinish) return nullptr;
        const FString Path = FString::Printf(TEXT("%s%s.%s"), MaterialFolder, NameOfFinish, NameOfFinish);
        return FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
    }

    int32 FWaterlineSlots::FindOrAdd(EFinish Finish, float WorldWaterYMetres, UObject& Owner, TArray<UMaterialInterface*>& Materials)
    {
        if ((Finish != EFinish::Field && Finish != EFinish::Course) || !FMath::IsFinite(WorldWaterYMetres) ||
            WorldWaterYMetres <= -999.f || WorldWaterYMetres >= static_cast<float>(MAX_int32) / 1000.f) return INDEX_NONE;

        const int32 Millimetres = static_cast<int32>(FMath::RoundHalfToEven(WorldWaterYMetres * 1000.f));
        const FIntPoint Key(static_cast<int32>(Finish), Millimetres);
        if (const int32* Slot = Slots.Find(Key)) return *Slot;
        auto* Base = Load(Finish);
        if (!Base) return INDEX_NONE;
        auto* Instance = UMaterialInstanceDynamic::Create(Base, &Owner);
        if (!Instance) return INDEX_NONE;
        Instance->SetScalarParameterValue(WaterHeightParameter, static_cast<float>(Millimetres) * .001f);
        const int32 Slot = Materials.Add(Instance);
        Slots.Add(Key, Slot);
        return Slot;
    }

#if WITH_EDITOR
    namespace
    {
        constexpr TCHAR TextureFolder[] = TEXT("/Game/FrontRooms/UnityImported/Textures/");

        struct FTilePalette
        {
            FLinearColor Glaze;
            FLinearColor TileEdge;
        };

        const FTilePalette FieldPalette{FLinearColor(.93f, .95f, .96f), FLinearColor(.80f, .81f, .80f)};
        const FTilePalette CoursePalette{FLinearColor(.40f, .76f, .77f), FLinearColor(.70f, .86f, .86f)};

        template <typename T>
        T* Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        FLinearColor UnitySwatch(FLinearColor Swatch)
        {
            const auto Linear = [](float Value)
            {
                return Value <= .04045f ? Value / 12.92f : FMath::Pow((Value + .055f) / 1.055f, 2.4f);
            };
            return {Linear(Swatch.R), Linear(Swatch.G), Linear(Swatch.B), Swatch.A};
        }

        UMaterialExpression* Vector(UMaterial& Material, FLinearColor Value)
        {
            auto* Expression = Node<UMaterialExpressionConstant3Vector>(Material);
            Expression->Constant = Value;
            return Expression;
        }

        UMaterialExpression* Scalar(UMaterial& Material, float Value)
        {
            auto* Expression = Node<UMaterialExpressionConstant>(Material);
            Expression->R = Value;
            return Expression;
        }

        UTexture2D* PackedTexture(const TCHAR* NameOfTexture)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), TextureFolder, NameOfTexture, NameOfTexture);
            return LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        UMaterialExpression* Texture(UMaterial& Material, UTexture2D& Asset)
        {
            auto* Expression = Node<UMaterialExpressionTextureObject>(Material);
            Expression->Texture = &Asset;
            Expression->AutoSetSampleType();
            return Expression;
        }

        void Input(UMaterialExpressionCustom& Code, FName Parameter, UMaterialExpression& Source)
        {
            auto& Entry = Code.Inputs.AddDefaulted_GetRef();
            Entry.InputName = Parameter;
            Entry.Input.Connect(0, &Source);
        }

        void Output(UMaterialExpressionCustom& Code, FName Result, ECustomMaterialOutputType Type)
        {
            auto& Entry = Code.AdditionalOutputs.AddDefaulted_GetRef();
            Entry.OutputName = Result;
            Entry.OutputType = Type;
        }

        // FrontRoomsSurface FRTileSurfaceReal, fixed to Scene 4's desktop DishDeep and DishTone 1.5.
        // FieldMesh, CourseMesh and Riser share the same 150 mm tile geometry and packed maps.
        constexpr TCHAR TileShader[] = TEXT(R"FR(
struct TileRules
{
    uint Hash(uint2 cell, uint salt)
    {
        uint x = cell.x * 73856093u ^ cell.y * 19349663u ^ salt * 83492791u;
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return x;
    }
    float4 HashBytes(uint2 cell, uint salt)
    {
        uint x = Hash(cell, salt);
        return float4(x & 255u, (x >> 8) & 255u, (x >> 16) & 255u, x >> 24) / 255.0;
    }
    uint2 Wrap(float2 cell) { return (uint2)(cell - 1280.0 * floor(cell / 1280.0)); }
    float4 Packed(float4 value, float wasSrgb)
    {
        if (wasSrgb > 0.5)
            value.rgb = lerp(12.92 * value.rgb, 1.055 * pow(max(value.rgb, 0.0), 1.0 / 2.4) - 0.055,
                step(0.0031308, value.rgb));
        return value;
    }
    float2 TextureUV(float2 uv) { return float2(uv.x, 1.0 - uv.y); }
    float2 TextureGradient(float2 gradient) { return gradient * float2(1.0, -1.0); }

    void SetOut(uint2 cell, float jitter, out float2 offset, out float turn, out float lip)
    {
        float4 h = HashBytes(cell, 11u);
        offset = (h.xy * 2.0 - 1.0) * jitter;
        turn = h.w < 0.16 ? (h.w / 0.16 * 2.0 - 1.0) * 0.0043633 : 0.0;
        lip = (h.z * 2.0 - 1.0) * 1.7320508;
    }
    float JointRemap(float f, float side, float own, float neighbour)
    {
        const float joint = 3.0 / 150.0;
        float a = side < 0.0 ? -0.5 * joint + neighbour : 1.0 - 0.5 * joint + own;
        float b = side < 0.0 ? 0.5 * joint + own : 1.0 + 0.5 * joint + neighbour;
        float start = side < 0.0 ? -0.5 * joint : 1.0 - 0.5 * joint;
        bool inJoint = side < 0.0 ? f < b : f > a;
        return inJoint ? start + (f - a) / max(b - a, 1e-5) * joint : f - own;
    }

    void Dish(uint2 cell, float2 xy, float halfMM, out float2 slope, out float height)
    {
        float4 a = HashBytes(cell, 13u);
        float4 b = HashBytes(cell, 14u);
        float4 t = HashBytes(cell, 15u);
        float depth = 0.75 * lerp(0.45, 1.55, a.x);
        depth *= a.y < 0.85 ? 1.0 : (a.y < 0.94 ? 0.15 : -0.5);
        float p = lerp(1.0, 2.4, a.z * a.z);
        float s = 0.5 * dot(xy, xy);
        float corner = depth * 0.4 * a.w;
        float2 square = xy * xy;
        height = depth * (pow(max(s, 1e-6), p) - 1.0 / (1.2907 + p * (0.8611 + 0.8550 * p)));
        height += corner * (square.x * square.y - 0.1111111);
        slope = float2(t.x + t.y - 1.0, t.z + t.w - 1.0) * (tan(radians(0.22)) * halfMM * 2.4494897);
        slope += (b.x + b.y - 1.0) * (2.4494897 * 0.18) * xy.yx;
        slope += depth * p * pow(max(s, 1e-4), p - 1.0) * xy + 2.0 * corner * xy * square.yx;
        if (b.z < 0.33)
        {
            float edge = (b.w * 2.0 - 1.0) * (0.45 * 0.75);
            float side = floor(b.z * 12.0);
            bool alongX = side < 1.5;
            float signOfEdge = (side == 0.0 || side == 2.0) ? 1.0 : -1.0;
            float2 qr = alongX ? xy : xy.yx;
            float k = 0.5 * (1.0 + signOfEdge * qr.y);
            height += edge * ((1.0 - qr.x * qr.x) * k * k - 0.2222222);
            float2 g = edge * float2(-2.0 * qr.x * k * k, (1.0 - qr.x * qr.x) * k * signOfEdge);
            slope += alongX ? g : g.yx;
        }
    }
    float CavityIntegral(float x, float foot, float tail)
    {
        const float halfJoint = 1.5;
        float u = clamp(x + halfJoint, 0.0, halfJoint);
        return 0.6 * u + 0.4 * u * u * u / (3.0 * halfJoint * halfJoint) +
            clamp(x, 0.0, foot) + tail * (1.0 - exp(-max(x - foot, 0.0) / tail));
    }
    float Cavity(float x, float width, float foot, float tail)
    {
        float a = x - 0.5 * width;
        bool mirror = a < -1.5;
        float integralFrom = CavityIntegral(mirror ? -3.0 - a : a, foot, tail);
        return (CavityIntegral(x + 0.5 * width, foot, tail) - (mirror ? -integralFrom : integralFrom)) / width;
    }
};
TileRules tile;
float3 n = normalize(GeoNormal.yzx);
float3 a = abs(n);
bool alongZ = a.x >= a.y && a.x >= a.z;
bool horizontal = !alongZ && a.y >= a.z;
float3 tangent = alongZ ? float3(0,0,1) : float3(1,0,0);
float3 bitangent = horizontal ? float3(0,0,1) : float3(0,1,0);
tangent = normalize(tangent - dot(tangent, n) * n);
bitangent = normalize(bitangent - dot(bitangent, n) * n);
float3 positionM = LWCToFloat(PositionCm) * 0.01;
float wall = 1.0 - saturate(a.y * 2.0);

const float pitch = 0.15;
const float pitchMM = 150.0;
const float halfMM = 73.5;
const float jitter = 0.5 / pitchMM;
float2 sheet = MetresUV / 1.2;
float2 dx = ddx(sheet);
float2 dy = ddy(sheet);
float2 grid = sheet * 8.0;
grid += sin(grid.yx * pitch * float2(1.3089969, 1.6362461)) * (jitter * 0.9);
float2 cellF = floor(grid);
float2 local = grid - cellF;
float2 side = float2(local.x < 0.5 ? -1.0 : 1.0, local.y < 0.5 ? -1.0 : 1.0);
uint2 cell = tile.Wrap(cellF);
float2 own, neighbourU, neighbourV;
float turn, turnU, turnV, lip, lipU, lipV;
tile.SetOut(cell, jitter, own, turn, lip);
tile.SetOut(tile.Wrap(cellF + float2(side.x, 0.0)), jitter, neighbourU, turnU, lipU);
tile.SetOut(tile.Wrap(cellF + float2(0.0, side.y)), jitter, neighbourV, turnV, lipV);
float u = tile.JointRemap(local.x, side.x, own.x - turn * (local.y - 0.5), neighbourU.x - turnU * (local.y - 0.5));
float v = tile.JointRemap(local.y, side.y, own.y + turn * (local.x - 0.5), neighbourV.y + turnV * (local.x - 0.5));
float2 surface = (cellF + float2(u, v)) / 8.0;
float2 uv = tile.TextureUV(surface);
float2 uvDx = tile.TextureGradient(dx);
float2 uvDy = tile.TextureGradient(dy);
float4 d = tile.Packed(DataTex.SampleGrad(DataTexSampler, uv, uvDx, uvDy), DataSrgb);
float4 mask = tile.Packed(MaskTex.SampleGrad(MaskTexSampler, uv, uvDx, uvDy), MaskSrgb);
float grout = d.b;
float glaze = 1.0 - grout;

float4 h16 = tile.HashBytes(cell, 16u);
float4 h17 = tile.HashBytes(cell, 17u);
float2 localMM = (float2(u, v) - 0.5) * pitchMM;
float2 slope;
float height;
tile.Dish(cell, localMM / halfMM, halfMM, slope, height);
slope *= glaze / halfMM;

)FR")
        TEXT(R"FR(
float radius = 1.8 * lerp(0.85, 1.3, h17.y);
float2 cornerRect = abs(localMM) - (halfMM - 1.2);
float inside = -(length(max(cornerRect, 0.0)) + min(max(cornerRect.x, cornerRect.y), 0.0) - 1.2);
float2 outward = all(cornerRect > 0.0) ? normalize(cornerRect) :
    (cornerRect.x > cornerRect.y ? float2(1,0) : float2(0,1));
outward *= float2(localMM.x < 0.0 ? -1.0 : 1.0, localMM.y < 0.0 ? -1.0 : 1.0);
float2 pixelMM = 1200.0 * sqrt(dx * dx + dy * dy);
const float depth = 0.7;
float foot = radius - sqrt(max(radius * radius - (radius - depth) * (radius - depth), 0.0));
float edgeSlope;
if (inside >= 0.0)
{
    float rd = radius - min(inside, radius);
    float shoulder = rd / max(sqrt(max(radius * radius - rd * rd, 0.0)), 0.06);
    float lipStep = (abs(outward.x) * (lip - lipU) + abs(outward.y) * (lip - lipV)) * 0.12;
    float roll = 2.0 * lipStep / radius * saturate(1.0 - inside / radius);
    edgeSlope = max(shoulder + roll, 0.15 * shoulder) * smoothstep(foot - 0.12, foot + 0.22, inside);
}
else
    edgeSlope = 1.7 * depth * saturate((inside + 1.5) / 1.5) / 1.5;
slope -= outward * edgeSlope * saturate((2.0 * radius / max(pixelMM, 1e-3) - 1.0) / 3.0);

float2 faceUV = tile.TextureUV(surface * 2.0 + h17.zw);
float4 face = tile.Packed(FaceTex.SampleGrad(FaceTexSampler, faceUV, uvDx * 2.0, uvDy * 2.0), FaceSrgb);
float peel = 1.0 + (h17.x * 2.0 - 1.0) * 0.4;
float faceWeight = glaze * smoothstep(0.0, radius, inside);
slope += (face.rg - 0.5) * (peel * faceWeight / 14.285714);
slope += (face.ba - 0.5) * (grout / 0.8333333);
float2 tx = dx * 2048.0;
float2 ty = dy * 2048.0;
float mip = 0.5 * log2(max(max(dot(tx, tx), dot(ty, ty)), 1e-8));
float lostVariance = 3.7e-5 * peel * peel * faceWeight * smoothstep(-0.3, 3.8, mip);

float lot = 1.0 + 0.004 * ((tile.Hash(cell, 1u) & 65535u) * (2.0 / 65535.0) - 1.0) + (h16.w * 2.0 - 1.0) * 0.006;
float3 c = lerp(lerp(EdgeColor, GlazeColor, d.g) * lot, GroutColor, grout) * (0.75 + 0.5 * d.r);
float3 nTS = normalize(float3(-slope, 1.0));
c *= 1.0 + 0.6 * nTS.y * wall * glaze;
float distance = length(LWCToFloat(CameraCm) * 0.01 - positionM);
float viewFade = 1.0 - smoothstep(2.8, 8.0, distance);
float tail = 1.2 * radius;
float across = 1.5 * (0.6 + 0.4 / 3.0) + foot + tail;
float cavityMean = across * 4.0 / pitchMM;
float tone = 1.0 - 0.24 * cavityMean;
if (viewFade > 0.0)
{
    float tilePixels = pitchMM / max(max(pixelMM.x, pixelMM.y), 1e-3);
    float nearFade = 0.8 / (0.8 + max(distance - 0.35, 0.0));
    float dishTone = 0.42 * nearFade * height * glaze * saturate((tilePixels - 3.0) / 5.0);
    float cavity = tile.Cavity(max(inside, -1.5), max(dot(abs(outward), pixelMM), 0.05), foot, tail);
    tone += viewFade * (dishTone - 0.24 * (cavity - cavityMean));
}
c *= tone;

float glossLot = (h16.x * 2.0 - 1.0) * 0.03 - (h16.y < 0.14 ? lerp(0.04, 0.09, h16.z) : 0.0);
float smoothness = mask.r + glossLot * glaze;
float porous = max(grout, saturate((0.55 - smoothness) / 0.4));
if (WaterHeight >= -999.0)
{
    float above = positionM.z - WaterHeight;
    float wobble = 0.002 * (sin(MetresUV.x * 7.3) * 0.6 + sin(MetresUV.x * 17.9 + 1.7) * 0.4);
    float wet = above <= 0.0 ? 1.0 : 1.0 - smoothstep(0.02 + wobble, 0.06 + wobble, above);
    c *= 1.0 - 0.42 * wet * porous;
    float film = above > 0.0 ? wet : 0.0;
    smoothness = lerp(smoothness, max(smoothness, 0.90), film * (0.35 + 0.65 * porous));
    nTS = lerp(nTS, float3(0.0, 0.0, 1.0), film * porous * 0.6);
    float pixel = max(fwidth(positionM.z), 1e-5);
    float meniscus = 0.75 * saturate(1.0 - abs(above - 0.0014) / (0.0014 + pixel)) *
        saturate(0.0028 / pixel) * wall;
    smoothness = lerp(smoothness, 0.97, meniscus);
    nTS = normalize(lerp(nTS, float3(0.0, 0.75, 0.66), meniscus));
}

float3 tileNormal = normalize(n * nTS.z + tangent * nTS.x + bitangent * nTS.y).zxy;
float3 nx = ddx(tileNormal);
float3 ny = ddy(tileNormal);
float variance = 0.2 * (dot(nx, nx) + dot(ny, ny)) + lostVariance;
float perceptual = saturate(1.0 - smoothness);
TileNormal = tileNormal;
TileRoughness = sqrt(sqrt(saturate(pow(perceptual, 4.0) + min(variance, 0.18 * 0.18))));
TileAO = mask.g;
return max(c, 0.0);
)FR");

        bool ConfigureTile(UMaterial& Material, const FTilePalette& Palette)
        {
            auto* Data = PackedTexture(TEXT("PoolTile_Field_D"));
            auto* Mask = PackedTexture(TEXT("PoolTile_Field_S"));
            auto* Face = PackedTexture(TEXT("PoolTile_Face_F"));
            if (!Data || !Mask || !Face || Face->CompressionNoAlpha)
            {
                UE_LOG(LogTemp, Error, TEXT("Pool route tile needs the Field D/S data and all four channels of PoolTile_Face_F."));
                return false;
            }
            auto* FaceTexture = Node<UMaterialExpressionTextureObjectParameter>(Material);
            FaceTexture->ParameterName = TEXT("PoolTileFace");
            FaceTexture->Texture = Face;
            FaceTexture->AutoSetSampleType();

            Material.bTangentSpaceNormal = false;
            auto* Code = Node<UMaterialExpressionCustom>(Material);
            Code->Description = TEXT("Scene 4 DishDeep tile face and waterline");
            Code->OutputType = CMOT_Float3;
            Code->Code = TileShader;
            auto* GeoNormal = Node<UMaterialExpressionVertexInterpolator>(Material);
            GeoNormal->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>(Material));
            auto* WaterHeight = Node<UMaterialExpressionScalarParameter>(Material);
            WaterHeight->ParameterName = WaterHeightParameter;
            WaterHeight->DefaultValue = DryWaterY;

            Input(*Code, TEXT("MetresUV"), *Node<UMaterialExpressionTextureCoordinate>(Material));
            Input(*Code, TEXT("GeoNormal"), *GeoNormal);
            Input(*Code, TEXT("PositionCm"), *Node<UMaterialExpressionWorldPosition>(Material));
            Input(*Code, TEXT("CameraCm"), *Node<UMaterialExpressionCameraPositionWS>(Material));
            Input(*Code, TEXT("DataTex"), *Texture(Material, *Data));
            Input(*Code, TEXT("MaskTex"), *Texture(Material, *Mask));
            Input(*Code, TEXT("FaceTex"), *FaceTexture);
            Input(*Code, TEXT("DataSrgb"), *Scalar(Material, Data->SRGB ? 1.f : 0.f));
            Input(*Code, TEXT("MaskSrgb"), *Scalar(Material, Mask->SRGB ? 1.f : 0.f));
            Input(*Code, TEXT("FaceSrgb"), *Scalar(Material, Face->SRGB ? 1.f : 0.f));
            Input(*Code, TEXT("GlazeColor"), *Vector(Material, UnitySwatch(Palette.Glaze)));
            Input(*Code, TEXT("EdgeColor"), *Vector(Material, UnitySwatch(Palette.TileEdge)));
            Input(*Code, TEXT("GroutColor"), *Vector(Material, UnitySwatch(FLinearColor(.66f, .70f, .67f))));
            Input(*Code, TEXT("WaterHeight"), *WaterHeight);
            Output(*Code, TEXT("TileNormal"), CMOT_Float3);
            Output(*Code, TEXT("TileRoughness"), CMOT_Float1);
            Output(*Code, TEXT("TileAO"), CMOT_Float1);
            Code->RebuildOutputs();

            auto& Graph = *Material.GetEditorOnlyData();
            Graph.BaseColor.Connect(0, Code);
            Graph.Normal.Connect(1, Code);
            Graph.Roughness.Connect(2, Code);
            Graph.AmbientOcclusion.Connect(3, Code);
            return true;
        }

        bool GenerateFinish(EFinish Finish)
        {
            const TCHAR* NameOfFinish = MaterialName(Finish);
            const FString PackageName = FString(MaterialFolder) + NameOfFinish;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(Load(Finish));
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(NameOfFinish), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = BLEND_Opaque;
            Material->SetShadingModel(MSM_DefaultLit);
            if (Finish == EFinish::FireStairBlock || Finish == EFinish::Nosing)
            {
                auto& Graph = *Material->GetEditorOnlyData();
                const bool bNosing = Finish == EFinish::Nosing;
                const FLinearColor Color = bNosing ? UnitySwatch(FLinearColor(.24f, .27f, .31f))
                    : FLinearColor(.66f, .67f, .66f);
                Graph.BaseColor.Connect(0, Vector(*Material, Color));
                Graph.Roughness.Connect(0, Scalar(*Material, bNosing ? .65f : .85f));
            }
            else if (!ConfigureTile(*Material, Finish == EFinish::Field ? FieldPalette : CoursePalette))
            {
                if (bNew) Material->ClearFlags(RF_Public | RF_Standalone);
                return false;
            }

            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Pool route material %s failed shader compilation: %s."),
                            NameOfFinish, *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            if (bNew) FAssetRegistryModule::AssetCreated(Material);

            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, Material, *Filename, Args);
        }
    }

    bool Generate()
    {
        bool bOK = true;
        for (const auto Finish : {EFinish::Field, EFinish::Course, EFinish::FireStairBlock, EFinish::Nosing})
        {
            const bool bSaved = GenerateFinish(Finish);
            UE_LOG(LogTemp, Display, TEXT("Pool route finish %s: %s."), MaterialName(Finish), bSaved ? TEXT("saved") : TEXT("failed"));
            bOK &= bSaved;
        }
        return bOK;
    }
#endif
}
