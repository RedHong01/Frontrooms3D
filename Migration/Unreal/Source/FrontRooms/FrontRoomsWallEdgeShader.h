#pragma once

#include "CoreMinimal.h"

/**
 * What the material of a wall adds where the wall turns an outside corner (FrontRoomsWallEdgeMesh). UV0 holds the metres from the
 * sharp edge, below 0 on one wall and above 0 on the other or on the wall's end, and the metres along it; UV1 holds how badly the
 * edge was knocked and how far, along the piece's own Y, it lies from the pivot (a whole metre more at an opening).
 */
namespace FrontRoomsWallEdgeShader
{
    /** 0 is a new building, 1 thirty years of use. */
    inline const FName WearParameter(TEXT("FrontRoomsEdgeWear"));
    /** The part's own number (custom primitive data) that holds it for walls with paint or with printed paper. An end may wear both. */
    constexpr int32 WearSlot(bool bPaper) { return bPaper ? 1 : 0; }

    /**
     * Printed paper goes round the edge in one piece: the sheet whose band of stripes lies on the edge runs on over the other wall to
     * the end of that band, where the other wall's own sheet begins with a band. The reveal of an opening, which lies anywhere on the
     * pattern, takes the sheets of both walls, and they meet in its middle. Goes in front of "float2 uv".
     */
    inline constexpr TCHAR PaperTurn[] = TEXT(R"FREDGE(
float3 hung = n;
float3 at = p;
float turnSeam = 1000.0;
float2 ownMetres = metres;
{
    float3 axisX = normalize(EdgeX.yzx), axisY = normalize(EdgeY.yzx);
    const bool opening = abs(EdgeAux.y) > 0.5;
    const float side = EdgeAux.y < 0.0 ? -1.0 : 1.0;
    float3 edge = LWCToFloat(EdgePivot).yzx * 0.01 + axisY * (EdgeAux.y - (opening ? side : 0.0));
    float3 beside = axisY * side;
    float3 other = abs(dot(n, axisX)) > 0.5 ? beside : axisX;
    float3 otherT = normalize(cross(float3(0, 1, 0), other));
    float away = max(dot(edge - p, other), 0.0);
    const float repeat = Tile.x * 0.5, bandFrom = -0.0073 * Tile.x, bandTo = 0.2119 * Tile.x;
    float there = dot(edge, otherT), here = dot(edge, t);
    float phaseThere = there - bandFrom - repeat * floor((there - bandFrom) / repeat) + bandFrom;
    float phaseHere = here - bandFrom - repeat * floor((here - bandFrom) / repeat) + bandFrom;
    float go = dot(n, otherT) > 0.0 ? 1.0 : -1.0;
    float reach = go > 0.0 ? bandTo - phaseThere : phaseThere - bandFrom;
    if (opening)
    {
        if (abs(dot(n, axisX)) > 0.5)
        {
            turnSeam = side * max(0.08 - away, 0.0);
            metres.x = there + go * away;
            hung = other;
            at = edge - n * 0.1;
        }
    }
    else if (phaseThere < bandTo && phaseHere >= bandTo)
    {
        turnSeam = away - reach;
        if (turnSeam < 0.0)
        {
            metres.x = there + go * away;
            hung = other;
            at = edge - n * 0.1;
        }
    }
}
)FREDGE");

    inline constexpr TCHAR Noise[] = TEXT(R"FREDGE(
struct FREdge
{
    uint Scramble(uint n)
    {
        n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
        return n;
    }
    float Knot(int2 at, uint seed)
    {
        return (Scramble((uint)at.x * 73856093u ^ (uint)at.y * 19349663u ^ seed * 83492791u) & 65535u) / 65535.0;
    }
    // Soft noise, 0 to 1 round 0.5.
    float Soft(float2 x, uint seed)
    {
        float2 cell = floor(x), f = x - cell;
        f = f * f * (3.0 - 2.0 * f);
        int2 k = (int2)cell;
        return lerp(lerp(Knot(k, seed), Knot(k + int2(1, 0), seed), f.x), lerp(Knot(k + int2(0, 1), seed), Knot(k + int2(1, 1), seed), f.x), f.y);
    }
    float Rough(float2 x, uint seed)
    {
        return Soft(x, seed) * 0.55 + Soft(x * 2.17 + 3.7, seed + 17u) * 0.29 + Soft(x * 4.6 + 1.3, seed + 31u) * 0.16;
    }
    // Above 0 where the coat is gone. At is metres from the edge and height.
    float Lost(float2 at, float use, float knocked, float amount, bool paper, uint seed)
    {
        float d = abs(at.x);
        if (paper)
            return Rough(at * float2(120.0, 24.0), seed + 3u) * 0.6 + Rough(at * float2(430.0, 260.0), seed + 5u) * 0.4
                + knocked * 0.20 + (use - 0.3) * 0.15 * amount - d * (24.0 - 6.0 * amount) - (0.652 - 0.04 * amount);
        return Rough(at * float2(62.0, 27.0), seed + 3u) * 0.68 + Rough(at * float2(250.0, 165.0), seed + 5u) * 0.32
            + knocked * 0.27 + (use - 0.3) * 0.14 * amount - d * (15.0 - 3.0 * amount) - (0.70 - 0.04 * amount);
    }
    float Hair(float distance, float width, float px)
    {
        return saturate((0.5 * (width + px) - abs(distance)) / px) * saturate(width / px);
    }
};
)FREDGE");

    /** Color, Smoothness, Bump (tangent space, the map's green), Cavity and where the point is. Follows Noise. */
    inline constexpr TCHAR Wear[] = TEXT(R"FREDGE(
FREdge edge;
const bool paper = Paper > 0.5;
float d = abs(EdgeUV.x), h = Height, amount = Wear;
float3 place = LWCToFloat(PivotCm) * 0.01;
uint seed = edge.Scramble((uint)(int)round(place.x * 8.0) * 73856093u ^ (uint)(int)round(place.y * 8.0) * 19349663u);
seed = (seed & 0xffffu) + (EdgeAux.y < 0.0 ? 977u : 0u);
float run = EdgeUV.y;       // along the edge, which lies level under a lintel
float2 at = float2(EdgeUV.x, run);

float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.2));
if (IsOrthoProjection(ResolvedView)) px = 0.02 / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-6) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0));
px = max(px, 1e-5);

float3 color = Color;
float smoothness = Smoothness, cavity = Cavity;
float3 n = Bump * float3(1.0, GreenSign, 1.0);
// Which way the metres from the edge run in the surface's own frame.
float along = (ddx(EdgeUV.x) * ddx(Metres.x) + ddy(EdgeUV.x) * ddy(Metres.x)) < 0.0 ? -1.0 : 1.0;

// Bumpers, shoes and the vacuum below; hands, handles and chair backs at the waist; little above the shoulder.
float cart = smoothstep(0.03, 0.12, h) * (1.0 - smoothstep(0.38, 0.72, h));
float hand = smoothstep(0.72, 0.95, h) * (1.0 - smoothstep(1.22, 1.5, h));
float use = saturate(0.28 + 0.8 * cart + 0.65 * hand) * (1.0 - 0.8 * smoothstep(1.55, 2.1, h));
float wander = edge.Rough(float2(run * 5.0, EdgeUV.x < 0.0 ? 0.5 : 7.5), seed + 1u) - 0.5;

if (!paper)
{
    // The bead was filled and sanded, so the sprayed coat lies thinner and flatter on it, up to a hand's breadth from the edge.
    float sanded = 1.0 - smoothstep(0.018, 0.125, d + wander * 0.07);
    n.xy *= lerp(1.0, 0.22, sanded);
    cavity = lerp(cavity, 1.0, 0.7 * sanded);
    smoothness += 0.035 * sanded;
    color *= 1.0 + 0.025 * sanded;
    // The bead's flange shows through as a hair crack here and there.
    float crack = edge.Hair(d - (0.027 + 0.005 * (edge.Soft(float2(run * 9.0, 2.5), seed + 7u) - 0.5)), 0.0005 + 0.0004 * hand, px)
        * smoothstep(0.60, 0.72, edge.Soft(float2(run * 2.1, EdgeUV.x < 0.0 ? 3.5 : 9.5), seed + 8u)) * saturate(amount);
    color *= 1.0 - 0.5 * crack;
}
else
{
    // The fold itself: the paper has a memory of the crease on both sides of the round.
    float fold = edge.Hair(d - (0.0065 + 0.004 * edge.Soft(float2(run * 7.0, 4.5), seed + 7u)), 0.0007, px) * edge.Soft(float2(run * 2.6, 6.5), seed + 8u);
    color *= 1.0 - 0.22 * fold * saturate(amount);
    // Sleeves and cloths thin the ink all along the edge long before the paper goes: a pale line that one sees from across a room.
    float pale = exp(-(d * d) / ((0.0085 + 0.0045 * amount) * (0.0085 + 0.0045 * amount))) * saturate(0.30 + 0.75 * use)
        * clamp(0.35 + 1.3 * edge.Rough(float2(run * 8.5, 3.5), seed + 13u), 0.0, 1.1);
    float light = dot(color, float3(0.3, 0.6, 0.1)) + 0.12;     // as light as the ground of the print here, whatever ink lay on it
    color = lerp(color, float3(1.22, 1.06, 0.62) * min(light, 0.50), saturate(0.72 * pale * (0.55 + 0.45 * amount)));
    smoothness -= 0.05 * pale;
}

// Skin, sleeves and trolleys: a warm grey film that is thickest on the edge.
float film = (paper ? exp(-d / 0.055) * (0.85 * hand + 0.5 * cart) : exp(-d / 0.045) * (0.75 * hand + 0.35 * cart))
    * smoothstep(paper ? 0.26 : 0.30, paper ? 0.66 : 0.72, edge.Rough(float2(run * 6.5, d * 24.0), seed + 9u));
color *= lerp(float3(1.0, 1.0, 1.0), paper ? float3(0.60, 0.53, 0.40) : float3(0.74, 0.70, 0.62), saturate(film * (paper ? 0.95 : 0.75) * amount));
smoothness += 0.07 * film * amount;

[branch]
if (d < 0.065)
{
    float e = max(0.0009, 0.6 * px);
    float knocked = EdgeAux.x;
    float gone = edge.Lost(at, use, knocked, amount, paper, seed);
    float2 rise = float2(edge.Lost(at + float2(e, 0.0), use, knocked, amount, paper, seed), edge.Lost(at + float2(0.0, e), use, knocked, amount, paper, seed)) - gone;
    float soft = (paper ? 0.05 : 0.022) + px * (paper ? 22.0 : 14.0);
    float bare = smoothstep(0.0, soft, gone);
    float deep = smoothstep(0.0, soft, gone - (paper ? 0.17 : 0.15));
    float rim = bare * (1.0 - bare) * 4.0;
    if (paper)
    {
        // First the ink goes and the fibres stand up, then the brown backing shows.
        color = lerp(color, max(color * 0.9, float3(0.70, 0.64, 0.47)) * (0.86 + 0.28 * edge.Soft(at * float2(900.0, 500.0), seed + 21u)), 0.85 * bare);
        color = lerp(color, float3(0.27, 0.215, 0.135), 0.8 * deep);
        smoothness -= 0.12 * bare;
    }
    else
    {
        // The compound under the paint is white and dusty; on the nose the bead's zinc shows.
        color = lerp(color, float3(0.60, 0.575, 0.51) * (0.84 + 0.2 * edge.Soft(at * float2(300.0, 260.0), seed + 21u)), 0.9 * bare);
        float zinc = deep * (1.0 - smoothstep(0.004, 0.010, d));
        color = lerp(color, float3(0.17, 0.175, 0.18), 0.85 * zinc);
        smoothness = lerp(smoothness - 0.10 * bare, 0.52, zinc);
    }
    color *= 1.0 - 0.30 * rim;
    cavity *= 1.0 - 0.35 * rim;
    // The coat's own thickness: a step down into the bare place.
    float depth = paper ? 0.00025 : 0.0007;
    float2 fall = rise / e / soft * saturate(rim * 1.3) * depth * saturate(0.004 / px);
    n.xy += clamp(float2(fall.x * along, fall.y), -0.7, 0.7);

    // Rubber and shoe marks lie across the edge.
    float mark = smoothstep(0.80, 0.90, edge.Soft(float2(EdgeUV.x * 16.0, h * 230.0), seed + 11u))
        * smoothstep(0.55, 0.72, edge.Soft(float2(3.5, h * 11.0), seed + 12u)) * cart * (1.0 - smoothstep(0.012, 0.05, d));
    color = lerp(color, color * 0.32 + 0.004, 0.65 * mark * saturate(amount) * (1.0 - 0.7 * bare));
}
EdgeSmoothness = smoothness;
EdgeCavity = cavity;
EdgeNormal = normalize(n) * float3(1.0, GreenSign, 1.0);
return max(color, 0.0);
)FREDGE");

    /** The vinyl rail along the walls of the station: lengths of 2.4 m that were cut at the joints, rubbed by chairs. Follows Noise. */
    inline constexpr TCHAR Rail[] = TEXT(R"FREDGE(
FREdge edge;
float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.2));
px = max(px, 1e-5);
float piece = floor(Metres.x / 2.44 + 0.31), from = (frac(Metres.x / 2.44 + 0.31) - 0.5) * 2.44, joint = 1.22 - abs(from);
uint wall = (uint)(int)round(dot(LWCToFloat(PointCm) * 0.01, FaceNormal) * 2.0 + 512.0), lot = edge.Scramble((uint)(int)(piece + 4096.0) * 73856093u ^ wall * 19349663u) & 0xffffu;
float3 color = Color * (0.90 + 0.22 * edge.Knot(int2(lot, 3), 5u));
float smoothness = Smoothness + 0.08 * (edge.Knot(int2(lot, 9), 6u) - 0.5);
// Chair backs and trolleys leave long pale rubs and a few black ones.
float2 at = float2(Metres.x, Height);
float busy = smoothstep(0.42, 0.70, edge.Rough(float2(at.x * 1.6, 2.5), lot + 1u));
float pale = smoothstep(0.70, 0.86, edge.Soft(at * float2(5.0, 330.0), lot + 2u)) * smoothstep(0.40, 0.62, edge.Soft(at * float2(3.2, 40.0), lot + 3u)) * busy;
float dark = smoothstep(0.80, 0.90, edge.Soft(at * float2(7.0, 210.0), lot + 4u)) * smoothstep(0.52, 0.70, edge.Soft(at * float2(2.4, 26.0), lot + 5u));
color = lerp(color, color * 1.9 + 0.020, 0.60 * pale * saturate(0.006 / px));
color *= 1.0 - 0.55 * dark * saturate(0.008 / px);
smoothness -= 0.14 * pale;
// Dust on the top, hands below it.
color = lerp(color, float3(0.155, 0.148, 0.130), 0.42 * saturate(FaceNormal.z) * (0.5 + 0.7 * edge.Rough(at * float2(9.0, 3.0), lot + 6u)));
smoothness -= 0.20 * saturate(FaceNormal.z);
// The joint: a cut that has opened a little, dirty on both sides.
float gap = edge.Hair(joint, 0.0010 + 0.0016 * edge.Knot(int2(lot, 21), 7u), px);
color *= (1.0 - 0.80 * gap) * (1.0 - 0.20 * exp(-joint / 0.006));
RailSmoothness = saturate(smoothness);
return max(color, 0.0);
)FREDGE");

    /** The pieces of FrontRoomsWallBasePieces: UV0 is metres along the piece and up, UV1.x how far it is bent round a corner. Follows Noise. */
    inline constexpr TCHAR Strip[] = TEXT(R"FREDGE(
FREdge edge;
float3 place = LWCToFloat(PivotCm) * 0.01;
uint seed = edge.Scramble((uint)(int)round(place.x * 50.0) * 73856093u ^ (uint)(int)round(place.y * 50.0) * 19349663u) & 0xffffu;
float along = StripUV.x, up = StripUV.y, bent = StripAux.x;
float lot = edge.Knot(int2(seed, 3), 5u), other = edge.Knot(int2(seed, 9), 6u);
// One length in eight was replaced and is newer: darker, glossier, clean.
float fresh = other < 0.12 ? 1.0 : 0.0, use = Wear * (1.0 - 0.7 * fresh);
float3 color = Color * (1.35 + 0.75 * (lot - 0.5)) * (1.0 - 0.25 * fresh);
float smoothness = Smoothness + 0.10 * (edge.Knot(int2(seed, 21), 7u) - 0.5) + 0.10 * fresh;
// The satin wanders with the glue under it.
smoothness += 0.09 * (edge.Soft(float2(along * 5.0, up * 22.0), seed + 1u) - 0.5);
// Dust lies on the lip and in the toe.
float lip = smoothstep(0.0962, 0.0996, up);
float toe = 1.0 - smoothstep(0.001, 0.015, up);
float dust = saturate(lip * 0.85 + toe * (0.25 + 0.9 * edge.Rough(float2(along * 21.0, 1.5), seed + 2u))) * use;
color = lerp(color, float3(0.150, 0.140, 0.120), 0.52 * dust);
smoothness -= 0.16 * dust;
// Shoes and the vacuum leave pale dull streaks that run along the strip.
float streak = smoothstep(0.66, 0.84, edge.Soft(float2(along * 19.0, up * 520.0), seed + 3u)) * smoothstep(0.46, 0.70, edge.Soft(float2(along * 5.0, up * 24.0), seed + 4u))
    * smoothstep(0.004, 0.02, up) * (1.0 - smoothstep(0.055, 0.085, up));
color = lerp(color, color * 2.3 + 0.022, 0.62 * streak * use);
smoothness -= 0.14 * streak * use;
// The last painter was not careful with the lip.
float paint = smoothstep(0.68, 0.76, edge.Soft(float2(along * 21.0, 2.5), seed + 6u)) * smoothstep(0.0978 + 0.0014 * edge.Soft(float2(along * 160.0, 7.5), seed + 7u), 0.0996, up)
    * (edge.Knot(int2(seed, 33), 8u) < 0.35 ? 1.0 : 0.0);
color = lerp(color, float3(0.40, 0.37, 0.29), 0.75 * paint * Wear);
// Stretched round a corner the vinyl turns pale.
float pale = bent * smoothstep(0.01, 0.03, up) * (0.45 + 0.8 * edge.Rough(float2(along * 90.0, up * 34.0), seed + 11u));
color = lerp(color, color * 1.7 + 0.014, 0.5 * pale * use);
StripSmoothness = smoothness;
StripCavity = lerp(0.55, 1.0, smoothstep(0.0, 0.005, up));
return max(color, 0.0);
)FREDGE");
}
