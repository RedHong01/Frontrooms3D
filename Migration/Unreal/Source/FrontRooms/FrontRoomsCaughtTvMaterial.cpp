#include "FrontRoomsCaughtTvMaterial.h"

#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    constexpr TCHAR Name[] = TEXT("M_CaughtTv");
    constexpr TCHAR PackageName[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_CaughtTv");
    constexpr TCHAR ObjectName[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_CaughtTv.M_CaughtTv");
}

const TCHAR* FrontRoomsCaughtTvMaterial::Path()
{
    return ObjectName;
}

UMaterialInterface* FrontRoomsCaughtTvMaterial::Load()
{
    // An editor builds shaders when they are first drawn, and the screen would be black until then.
    return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, ObjectName, nullptr, LOAD_NoWarn));
}

#if WITH_EDITOR
namespace
{
    // Unity's FrontRoomsCaughtTvGlass and FrontRoomsCaughtTvScreen in one. The glass is met by each pixel's own ray and drawn at the display's
    // resolution: its snow, stripes and words never pass through the stage camera's temporal smoothing. The maths is in the root of the
    // light, as a television's luma; every cue is eased and the snow keeps any pixel's swing under .08 of relative luminance.
    constexpr TCHAR Shader[] = TEXT(R"FR(
struct Tube
{
    float Sq(float x) { return x * x; }
    float H1(float x) { return frac(sin(x * 12.9898 + 4.137) * 43758.5453); }
    float Tri(float x) { return abs(frac(x) * 2.0 - 1.0) * 2.0 - 1.0; }

    float H3(uint x, uint y, uint f)
    {
        uint h = (x * 1597334673u) ^ (y * 3812015801u) ^ (f * 2798796415u);
        h ^= h >> 16; h *= 0x7feb352du;
        h ^= h >> 15; h *= 0x846ca68bu;
        h ^= h >> 16;
        return (float)h * (1.0 / 4294967296.0);
    }

    float Box(float2 p, float2 b, float r)
    {
        float2 q = abs(p) - b + r;
        return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
    }

    float Raster(float2 p, float2 b, float r, float bow)
    {
        float2 t = saturate(abs(p) / b);
        return Box(p, b + bow * (1.0 - t.yx * t.yx), r);
    }

    // One light the glass mirrors: where the ray meets its plane, inside its soft rectangle.
    float Ceiling(float3 P, float3 R, float3 c, float2 h, float soft)
    {
        float t = (c.y - P.y) / max(R.y, 1e-4);
        float2 e = 1.0 - smoothstep(1.0 - soft, 1.0 + soft, abs((P.xz + R.xz * t - c.xz) / h));
        return step(1e-3, R.y) * step(0.0, t) * e.x * e.y;
    }

    float Wall(float3 P, float3 R, float3 c, float2 h, float soft)
    {
        float t = (c.z - P.z) / max(R.z, 1e-4);
        float2 e = 1.0 - smoothstep(1.0 - soft, 1.0 + soft, abs((P.xy + R.xy * t - c.xy) / h));
        return step(1e-3, R.z) * step(0.0, t) * e.x * e.y;
    }

    float3 Shown(float3 x) { return lerp(1.055 * pow(max(x, 1e-8), 1.0 / 2.4) - 0.055, 12.92 * x, step(x, 0.0031308)); }
    float3 Light(float3 x) { return lerp(pow(max((x + 0.055) / 1.055, 0.0), 2.4), x / 12.92, step(x, 0.04045)); }
};
Tube T;
const float3 Luma = float3(0.2126, 0.7152, 0.0722);
const float Turn = 6.2831853;

float3 Kept = Texture2DSampleLevel(TvCopy, TvCopySampler, UV, 0).rgb;
if (TvScreen.x <= 0.0) return Kept;

float3 Room = max(Texture2DSampleLevel(TvStage, TvStageSampler, UV, 0).rgb, 0.0) * TvScreen.w;

)FR")
        TEXT(R"FR(// ---- where this pixel's ray meets the swollen glass, and whether the bezel lets it through
float2 Half = TvGlassB.xy;
float2 Sag = TvGlassA.yz * TvGlassA.x;
float3 Ray = TvRayZ.xyz + TvRayX.xyz * (UV.x * 2.0 - 1.0) + TvRayY.xyz * (1.0 - UV.y * 2.0);
Ray /= min(Ray.z, -1e-4);
float3 P = 0.0;
float2 n = 0.0;
float Swell = 0.5 * (Sag.x + Sag.y);
[unroll] for (int Step = 0; Step < 5; ++Step)
{
    P = TvEye.xyz + Ray * (Swell - TvEye.z);
    n = P.xy / Half;
    Swell = Sag.x * (1.0 - n.x * n.x) + Sag.y * (1.0 - n.y * n.y);
}
float2 Hole = TvEye.xy + Ray.xy * (TvOpen.z - TvEye.z);
float2 In = (TvOpen.xy - abs(Hole)) / max(fwidth(Hole), 1e-6);
float Through = saturate(min(In.x, In.y) + 0.5);
float2 On = (1.0 - abs(n)) / max(fwidth(n), 1e-6);
float Pane = saturate(min(On.x, On.y) + 0.5);

float2 uv = n * 0.5 + 0.5;                                  // the glass, 0..1, y up
float2 uvX = ddx(uv), uvY = ddy(uv);
float asp = Half.x / Half.y, aspect = TvGlassB.z, first = TvGlassA.w;
float2 f0 = 0.5 + 0.5 * float2(n.x * asp / aspect, n.y) * first;   // where this point stood in the first frame
float2 px = floor(UV * TvGlassF.xy);
float t = TvSnowA.w;
uint f = (uint)(t * 30.0 + 0.5);
float yd = 1.0 - f0.y;

// ---- the picture, its lines shifted by a slow wave, the middle of the frame left still
float Side = lerp(TvSnowF.w, 1.0, smoothstep(TvSnowG.x, TvSnowG.y, abs(f0.x * 2.0 - 1.0)));
float Wave = sin(Turn * (yd + t * 0.06)) + 0.4 * sin(Turn * (2.5 * yd - t * 0.25) + 1.3);
float2 at = uv + float2(TvSnowF.z * Side * Wave * (1.0 / 1.4) * aspect / (asp * first), 0.0);

// A change of channel, four steps of a thirtieth: the old picture torn sideways, noise, the new one as a torn ghost, then clean, rolling into
// its lock with the blanking bar between two pictures.
float Turned = floor(saturate(TvBackA.x) * 3.999), Hiss = 0.0, Seam = 1.0;
bool Changes = TvBackA.x >= 0.0;
bool Fresh = !Changes || Turned > 1.5;
if (Changes)
{
    float Seed = TvBackB.z + Turned * 7.0;
    float Tear = Turned < 0.5 ? 0.07 : Turned < 1.5 ? 0.20 : Turned < 2.5 ? 0.11 : 0.025;
    Hiss = Turned < 0.5 ? 0.30 : Turned < 1.5 ? 0.85 : Turned < 2.5 ? 0.55 : 0.18;
    float Zig = T.Tri(uv.y * 2.3 + T.H1(Seed)) + 0.55 * T.Tri(uv.y * 6.1 + T.H1(Seed + 1.0)) + 0.30 * T.Tri(uv.y * 15.0 + T.H1(Seed + 2.0));
    at.x += Tear * (0.55 * Zig + 0.35 * (T.H1(floor(uv.y * 240.0) * 0.37 + Seed) - 0.5));
}
if (Fresh && TvBackB.w > 0.0005)
{
    float Rolled = at.y + TvBackB.w;
    at.y = frac(Rolled);
    Seam = smoothstep(0.0, 0.012, abs(Rolled - 1.0) - 0.022);
}
float2 NowAt = 0.5 + (at - 0.5) * TvGlassG.xy, OldAt = 0.5 + (at - 0.5) * TvBackC.xy;
float2 Flip = float2(1.0, -1.0);
float3 Now = Texture2DSampleGrad(TvPicture, TvPictureSampler, float2(NowAt.x, 1.0 - NowAt.y), uvX * TvGlassG.xy * Flip, uvY * TvGlassG.xy * Flip).rgb * TvBackA.y;
float3 Old = Texture2DSampleGrad(TvBefore, TvBeforeSampler, float2(OldAt.x, 1.0 - OldAt.y), uvX * TvBackC.xy * Flip, uvY * TvBackC.xy * Flip).rgb * TvBackA.z;
float3 Own = sqrt(max(Fresh ? Now : Old, 0.0));
float p = dot(Own, Luma);
float3 Tint = (Own - p) * TvBackB.x;
p *= lerp(0.35, 1.0, Seam);
if (!Fresh) p = lerp(TvGlassD.w, p, TvBackA.w);
p = saturate((p * (1.0 + TvSnowD.w) - 0.30) * (1.0 + TvSnowE.z) + 0.30);
p = lerp(TvGlassD.w, p, TvGlassC.w);
float2 InkAt = float2(0.5 + 0.5 * n.x * 0.75, 0.5 - 0.5 * n.y);
float Ink = Texture2DSampleGrad(TvWords, TvWordsSampler, InkAt, uvX * float2(0.75, -1.0), uvY * float2(0.75, -1.0)).r;
p = lerp(p, 0.90, Ink * TvGlassG.w);

)FR")
        TEXT(R"FR(// ---- the snow: cells wider than tall, each line with a phase of its own, thinner on the dark stripes
float Keep = TvGlassD.z;
float Stripe = TvSnowF.x > 0.0 ? 0.5 + 0.5 * cos(Turn * floor(f0.x * TvGlassF.x) / max(TvSnowF.y, 2.0)) : 0.0;   // 1 on a dark one
uint Row = (uint)((px.y + 0.5) * TvSnowE.x / TvGlassF.y);
float Cell = (px.x + 0.5) * TvSnowE.x / (TvGlassF.y * max(TvSnowE.y, 0.1)) + T.H3(Row, 11u, f) * 8.0;
uint Column = (uint)Cell;
float Grain = lerp(T.H3(Column, Row, f), T.H3(Column + 1u, Row, f), frac(Cell));
p = lerp(p, lerp(TvGlassD.w, 0.30, TvGlassC.w), TvSnowA.z);
float q = p;
float Amp = min(lerp(TvSnowA.y, TvGlassD.x, TvGlassD.y), 0.02 / max(q, 1e-3));   // +-a at level q swings the light 4qa
p += (Grain - 0.5) * 2.0 * Amp * (1.0 - TvSnowG.z * Stripe * Keep);
p = lerp(p, 0.33 + (Grain - 0.5) * 0.36, Hiss);             // the change's noise, round the pictures' middle level
p *= 1.0 - TvSnowC.x * Keep * (0.5 + 0.5 * cos(Turn * f0.y * TvSnowE.x));

// ---- two soft bars rolling up the picture, one pass in 16.7 s; the first frame's dark corners; the stripes last
float Shade = 1.0 + TvSnowB.y * (exp(-T.Sq((frac(yd + t * 0.06) - 0.5) * 5.0)) - 0.35);
Shade *= 1.0 + TvGlassF.z * (exp(-T.Sq((frac(yd + t * 0.06 + 0.37) - 0.5) * 5.0)) - 0.35);
float2 v = min(abs(f0 - 0.5), 0.62);
Shade *= 1.0 - TvSnowC.y * dot(v, v) * 1.6;
p *= Shade;
// The step follows the level (.026 q is under 1/17 of contrast on any panel), but never under the floor a dark wall needs.
float Ridge = min(TvSnowF.x, max(min(TvSnowG.w, TvSnowF.x), 0.026 * q * Shade));
p += Ridge * Keep * (1.0 - 2.0 * Stripe);

)FR")
        TEXT(R"FR(// ---- the tube: its falloff, the raster's rounded edge with a dark unlit margin, the glass's grey
float2 g = float2(n.x * asp, n.y);                          // glass half heights
float d = T.Raster(g, float2(asp, 1.0) - TvGlassE.z - TvGlassE.y, TvGlassE.x, TvGlassE.y);   // the raster's edge, negative inside
p *= 1.0 - TvGlassC.y * smoothstep(0.45, 1.30, length(n * float2(0.92, 0.98)));
p *= 1.0 - 0.28 * TvGlassF.w * smoothstep(-0.22, 0.0, d);
float Grey = TvGlassC.x;
p = Grey + p * (1.0 - Grey);
// The dark margin mirrors the picture's edge, soft and faint, under the raster's halation.
float Out = max(d, 0.0);
float2 EdgeAt = 0.5 + (clamp(uv, 0.05, 0.95) - 0.5) * TvGlassG.xy;
float EdgeLight = dot(Texture2DSampleLevel(TvPicture, TvPictureSampler, float2(EdgeAt.x, 1.0 - EdgeAt.y), TvGlassG.z).rgb, Luma);
float Margin = Grey * 0.70 + 0.05 * exp(-Out / 0.03) + 0.22 * sqrt(max(EdgeLight, 0.0)) * TvGlassC.w * exp(-Out / 0.06);
float Soft = max(fwidth(d), 1e-4);
p = lerp(p, Margin, smoothstep(-Soft, Soft, d) * TvGlassF.w);
// The glass's edge catches the room's light, hottest on one shoulder (the lamp stands to the viewer's left), a hair inside.
float Rim = T.Raster(g, float2(asp, 1.0) - 0.004, TvGlassE.x * 1.05, 0.0);
float Shoulder = saturate(dot(normalize(n + 1e-4), float2(-0.6, 0.8)));
p += TvGlassE.w * (0.18 + 0.82 * T.Sq(T.Sq(Shoulder))) * exp(-T.Sq((Rim + 0.026) / 0.012));

// ---- the room in the glass: a convex mirror, about 4 % head on. In the room's own axes, from the middle of the glass.
float3 N = normalize(float3(2.0 * Sag * P.xy / (Half * Half), 1.0));
float3 V = normalize(TvEye.xyz - P);
float3 R = reflect(-V, N);
float3 At = float3(P.x, P.y * TvLean.x - P.z * TvLean.y, P.y * TvLean.y + P.z * TvLean.x);
R = float3(R.x, R.y * TvLean.x - R.z * TvLean.y, R.y * TvLean.y + R.z * TvLean.x);
float Fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(N, V)), 5.0);
float Mirrored = 5.0 * T.Ceiling(At, R, float3(-0.75, 2.75 - TvOpen.w, 1.5), 0.30, 0.22) +
    0.95 * T.Wall(At, R, float3(1.35, 1.05 - TvOpen.w, 3.4), float2(0.45, 1.05), 0.30) + 0.10 * saturate(0.5 + 0.5 * R.y);
float3 Glass = max(p + Tint * (1.0 - Grey), 0.0);
Glass = Glass * Glass + Fresnel * Mirrored * TvGlassC.z;

// ---- the whole screen: from the copy to the stage's picture, by eye; a step of dither where the dark room would band
float3 Seen = lerp(Room, Glass * Pane, Through);
Seen = saturate(lerp(dot(Seen, Luma), Seen, TvScreen.y));
float3 Mixed = lerp(sqrt(max(Kept, 0.0)), sqrt(Seen), saturate(TvScreen.x));
float2 Dot = floor(UV * float2(TvEye.w, TvRayX.w));
float3 Coded = saturate(T.Shown(Mixed * Mixed) + (T.H3((uint)Dot.x, (uint)Dot.y, (uint)TvScreen.z) - 0.5) * (1.0 / 255.0) * saturate(TvScreen.x));
return T.Light(Coded);
)FR");

    template<class T>
    T* Add(UMaterial& Material, int32 Y)
    {
        auto* Node = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Node->Material = &Material;
        Node->MaterialExpressionEditorX = -500;
        Node->MaterialExpressionEditorY = Y;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }
}

bool FrontRoomsCaughtTvMaterial::Generate()
{
    auto* Black = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
    if (!Black) return false;
    UPackage* Package = CreatePackage(PackageName);
    auto* Material = LoadObject<UMaterial>(nullptr, ObjectName, nullptr, LOAD_NoWarn);
    const bool bNew = !Material;
    if (bNew) Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->GetExpressionCollection().Empty();
    Material->MaterialDomain = MD_UI;
    Material->BlendMode = BLEND_Translucent;
    Material->SetShadingModel(MSM_Unlit);
    auto* Function = Add<UMaterialExpressionCustom>(*Material, 0);
    Function->MaterialExpressionEditorX = 0;
    Function->Description = TEXT("The caught television");
    Function->OutputType = CMOT_Float3;
    Function->Code = Shader;

    int32 Y = -400;
    const auto Connect = [&](FName Input, UMaterialExpression* Node, int32 Pin)
    {
        auto& Entry = Function->Inputs.AddDefaulted_GetRef();
        Entry.InputName = Input;
        Entry.Input.Connect(Pin, Node);
        Y += 120;
    };
    Function->Inputs.Empty();
    Connect(TEXT("UV"), Add<UMaterialExpressionTextureCoordinate>(*Material, Y), 0);
    for (const FName Texture : {Copy, Stage, Picture, Before, Words})
    {
        auto* Node = Add<UMaterialExpressionTextureObjectParameter>(*Material, Y);
        Node->ParameterName = Texture;
        Node->Texture = Black;
        Node->AutoSetSampleType();
        Connect(Texture, Node, 0);
    }
    TArray<FName> Vectors{Eye, RayX, RayY, RayZ, Open, Lean, GlassA, GlassB, GlassC, GlassD, GlassE, GlassF, GlassG};
    Vectors.Append(Snow, UE_ARRAY_COUNT(Snow));
    Vectors.Append({BackA, BackB, BackC, Screen});
    for (const FName Vector : Vectors)
    {
        auto* Node = Add<UMaterialExpressionVectorParameter>(*Material, Y);
        Node->ParameterName = Vector;
        Node->DefaultValue = FLinearColor::Transparent;
        Connect(Vector, Node, 5);
    }
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Function);
    auto* There = Add<UMaterialExpressionScalarParameter>(*Material, Y);
    There->ParameterName = Seen;
    There->DefaultValue = 1.f;
    Material->GetEditorOnlyData()->Opacity.Connect(0, There);
    Material->PostEditChange();
    if (FApp::CanEverRender())
        if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
        {
            Resource->FinishCompilation();
            if (!Resource->GetCompileErrors().IsEmpty())
            {
                UE_LOG(LogTemp, Error, TEXT("Caught television material: %s"), *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                return false;
            }
        }

    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, Material, *Filename, Args);
}
#endif
