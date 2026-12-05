#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsDoorDamage
{
    inline const FName StageParameter(TEXT("FrontRoomsDamageStage"));

#if WITH_EDITOR
    inline constexpr TCHAR Coordinates[] = TEXT(R"FRDAMAGECOORD(
// ForceFrontXAxis mapped Unity +Z/+X/+Y to UE +X/+Y/+Z.
float2 uv = (LocalCm.xz * 0.01 - DamageRect.xy) * DamageRect.zw;
Inside = abs(normalize(LocalDirection).y) > 0.85 && all(uv > 0.0) && all(uv < 1.0) ? 1.0 : 0.0;
return float2((uv.x + (LocalDirection.y > 0.0 ? 0.0 : 1.0)) * 0.5, 1.0 - uv.y);
)FRDAMAGECOORD");

    inline constexpr TCHAR Response[] = TEXT(R"FRDAMAGESHADE(
struct FOnsetEdge
{
    float Hash(float2 p)
    {
        p = frac(p * float2(0.1031, 0.1030));
        p += dot(p, p.yx + 33.33);
        return frac((p.x + p.y) * p.x);
    }

    float Noise(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1.0, 0.0)), f.x),
            lerp(Hash(i + float2(0.0, 1.0)), Hash(i + 1.0), f.x), f.y);
    }
};
DamageSmoothness = SourceSmoothness;
DamageCavity = SourceCavity;
DamageNormal = SourceNormalWS;
if (Inside < 0.5 || Onset.r <= 0.002 || Stage <= 0.0)
    return SourceColor;

FOnsetEdge edge;
float noise = edge.Noise(LocalCm.xz * 9.0);
float onset = saturate((Stage - Onset.r) * 12.0 + 1.0 + (noise - 0.5) * 0.6);
float fiber = Onset.b * onset;
float3 color = lerp(SourceColor, SourceColor * 1.28 + 0.025, fiber);
color = lerp(color, FinesColor, Onset.a * onset * 0.55);
DamageSmoothness *= 1.0 - 0.6 * fiber;
DamageCavity *= 1.0 - 0.5 * saturate((0.5 - Onset.g) * 2.0) * onset;
if (onset > 0.0)
{
    float3 slope = normalize(DamageWorldU) * Relief.x + normalize(DamageWorldV) * Relief.y * NormalGreenSign;
    DamageNormal = normalize(SourceNormalWS + slope * (onset * saturate(Stage * 1.34)));
}
return color;
)FRDAMAGESHADE");
#endif
}
