#include "FrontRoomsPoolTileMaterial.h"

#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionWorldPosition.h"

namespace FrontRoomsPoolTileMaterial
{
    namespace
    {
        template<class T>
        T* Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        void Input(UMaterialExpressionCustom& Node, const TCHAR* Name, UMaterialExpression& Value, int32 Pin = 0)
        {
            auto& Entry = Node.Inputs.AddDefaulted_GetRef();
            Entry.InputName = Name;
            Entry.Input.Connect(Pin, &Value);
        }

        void Output(UMaterialExpressionCustom& Node, const TCHAR* Name, ECustomMaterialOutputType Type)
        {
            auto& Entry = Node.AdditionalOutputs.AddDefaulted_GetRef();
            Entry.OutputName = Name;
            Entry.OutputType = Type;
        }

        void Scalar(UMaterial& Material, UMaterialExpressionCustom& Code, const TCHAR* Name, float Value)
        {
            auto* Expression = Node<UMaterialExpressionConstant>(Material);
            Expression->R = Value;
            Input(Code, Name, *Expression);
        }

        void Vector(UMaterial& Material, UMaterialExpressionCustom& Code, const TCHAR* Name, FLinearColor Value)
        {
            auto* Expression = Node<UMaterialExpressionConstant4Vector>(Material);
            Expression->Constant = Value;
            Input(Code, Name, *Expression);
        }

        void Texture(UMaterial& Material, UMaterialExpressionCustom& Code, const TCHAR* Name, UTexture2D& Value)
        {
            auto* Expression = Node<UMaterialExpressionTextureObject>(Material);
            Expression->Texture = &Value;
            Expression->AutoSetSampleType();
            Input(Code, Name, *Expression);
        }

        // Desktop DishDeep, using the original FRTileSurfaceReal per-material spans, joint geometry and maps.
        const TCHAR TileBody[] = TEXT(R"FR(
struct TileRules
{
    uint Hash(uint2 c, uint salt)
    {
        uint h = c.x * 73856093u ^ c.y * 19349663u ^ salt * 83492791u;
        h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
        return h;
    }
    float HashUnit(uint2 c, uint salt) { return (Hash(c, salt) & 65535u) / 65535.0; }
    float4 HashBytes(uint2 c, uint salt)
    {
        uint h = Hash(c, salt);
        return float4(h & 255u, (h >> 8) & 255u, (h >> 16) & 255u, h >> 24) / 255.0;
    }
    uint2 Wrap(float2 cell, float2 period) { return (uint2)(cell - period * floor(cell / period)); }
    float2 TextureUV(float2 uv) { return float2(uv.x, 1.0 - uv.y); }
    float2 TextureGradient(float2 d) { return d * float2(1.0, -1.0); }
    void SetOut(uint2 cell, float2 jitter, out float2 offset, out float turn, out float lip)
    {
        float4 h = HashBytes(cell, 11u);
        offset = (h.xy * 2.0 - 1.0) * jitter;
        turn = h.w < 0.16 ? (h.w / 0.16 * 2.0 - 1.0) * 0.0043633 : 0.0;
        lip = (h.z * 2.0 - 1.0) * 1.7320508;
    }
    float JointRemap(float f, float side, float own, float neighbour, float joint)
    {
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
    float CavityIntegral(float x, float halfJoint, float foot, float tail)
    {
        float u = clamp(x + halfJoint, 0.0, halfJoint);
        return 0.6 * u + 0.4 * u * u * u / (3.0 * halfJoint * halfJoint) +
            clamp(x, 0.0, foot) + tail * (1.0 - exp(-max(x - foot, 0.0) / tail));
    }
    float Cavity(float x, float width, float halfJoint, float foot, float tail)
    {
        float a = x - 0.5 * width;
        bool mirror = a < -halfJoint;
        float from = CavityIntegral(mirror ? -2.0 * halfJoint - a : a, halfJoint, foot, tail);
        return (CavityIntegral(x + 0.5 * width, halfJoint, foot, tail) - (mirror ? -from : from)) / width;
    }
};
TileRules tile;
float2 sheet = tile.TextureUV(SurfaceUV);
float2 dx = ddx(sheet);
float2 dy = ddy(sheet);
float2 grid = max(TileGrid.xy, 1.0);
float2 pitchM = max(TileSpan.xy, 1e-3) / grid;
float2 pitchMM = pitchM * 1000.0;
float2 jitter = Form.y / pitchMM;
if (grid.y < 1.5) jitter.y = 0.0;
float2 joint = Joint.x / pitchMM;
float2 period = max(round(192.0 / pitchM), 1.0);
float2 g = sheet * grid;
g += float2(sin(g.y * pitchM.y * 1.3089969), sin(g.x * pitchM.x * 1.6362461)) * (jitter * 0.9);
float2 cellF = floor(g);
float2 f = g - cellF;
float2 side = float2(f.x < 0.5 ? -1.0 : 1.0, f.y < 0.5 ? -1.0 : 1.0);
uint2 cell = tile.Wrap(cellF, period);
float2 own, neighbourU, neighbourV;
float turn, turnU, turnV, lip, lipU, lipV;
tile.SetOut(cell, jitter, own, turn, lip);
tile.SetOut(tile.Wrap(cellF + float2(side.x, 0.0), period), jitter, neighbourU, turnU, lipU);
tile.SetOut(tile.Wrap(cellF + float2(0.0, side.y), period), jitter, neighbourV, turnV, lipV);
float ry = pitchM.y / pitchM.x;
float u = tile.JointRemap(f.x, side.x, own.x - turn * (f.y - 0.5) * ry, neighbourU.x - turnU * (f.y - 0.5) * ry, joint.x);
float v = tile.JointRemap(f.y, side.y, own.y + turn * (f.x - 0.5) / ry, neighbourV.y + turnV * (f.x - 0.5) / ry, joint.y);
float2 surface = (cellF + float2(u, v)) / grid;
float2 uv = tile.TextureUV(surface);
float2 uvDx = tile.TextureGradient(dx);
float2 uvDy = tile.TextureGradient(dy);
float4 d = DataMap.SampleGrad(DataMapSampler, uv, uvDx, uvDy);
float4 mask = MaskMap.SampleGrad(MaskMapSampler, uv, uvDx, uvDy);
float grout = d.b;
float glaze = 1.0 - grout;

float4 h16 = tile.HashBytes(cell, 16u);
float4 h17 = tile.HashBytes(cell, 17u);
float2 localMM = (float2(u, v) - 0.5) * pitchMM;
float2 halfMM = max(0.5 * pitchMM - 0.5 * Joint.x, 1.0);
float2 pixelMM = 1000.0 * TileSpan.xy * sqrt(dx * dx + dy * dy);
float2 slope = 0.0;
float height = 0.0;
if (Form.x > 0.0)
{
    tile.Dish(cell, localMM / halfMM, halfMM.x, slope, height);
    slope *= Form.x * glaze / halfMM;
}
float3 positionM = LWCToFloat(PositionCm) * 0.01;
float dist = length(LWCToFloat(CameraCm) * 0.01 - positionM);
float viewFade = 1.0 - smoothstep(2.8, 8.0, dist);
float tilePixels = min(pitchMM.x, pitchMM.y) / max(max(pixelMM.x, pixelMM.y), 1e-3);
float nearFade = 0.8 / (0.8 + max(dist - 0.35, 0.0));
float tone = 1.0 + viewFade * 0.42 * nearFade * height * Form.x * glaze * saturate((tilePixels - 3.0) / 5.0);
TileLostVariance = 0.0;
)FR");

        const TCHAR AnalyticFace[] = TEXT(R"FR(
float radius = Joint.y * lerp(0.85, 1.3, h17.y);
float corner = min(Joint.z, halfMM.x);
float2 q = abs(localMM) - (halfMM - corner);
float inside = -(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner);
float2 outward = all(q > 0.0) ? normalize(q) : (q.x > q.y ? float2(1,0) : float2(0,1));
outward *= float2(localMM.x < 0.0 ? -1.0 : 1.0, localMM.y < 0.0 ? -1.0 : 1.0);
float depth = Joint.w;
float halfJoint = max(0.5 * Joint.x, 1e-3);
float foot = radius - sqrt(max(radius * radius - (radius - depth) * (radius - depth), 0.0));
float edgeSlope;
if (inside >= 0.0)
{
    float rd = radius - min(inside, radius);
    float shoulder = rd / max(sqrt(max(radius * radius - rd * rd, 0.0)), 0.06);
    float lipStep = (abs(outward.x) * (lip - lipU) + abs(outward.y) * (lip - lipV)) * Form2.z;
    float roll = 2.0 * lipStep / radius * saturate(1.0 - inside / radius);
    edgeSlope = max(shoulder + roll, 0.15 * shoulder) * smoothstep(foot - 0.12, foot + 0.22, inside);
}
else
    edgeSlope = 1.7 * depth * saturate((inside + halfJoint) / halfJoint) / halfJoint;
slope -= outward * edgeSlope * saturate((2.0 * radius / max(pixelMM, 1e-3) - 1.0) / 3.0);

float2 faceScale = TileSpan.xy / 0.6;
float2 faceUV = tile.TextureUV(surface * faceScale + h17.zw);
float4 face = FaceMap.SampleGrad(FaceMapSampler, faceUV, uvDx * faceScale, uvDy * faceScale);
float peel = 1.0 + (h17.x * 2.0 - 1.0) * Form2.x;
float faceWeight = glaze * smoothstep(0.0, radius, inside);
slope += (face.rg - 0.5) * (peel * faceWeight / 14.285714);
slope += (face.ba - 0.5) * (grout / 0.8333333);
float2 tx = dx * (faceScale * 1024.0);
float2 ty = dy * (faceScale * 1024.0);
float lod = 0.5 * log2(max(max(dot(tx, tx), dot(ty, ty)), 1e-8));
TileLostVariance = 3.7e-5 * peel * peel * faceWeight * smoothstep(-0.3, 3.8, lod + FaceMipBias);

float tail = 1.2 * radius;
float across = halfJoint * (0.6 + 0.4 / 3.0) + foot + tail;
float cavityMean = across * 2.0 * (pitchMM.x + pitchMM.y) / (pitchMM.x * pitchMM.y);
float cavity = tile.Cavity(max(inside, -halfJoint), max(dot(abs(outward), pixelMM), 0.05), halfJoint, foot, tail);
tone -= 0.24 * (cavityMean + viewFade * (cavity - cavityMean));
)FR");

        const TCHAR MouldedFace[] = TEXT(R"FR(
float3 mapped = UnpackNormalMap(NormalMap.SampleGrad(NormalMapSampler, uv, uvDx, uvDy)).xyz;
mapped.xy *= float2(BumpScale, GreenSign * BumpScale);
slope -= mapped.xy / max(mapped.z, 0.2);
)FR");

        const TCHAR Finish[] = TEXT(R"FR(
float3 nTS = normalize(float3(-slope, 1.0));
float j = TileGrid.w * (tile.HashUnit(cell, 1u) * 2.0 - 1.0) + (h16.w * 2.0 - 1.0) * 0.006;
float odd = tile.HashUnit(cell, 2u) < Lot.x ? 1.0 : 0.0;
float3 shift = tile.HashUnit(cell, 3u) < 0.5 ? float3(-0.55, 0.0, 0.75) : float3(0.45, 0.2, -0.65);
float3 lot = 1.0 + j + odd * Lot.y * shift;
float chips = mask.a * Wear * glaze;
float thick = d.g * (1.0 - chips);
float3 c = lerp(lerp(EdgeColor.rgb, GlazeColor.rgb, thick) * lot, GroutColor.rgb, grout) * (0.75 + 0.5 * d.r);
float dirt = saturate(mask.b * Wear);
c = lerp(c, DirtColor.rgb, dirt * 0.55);
float wall = 1.0 - saturate(abs(GeoNormal.z) * 2.0);
c *= (1.0 + TileShade * nTS.y * wall * glaze) * tone;
float dg = (h16.x * 2.0 - 1.0) * Form.w - (h16.y < 0.14 ? lerp(0.04, 0.09, h16.z) : 0.0);
TileSmoothness = (lerp(mask.r, 0.35, chips) * (1.0 - 0.04 * Wear * glaze) - dirt * 0.18 + dg * glaze) * BaseSmoothness;
TileCavity = lerp(1.0, mask.g, CavityStrength);
)FR");
    }

    UMaterialExpressionCustom* Build(UMaterial& Material, const FSettings& Settings,
        const FInputs& Source, UMaterialExpressionCustom& SurfaceUV)
    {
        auto* Code = Node<UMaterialExpressionCustom>(Material);
        Code->Description = TEXT("Authored pool ceramic: DishDeep, packed swatches and grout");
        Code->OutputType = CMOT_Float3;
        auto* Position = Node<UMaterialExpressionWorldPosition>(Material);
        Position->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        Input(*Code, TEXT("PositionCm"), *Position);
        Input(*Code, TEXT("CameraCm"), *Node<UMaterialExpressionCameraPositionWS>(Material));
        Input(*Code, TEXT("SurfaceUV"), SurfaceUV);
        Input(*Code, TEXT("WorldTangent"), SurfaceUV, 2);
        Input(*Code, TEXT("WorldBitangent"), SurfaceUV, 3);
        Input(*Code, TEXT("GeoNormal"), SurfaceUV, 4);
        Texture(Material, *Code, TEXT("DataMap"), Source.Data);
        Texture(Material, *Code, TEXT("MaskMap"), Source.Mask);
        Vector(Material, *Code, TEXT("TileGrid"), Settings.Grid);
        Vector(Material, *Code, TEXT("TileSpan"), Source.TileSpan);
        Vector(Material, *Code, TEXT("Joint"), Settings.Joint);
        Vector(Material, *Code, TEXT("Form"), Settings.Form);
        Vector(Material, *Code, TEXT("Form2"), Settings.Form2);
        Vector(Material, *Code, TEXT("Lot"), Settings.Lot);
        Vector(Material, *Code, TEXT("GlazeColor"), Source.Glaze);
        Vector(Material, *Code, TEXT("EdgeColor"), Settings.Edge);
        Vector(Material, *Code, TEXT("GroutColor"), Settings.Grout);
        Vector(Material, *Code, TEXT("DirtColor"), Settings.Dirt);
        Scalar(Material, *Code, TEXT("Wear"), Settings.Wear);
        Scalar(Material, *Code, TEXT("TileShade"), Settings.Shade);
        Scalar(Material, *Code, TEXT("BaseSmoothness"), Source.Smoothness);
        Scalar(Material, *Code, TEXT("CavityStrength"), Source.Cavity);

        Code->Code = TileBody;
        if (Settings.UsesFaceMap())
        {
            Texture(Material, *Code, TEXT("FaceMap"), *Source.Face);
            Scalar(Material, *Code, TEXT("FaceMipBias"), Source.Face->GetSizeX() < 1024 ? 1.f : 0.f);
            Code->Code += AnalyticFace;
        }
        else
        {
            Texture(Material, *Code, TEXT("NormalMap"), *Source.Normal);
            Scalar(Material, *Code, TEXT("BumpScale"), Source.BumpScale);
            Scalar(Material, *Code, TEXT("GreenSign"), Source.Normal->bFlipGreenChannel ? -1.f : 1.f);
            Code->Code += MouldedFace;
        }
        Code->Code += Finish;
        // FBX inverts V, so its mesh bitangent is the inverse of the Unity mesh frame.
        Code->Code += Source.bMeshUV
            ? TEXT("TileNormal = normalize(mul(nTS * float3(1.0, -1.0, 1.0), Parameters.TangentToWorld));\n")
            : TEXT("TileNormal = normalize(WorldTangent * nTS.x + WorldBitangent * nTS.y + GeoNormal * nTS.z);\n");
        Code->Code += TEXT("return max(c, 0.0);\n");

        Output(*Code, TEXT("TileNormal"), CMOT_Float3);
        Output(*Code, TEXT("TileSmoothness"), CMOT_Float1);
        Output(*Code, TEXT("TileCavity"), CMOT_Float1);
        Output(*Code, TEXT("TileLostVariance"), CMOT_Float1);
        Code->RebuildOutputs();
        return Code;
    }

    UMaterialExpressionCustom* FilterRoughness(UMaterial& Material, const FSettings& Settings,
        UMaterialExpressionCustom& Tile, UMaterialExpression& Smoothness, int32 SmoothnessPin,
        UMaterialExpression& WorldNormal, int32 NormalPin)
    {
        auto* Filter = Node<UMaterialExpressionCustom>(Material);
        Filter->Description = TEXT("Pool glaze normal variance and native roughness");
        Filter->OutputType = CMOT_Float1;
        Input(*Filter, TEXT("Smoothness"), Smoothness, SmoothnessPin);
        Input(*Filter, TEXT("TileWorldNormal"), WorldNormal, NormalPin);
        Input(*Filter, TEXT("LostVariance"), Tile, Pins::LostVariance);
        Scalar(Material, *Filter, TEXT("VarianceCap"), FMath::Max(.18f, Settings.Lot.B));
        Filter->Code = TEXT(R"FR(
float3 nx = ddx(TileWorldNormal), ny = ddy(TileWorldNormal);
float variance = 0.20 * (dot(nx, nx) + dot(ny, ny)) + LostVariance;
float perceptual = saturate(1.0 - Smoothness);
return sqrt(sqrt(saturate(pow(perceptual, 4.0) + min(variance, VarianceCap * VarianceCap))));
)FR");
        return Filter;
    }
}
#endif
