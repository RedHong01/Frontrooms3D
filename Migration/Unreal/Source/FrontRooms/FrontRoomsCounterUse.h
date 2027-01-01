#pragma once

#include "CoreMinimal.h"

/**
 * Things after thirty years that had no picture at all and looked like painted boxes: the grey laminate of the station's counter, the
 * steel plate along its foot, and the plastic of the janitor's cart and bucket. Nothing has to be set on a part. Each takes its own
 * marks from where it stands. All follow FrontRoomsWallEdgeShader::Noise and Place.
 */
namespace FrontRoomsCounterUse
{
    inline constexpr const TCHAR* Laminate = TEXT("Prop_LaminateGrey");
    /** Behind the name of a steel: that steel on a plate at the foot of a thing. */
    inline constexpr const TCHAR* PlateSuffix = TEXT("_Kick");

    enum class EFinish : uint8 { None, Laminate, Plate, Plastic };

    inline EFinish FinishOf(const FString& Surface)
    {
        if (Surface == Laminate) return EFinish::Laminate;
        if (Surface.EndsWith(PlateSuffix)) return EFinish::Plate;
        return Surface == TEXT("RunB_CartPlastic") || Surface == TEXT("RunB_BucketYellow") ? EFinish::Plastic : EFinish::None;
    }

    /** Where a point lies on its part: metres along the face and up, a number of the part's own, and the size of a pixel there. */
    inline constexpr TCHAR Place[] = TEXT(R"FRCOUNTER(
FREdge edge;
const float3 P = LocalCm * 0.01, N = LocalNormal;
const int3 stands = (int3)floor(LWCToFloat(Where) * 0.1);
const uint seed = edge.Scramble((uint)stands.x * 73856093u ^ (uint)stands.y * 19349663u) & 0xffffu;
float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.2));
px = max(px, 1e-5);
UseSmoothness = Smoothness;
const float3 n = abs(N);
const float along = n.x > n.y ? P.y : P.x, height = P.z;
const float2 at = float2(along, height);
)FRCOUNTER");

    inline constexpr TCHAR LaminateShader[] = TEXT(R"FRCOUNTER(
// Two boards of one length were never cut from one sheet. The long piece has its gap at 15 cm.
const float lot = edge.Knot(int2(seed, along > 0.15 ? 3 : 4), 5u), warm = edge.Knot(int2(seed, along > 0.15 ? 5 : 6), 6u);
float3 color = Color * (0.90 + 0.20 * lot) * float3(1.0 + 0.05 * (warm - 0.5), 1.0, 1.0 - 0.10 * (warm - 0.5));
// It has a suede face, but one that shines a little against the light.
float smoothness = Smoothness + 0.13;
if (n.z > 0.7) return color;

// The printed sheet: a fine fleck under the melamine.
float fleck = saturate(0.0011 / px);
color *= 1.0 + fleck * 0.10 * (edge.Soft(at * 620.0, seed + 1u) + edge.Soft(at * 1430.0, seed + 2u) - 1.0);
// Thirty years of a damp cloth in half circles, and what it never took off.
float wipe = edge.Rough(float2(along * 1.7 + 0.35 * sin(height * 5.0 + 6.28 * edge.Knot(int2(seed, 9), 6u)), height * 7.5), seed + 3u);
smoothness += 0.20 * (wipe - 0.5);
color *= 1.0 - 0.07 * smoothstep(0.50, 0.75, wipe);
// Coats, bags and knees under the oak.
float lean = smoothstep(0.72, 0.96, height) * (0.35 + 0.9 * edge.Rough(at * float2(3.1, 6.0), seed + 4u));
color *= lerp(float3(1.0, 1.0, 1.0), float3(0.78, 0.73, 0.64), 0.55 * saturate(lean));
smoothness += 0.07 * saturate(lean);
// Shoes above the plate, most of them where one stands to sign.
float top = 0.37 + 0.12 * (edge.Soft(float2(along * 3.0, 1.5), seed + 5u) - 0.5);
float low = 1.0 - smoothstep(top - 0.13, top + 0.05, height);
float haze = low * smoothstep(0.30, 0.70, edge.Rough(at * float2(6.5, 15.0), seed + 6u));
color = lerp(color, color * 0.70, 0.55 * haze);
smoothness -= 0.15 * haze;
float swipe = height + 0.05 * sin(along * 8.0 + 6.28 * edge.Knot(int2(seed, 13), 7u));
float rubber = smoothstep(0.76, 0.88, edge.Soft(float2(along * 8.0, swipe * 240.0), seed + 7u)) * smoothstep(0.50, 0.68, edge.Soft(at * float2(7.0, 12.0), seed + 8u)) * low;
color = lerp(color, color * 0.30, 0.58 * rubber * saturate(0.004 / px + 0.25));
// One long scratch or two from a trolley.
float line_ = height - (0.46 + 0.20 * edge.Knot(int2(seed, 17), 8u)) - 0.010 * along - 0.004 * edge.Soft(float2(along * 7.0, 2.5), seed + 9u);
float scratch = edge.Hair(abs(line_), 0.0011, px) * smoothstep(0.45, 0.62, edge.Soft(float2(along * 2.4, 6.5), seed + 10u));
color = lerp(color, float3(0.62, 0.60, 0.55), 0.55 * scratch);
UseSmoothness = saturate(smoothness);
return max(color, 0.0);
)FRCOUNTER");

    inline constexpr TCHAR PlateShader[] = TEXT(R"FRCOUNTER(
// Shoes have polished it. The grain of the sheet runs along the plate.
float3 color = Color * float3(0.95, 0.98, 1.02);
float grain = edge.Soft(float2(along * 9.0, height * 2600.0), seed + 1u), band = edge.Soft(float2(along * 1.3, height * 190.0), seed + 2u);
float fine = saturate(0.0006 / px);
color *= 1.0 + 0.14 * fine * (grain - 0.5) + 0.08 * (band - 0.5);
float smoothness = 0.80 + 0.06 * (band - 0.5);
float dull = smoothstep(0.42, 0.78, edge.Rough(at * float2(4.0, 14.0), seed + 3u));
color *= 1.0 - 0.14 * dull;
smoothness -= 0.13 * dull;
float swipe = height + 0.03 * sin(along * 9.0 + 6.28 * edge.Knot(int2(seed, 13), 7u));
float rubber = smoothstep(0.76, 0.88, edge.Soft(float2(along * 9.0, swipe * 270.0), seed + 4u)) * smoothstep(0.50, 0.68, edge.Soft(at * float2(6.0, 12.0), seed + 5u)) * saturate(0.004 / px + 0.25);
color = lerp(color, color * 0.38, 0.55 * rubber);
smoothness -= 0.22 * rubber;
// What the mop leaves along the lower edge.
float mop = 1.0 - smoothstep(0.004, 0.030 + 0.016 * edge.Soft(float2(along * 7.0, 3.5), seed + 6u), height - 0.106);
color = lerp(color, float3(0.22, 0.20, 0.16), 0.38 * mop);
smoothness -= 0.25 * mop;
UseSmoothness = saturate(smoothness);
return max(color, 0.0);
)FRCOUNTER");

    inline constexpr TCHAR PlasticShader[] = TEXT(R"FRCOUNTER(
// Moulded plastic that is pushed about and hosed down: a cart and the bucket on it.
const float2 face = n.z > 0.7 ? P.xy : float2(along, height);
float3 color = Color * (0.92 + 0.16 * edge.Knot(int2(seed, 3), 5u));
float smoothness = Smoothness;
// The cleaners have bleached it in clouds.
float cloud = edge.Rough(face * 2.6 + height, seed + 1u);
color *= 1.0 + 0.16 * (cloud - 0.5);
smoothness += 0.12 * (cloud - 0.5);
// Scratches, most of them level, some that came down.
float near = saturate(0.0035 / px);
float level_ = smoothstep(0.78, 0.89, edge.Soft(float2(face.x * 8.0, face.y * 270.0 + 11.0 * face.x), seed + 2u)) * smoothstep(0.50, 0.68, edge.Soft(face * float2(6.0, 12.0), seed + 3u));
float fall = smoothstep(0.80, 0.90, edge.Soft(float2(face.x * 240.0 - 30.0 * face.y, face.y * 10.0), seed + 4u)) * smoothstep(0.54, 0.70, edge.Soft(face * float2(11.0, 6.0), seed + 5u));
color = lerp(color, color * 1.30 + 0.015, 0.45 * near * level_);
// Water runs and long scratches belong to the bucket. On the sign that hangs above it they would look like the grain of wood.
const float above = smoothstep(0.50, 0.56, height);
color *= 1.0 - 0.40 * near * fall * (1.0 - 0.85 * above);
// Black rubber where the deck meets door frames, and dirt that splashed up and never came off the lower parts.
float deck = smoothstep(0.125, 0.140, height) * (1.0 - smoothstep(0.186, 0.200, height)) * (1.0 - smoothstep(0.6, 0.8, n.z));
float rub = smoothstep(0.66, 0.84, edge.Soft(float2(face.x * 5.0, height * 160.0), seed + 6u)) * smoothstep(0.42, 0.62, edge.Soft(float2(face.x * 7.0, 3.5), seed + 7u)) * deck;
color = lerp(color, color * 0.22, 0.65 * rub);
float splash = (1.0 - smoothstep(0.20, 0.40, height)) * smoothstep(0.36, 0.76, edge.Rough(face * float2(13.0, 17.0), seed + 8u));
// Grey water ran down in threads.
float thread = smoothstep(0.66, 0.90, edge.Soft(float2(face.x * 62.0 + 1.5 * edge.Soft(face * 21.0, seed + 9u), height * 2.2), seed + 10u)) * smoothstep(0.40, 0.70, edge.Soft(float2(face.x * 9.0, height * 5.0), seed + 11u)) * step(n.z, 0.7) * (1.0 - above);
float dirt = saturate(0.75 * splash + 0.50 * thread);
color = lerp(color, float3(0.085, 0.074, 0.058), 0.50 * dirt);
smoothness -= 0.16 * dirt;
UseSmoothness = saturate(smoothness);
return max(color, 0.0);
)FRCOUNTER");

    inline FString Code(EFinish Finish)
    {
        return FString(Place) + (Finish == EFinish::Plate ? PlateShader : Finish == EFinish::Plastic ? PlasticShader : LaminateShader);
    }
}
