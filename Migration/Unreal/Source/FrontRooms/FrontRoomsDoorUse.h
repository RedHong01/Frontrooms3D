#pragma once

#include "CoreMinimal.h"

class AActor;
class UPrimitiveComponent;

/**
 * What hands, shoes and carts did to a map door in thirty years. The finishes of doors and frames carry it (FinishOf), but show it
 * only on parts that Dress has given a number: everything else that wears the same finish stays as it was. All parts of one door, whole
 * or broken, get the same number, so its marks stay where they are when it is struck. 0 is a new door.
 */
namespace FrontRoomsDoorUse
{
    /** Which of a part's own numbers the finish reads. */
    inline constexpr int32 DataSlot = 0;

    inline const FName Parameter(TEXT("FrontRoomsDoorUse"));

    enum class EFinish : uint8 { None, Wood, Steel, Saddle };

    inline EFinish FinishOf(const FString& Surface)
    {
        if (Surface.StartsWith(TEXT("Door_Veneer")) && !Surface.Contains(TEXT("OfficeWear"))) return EFinish::Wood;
        if (Surface == TEXT("Door_Frame") || Surface == TEXT("Prop_WoodWalnut")) return EFinish::Wood;
        if (Surface == TEXT("Prop_SteelBrown") || Surface.StartsWith(TEXT("Door_BackOfHouse_Map"))) return EFinish::Steel;
        return Surface == TEXT("Prop_WoodOak") ? EFinish::Saddle : EFinish::None;
    }

    /** Gives a map door that InitializeDoor has just dressed its number, above 0 to 1, and lets its levers hang a little. */
    void Dress(AActor& Door, float Use);
    /** The same for the frame of an inside window of the map. */
    void DressWindow(AActor& Window, float Use);
    /** Gives every part of a door the number that Source has. On a part that is drawn mirrored through the wall it is below 0. */
    void Spread(const UPrimitiveComponent& Source);

    /**
     * A window's number is higher by two. Its frame has the parts of a door's, so its own place is turned into that of a door: the
     * opening narrowed to a door's and lifted to the height of its head.
     *
     * Works in the door's own frame in metres: x along the opening from the hinge jamb, y through the wall, z up, which leaf, frame,
     * broken leaf and saddle share. Follows FrontRoomsWallEdgeShader::Noise. In three parts because a compiler takes only so long a text.
     */
    inline constexpr TCHAR Shader[] = TEXT(R"FRDOOR(
UseSmoothness = Smoothness;
UseCavity = Cavity;
[branch]
if (abs(Use) < 1e-5) return Color;
FREdge edge;
float3 p = LocalCm * 0.01;
p.y *= Use < 0.0 ? -1.0 : 1.0;
const bool window = abs(Use) > 1.5;
float across_ = p.x;
if (window)
{
    across_ = p.y;
    p = float3(0.5 + p.y - clamp(p.y, -0.2015, 0.2015), p.x, p.z + 0.0985);
}
uint door = edge.Scramble((uint)(abs(Use) * 1048575.0)) & 0xffffu;
const bool steel = Finish > 1.5 && Finish < 2.5, saddle = Finish > 2.5;
uint face = p.y < 0.0 ? 977u : 0u, seed = door + face;
float lot = edge.Knot(int2(door, 3), 5u), warm = edge.Knot(int2(door, 9), 6u), sheen = edge.Knot(int2(door, 21), 7u);

float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.2));
if (IsOrthoProjection(ResolvedView)) px = 0.02 / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-6) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0));
px = max(px, 1e-5);

float3 color = Color;
float smoothness = Smoothness, cavity = Cavity;
// What lies under the finish: pale wood, or the red primer and the sheet itself.
const float3 under = steel ? float3(0.205, 0.105, 0.075) : float3(0.40, 0.245, 0.125);
const float3 grease = steel ? float3(0.80, 0.75, 0.66) : float3(0.60, 0.52, 0.42);

if (saddle)
{
    // The varnish of the saddle went in the first year. The middle is trodden grey, dirt stays at both feet of the slope.
    float walk = smoothstep(0.02, 0.22, p.x) * (1.0 - smoothstep(0.80, 0.98, p.x));
    float trodden = saturate(exp(-(p.y * p.y) / 0.0030) * (0.55 + 0.6 * walk) * (0.55 + 0.9 * edge.Rough(float2(p.x * 7.0, p.y * 26.0), door + 1u)));
    color = lerp(color * 0.52, float3(0.135, 0.105, 0.072) * (0.72 + 0.6 * edge.Soft(float2(p.x * 60.0, p.y * 900.0), door + 2u)), 0.88 * trodden);
    float foot = smoothstep(0.060, 0.074, abs(p.y));
    color *= 1.0 - 0.45 * foot * (0.5 + 0.7 * edge.Rough(float2(p.x * 15.0, 2.5), door + 3u));
    UseSmoothness = lerp(smoothness - 0.08, 0.20, trodden);
    return max(color, 0.0);
}

// No two doors came from one can, nor from one year.
color *= 0.88 + 0.24 * lot;
color *= float3(1.0 + 0.05 * (warm - 0.5), 1.0, 1.0 - 0.08 * (warm - 0.5));
smoothness += 0.10 * (sheen - 0.5);

)FRDOOR");

    inline constexpr TCHAR ShaderLeaf[] = TEXT(R"FRDOOR(
const bool leaf = !window && abs(p.y) < 0.030 && p.x > 0.0043 && p.x < 0.9968 && p.z < 2.0965;
if (leaf)
{
    float plane = smoothstep(0.0210, 0.0217, abs(p.y));
    // Hands round the lever, and above it where one leans on a door that swings both ways.
    float2 reach = (p.xz - float2(0.905, 1.05)) / float2(0.105, 0.20), lean = (p.xz - float2(0.80, 1.27)) / float2(0.15, 0.24);
    float hand = exp(-1.3 * dot(reach, reach)) * (0.45 + 1.0 * edge.Rough(p.xz * float2(15.0, 11.0), seed + 1u));
    float push = exp(-1.3 * dot(lean, lean)) * (0.35 + 1.0 * edge.Rough(p.xz * float2(9.0, 7.0), seed + 2u)) * (0.4 + 0.8 * sheen);
    float film = saturate(hand + 0.6 * push);
    color *= lerp(float3(1.0, 1.0, 1.0), grease, 0.95 * film);
    smoothness += 0.09 * film;
    // Rings and keys under the lever.
    float2 under_ = (p.xz - float2(0.885, 0.925)) / float2(0.060, 0.065);
    float keys = smoothstep(0.78, 0.92, edge.Soft(float2(p.x * 190.0 + 5.0 * edge.Soft(p.xz * 31.0, seed + 4u), p.z * 34.0), seed + 5u)) * exp(-dot(under_, under_));
    color = lerp(color, under * 0.75, 0.50 * keys * saturate(0.0045 / px));

    // Shoes that shove it open.
    float top = 0.27 + 0.15 * (edge.Soft(float2(p.x * 3.5, 1.5), seed + 6u) - 0.5) + 0.06 * (lot - 0.5);
    float kick = smoothstep(0.012, 0.05, p.z) * (1.0 - smoothstep(top - 0.10, top + 0.06, p.z));
    float haze = kick * smoothstep(0.30, 0.72, edge.Rough(p.xz * float2(8.0, 17.0), seed + 7u));
    color = lerp(color, color * 0.70 + under * 0.075, 0.82 * haze);
    smoothness -= 0.17 * haze;
    float swipe = p.z + 0.07 * sin(p.x * 9.0 + 6.28 * warm);
    float rubber = smoothstep(0.72, 0.82, edge.Soft(float2(p.x * 7.0, swipe * 95.0), seed + 8u)) * smoothstep(0.50, 0.66, edge.Soft(p.xz * float2(5.0, 12.0), seed + 9u)) * kick;
    color = lerp(color, color * 0.22 + 0.004, 0.72 * rubber);
    // Trolleys leave a band of long scratches at the height of their edge.
    float2 band = float2(p.z - (0.62 + 0.16 * warm), p.z - (0.30 + 0.10 * sheen)) / float2(0.045, 0.035);
    float cart = exp(-band.x * band.x) + 0.8 * exp(-band.y * band.y);
    float drag = p.z + 0.004 * edge.Soft(float2(p.x * 6.0, 4.5), seed + 10u) + 0.012 * p.x * (warm - 0.5);
    float drags = smoothstep(0.80, 0.90, edge.Soft(float2(p.x * 2.6, drag * 400.0), seed + 11u)) * smoothstep(0.42, 0.62, edge.Soft(float2(p.x * 4.5, p.z * 24.0), seed + 12u)) * cart;
    color = lerp(color, under * 0.85, 0.62 * saturate(drags) * plane * saturate(0.006 / px));
    smoothness -= 0.12 * saturate(drags) * plane;

    // The edges: hands at the lever, shoes at the foot. Finish gone first, then splinters.
    float height = smoothstep(0.72, 0.92, p.z) * (1.0 - smoothstep(1.25, 1.50, p.z)), low = 1.0 - smoothstep(0.06, 0.55, p.z);
    float latch = 0.995 - p.x, bottom = max(p.z - 0.015, 0.0), stile = max(p.x - 0.0142, 0.0);
    float blow = smoothstep(0.56, 0.80, edge.Soft(float2(p.z * 5.5, 3.5), seed + 13u)), blowFoot = smoothstep(0.52, 0.78, edge.Soft(float2(p.x * 6.5, 5.5), seed + 14u));
    float2 at = 0.0;
    float gone = -1.0;
    [branch]
    if (min(latch, min(bottom, stile)) < 0.03)
    {
        float a = edge.Lost(float2(latch * 2.6, p.z * 1.6), saturate(0.30 + 0.55 * height + 0.5 * low), blow * 0.9, 1.35, false, seed + 40u);
        float b = edge.Lost(float2(bottom * 2.4, p.x * 1.6), 0.55, blowFoot * 0.8, 1.35, false, seed + 41u);
        float c = edge.Lost(float2(stile * 5.0, p.z * 1.6), 0.15 + 0.5 * low, blow * 0.5, 1.0, false, seed + 42u);
        gone = max(a, max(b, c));
    }
    float bare = smoothstep(0.0, 0.03 + px * 14.0, gone);
    float rim = bare * (1.0 - bare) * 4.0;
    color = lerp(color, under * (0.72 + 0.50 * edge.Soft(p.xz * float2(700.0, 190.0), seed + 15u)) * lerp(0.42, 1.0, smoothstep(0.004, 0.06, bottom)), 0.86 * bare);
    if (steel) color = lerp(color, float3(0.20, 0.195, 0.19), 0.8 * smoothstep(0.10, 0.16, gone));
    color *= 1.0 - 0.35 * rim;
    smoothness -= 0.12 * bare;
    // A thin worn line all along the latch edge, seen from across the room.
    float worn = exp(-latch / (0.0034 + px)) * saturate(0.30 + 0.7 * height + 0.45 * low) * (0.35 + 0.9 * edge.Rough(float2(p.z * 11.0, 8.5), seed + 16u));
    color = lerp(color, under * 0.9, 0.80 * saturate(worn));
    color = lerp(color, color * 0.55 + under * 0.20, 0.6 * (1.0 - plane) * step(0.9, p.x));

    if (!steel)
    {
        // The bead round the glass: polish and dust never leave its corner, and water from the rag stood on the lower one.
        float2 q = abs(p.xz - float2(0.400, 1.524)) - float2(0.146, 0.400);
        float out_ = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
        float dirt = exp(-abs(out_) / (0.0024 + 0.6 * px)) * (0.35 + 0.8 * edge.Rough(p.xz * 26.0, seed + 17u));
        color *= 1.0 - 0.60 * saturate(dirt) * saturate(0.0045 / px + 0.35);
        float ledge = step(out_, 0.0) * (1.0 - smoothstep(1.128, 1.150, p.z)) * smoothstep(0.35, 0.65, edge.Rough(float2(p.x * 24.0, 3.5), seed + 18u));
        color = lerp(color, color * 1.45 + under * 0.05, 0.55 * ledge);
        smoothness -= 0.15 * ledge;
    }
}
)FRDOOR");

    inline constexpr TCHAR ShaderFrame[] = TEXT(R"FRDOOR(
else
{
    // The frame: two legs and a head that meet in a mitre.
    float leg = max(0.002 - p.x, p.x - 0.998), head = p.z - 2.098;
    const bool above = head > max(leg, 0.0), latchLeg = p.x > 0.5;
    uint piece = seed + (above ? 331u : latchLeg ? 662u : 0u);
    float away = above ? head : leg, run = above ? across_ : p.z;     // 0 at the opening, 0.062 at the wall
    color *= 0.92 + 0.16 * edge.Knot(int2(piece, 5), 9u);
    const bool casing = abs(p.y) > 0.0792;
    if (casing && leg > 0.0 && head > 0.0)
    {
        // It has opened a little, at the inner or at the outer end.
        float open = edge.Knot(int2(door + (latchLeg ? 11u : 0u), 7), 3u), along = saturate(max(leg, head) / 0.062);
        float width = (steel ? 0.0004 : 0.0006) + (steel ? 0.0004 : 0.0016) * saturate(open > 0.5 ? (open - 0.5) * 2.0 * along : (0.5 - open) * 2.0 * (1.0 - along));
        float across = abs(leg - head) * 0.7071, gap = edge.Hair(across, width, px);
        color *= (1.0 - 0.86 * gap) * (1.0 - 0.22 * exp(-across / 0.0035));
        cavity *= 1.0 - 0.6 * gap;
    }
    float low = above ? 0.0 : 1.0 - smoothstep(0.08, 0.55, p.z), height = above ? 0.0 : smoothstep(0.75, 0.95, p.z) * (1.0 - smoothstep(1.22, 1.50, p.z));
    float hand = height * (window ? 0.45 : latchLeg ? 1.0 : 0.35) * (0.35 + 0.9 * edge.Rough(float2(run * 8.0, away * 40.0), piece + 1u));
    color *= lerp(float3(1.0, 1.0, 1.0), grease, 0.62 * saturate(hand));
    smoothness += 0.07 * saturate(hand);
    if (window && p.z < 0.452)
    {
        // The sill: what was put down on it left rings, elbows rubbed its nose pale, and dust lies along the glass.
        float top = smoothstep(0.80, 0.97, FaceNormal.z), nose = smoothstep(0.100, 0.117, abs(p.y));
        float rubbed = nose * smoothstep(0.34, 0.62, edge.Rough(float2(across_ * 6.0, 3.5), seed + 31u));
        color = lerp(color, under * (0.78 + 0.3 * edge.Soft(float2(across_ * 90.0, p.y * 400.0), seed + 32u)), 0.62 * rubbed);
        smoothness -= 0.10 * rubbed;
        float2 spot = float2(across_ - 0.9 * (edge.Knot(int2(seed, 33), 5u) - 0.5), p.y - (p.y < 0.0 ? -0.062 : 0.062));
        float ring = exp(-pow(abs(length(spot) - 0.036) / 0.0028, 2.0)) * (0.35 + 0.9 * edge.Rough(spot * 60.0, seed + 34u)) * (edge.Knot(int2(seed, 35), 6u) < 0.6 ? 1.0 : 0.0);
        color *= 1.0 - 0.42 * ring * top;
        float dust = top * (1.0 - smoothstep(0.024, 0.075, abs(p.y))) * (0.45 + 0.75 * edge.Rough(float2(across_ * 9.0, p.y * 30.0), seed + 36u));
        color = lerp(color, float3(0.17, 0.155, 0.125), 0.42 * saturate(dust));
        smoothness -= 0.16 * saturate(dust);
    }
    else if (casing)
    {
        float inner = steel ? abs(away - 0.0008) : abs(away - 0.0062), outer = steel ? abs(away - 0.0500) : abs(away - 0.0530);
        float use = saturate(0.12 + 0.95 * low + 0.45 * hand);
        float knock = smoothstep(0.55, 0.80, edge.Soft(float2(run * 6.0, 2.5), piece + 2u));
        float gone = -1.0;
        [branch]
        if (min(inner, outer) < 0.02)
            gone = max(edge.Lost(float2(inner * 3.4, run * 1.6), use, knock * 0.9, 1.35, false, piece + 3u),
                edge.Lost(float2(outer * 4.2, run * 1.6), 0.8 * use, knock * 0.6, 1.2, false, piece + 4u));
        float bare = smoothstep(0.0, 0.03 + px * 14.0, gone), rim = bare * (1.0 - bare) * 4.0;
        color = lerp(color, under * (0.72 + 0.50 * edge.Soft(float2(away * 700.0, run * 190.0), piece + 5u)), 0.86 * bare);
        if (steel) color = lerp(color, float3(0.20, 0.195, 0.19), 0.8 * smoothstep(0.10, 0.16, gone));
        color *= 1.0 - 0.35 * rim;
        smoothness -= 0.12 * bare;
        float worn = exp(-inner / (0.0030 + px)) * saturate(0.20 + 0.85 * low + 0.5 * hand) * (0.3 + 0.9 * edge.Rough(float2(run * 11.0, 8.5), piece + 6u));
        color = lerp(color, under * 0.85, 0.70 * saturate(worn));
        // Shoes, mops and the vacuum at the foot.
        float rubber = smoothstep(0.70, 0.80, edge.Soft(float2(away * 30.0, p.z * 120.0), piece + 7u)) * smoothstep(0.45, 0.62, edge.Soft(float2(away * 12.0, p.z * 14.0), piece + 8u))
            * (1.0 - smoothstep(0.10, 0.30, p.z));
        color = lerp(color, color * 0.25 + 0.004, 0.70 * rubber * (above ? 0.0 : 1.0));
        float mop = above ? 0.0 : 1.0 - smoothstep(0.010, 0.075, p.z + 0.03 * (edge.Soft(float2(away * 40.0, 1.5), piece + 9u) - 0.5));
        color *= 1.0 - 0.38 * mop;
        smoothness -= 0.10 * mop;
        if (!steel)
        {
            // Nails set and filled with putty that never quite matched.
            float nail = run / 0.41 + edge.Knot(int2(piece, 12), 4u), from = (frac(nail) - 0.5) * 0.41;
            float dotty = max(1.0 - smoothstep(0.0013, 0.0013 + px, length(float2(from, away - 0.0140))), 1.0 - smoothstep(0.0013, 0.0013 + px, length(float2(from + 0.012, away - 0.0455))));
            color = lerp(color, edge.Knot(int2((int)floor(nail), piece), 8u) < 0.5 ? color * 0.35 : color * 0.6 + under * 0.32, 0.8 * dotty * saturate(0.0026 / px));
        }
        // Against the wall the paper or the paint stops in a line of shadow and old dust.
        float wall = (1.0 - smoothstep(0.0800, 0.0840, abs(p.y))) * smoothstep(steel ? 0.044 : 0.054, steel ? 0.050 : 0.061, away);
        color *= 1.0 - 0.62 * wall;
        cavity *= 1.0 - 0.4 * wall;
    }
}
UseSmoothness = saturate(smoothness);
UseCavity = cavity;
return max(color, 0.0);
)FRDOOR");

    inline FString Code() { return FString(Shader) + ShaderLeaf + ShaderFrame; }

    /** The veneer of every leaf was cut from another place of the log. The sheet of grain is a quarter wider and a third taller than a leaf. */
    inline constexpr TCHAR Grain[] = TEXT(R"FRDOOR(
if (abs(DoorUse) > 1e-5) metres += float2(0.24, 0.62) * frac(abs(DoorUse) * float2(37.0, 101.0));
)FRDOOR");
}
