#pragma once

#include "CoreMinimal.h"

/** The one conversion from the Unity source's light intensities to Unreal's photometric units. */
namespace FrontRoomsPhotometry
{
    /**
     * Candela per unit of Unity light intensity.
     *
     * URP shades albedo * intensity / d^2 and Unreal albedo / pi * candela / d^2, so the ratio is pi times the exposure
     * difference between the two tone curves. SP3's receivers measured 0.95 pi against the original frames.
     *
     * It holds only under the source's fixed exposure. Authored emission, haze and ambient fill are Unity scene values,
     * so a light on any other scale is wrong against every one of them, whatever auto exposure does to the picture.
     */
    inline constexpr float CandelaPerUnityIntensity = 2.984f;

    /** Steradians over which Unreal spreads a spotlight's lumens. */
    inline float SpotSolidAngle(float OuterHalfAngleDegrees)
    {
        return 2.f * UE_PI * (1.f - FMath::Cos(FMath::DegreesToRadians(OuterHalfAngleDegrees)));
    }

    /** Lumens that give a spotlight the on-axis candela of a Unity light. */
    inline float SpotLumens(float UnityIntensity, float OuterHalfAngleDegrees)
    {
        return UnityIntensity * CandelaPerUnityIntensity * SpotSolidAngle(OuterHalfAngleDegrees);
    }

    /** Lumens that give a rect light the on-axis candela of a Unity light. The engine emits twice what it is given. */
    inline constexpr float RectLumens(float UnityIntensity)
    {
        return UnityIntensity * CandelaPerUnityIntensity * UE_HALF_PI;
    }

    /** Lumens that give a point light the candela of a Unity light. */
    inline constexpr float PointLumens(float UnityIntensity)
    {
        return UnityIntensity * CandelaPerUnityIntensity * 4.f * UE_PI;
    }
}
