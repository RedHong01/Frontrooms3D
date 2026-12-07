#pragma once

#include "CoreMinimal.h"
#include "Containers/Array.h"
#include "Layout/Margin.h"
#include "../../../UnrealCore/FrontRoomsPhoneTouch.hpp"

namespace frontrooms::migration::touchGameplay { enum class GyroMode; }
namespace frontrooms::migration::phoneMotion { struct GlassViewport; }

namespace FrontRoomsTouchDisplay
{
    // Bounds are left, bottom, right, top in view points. Radii are BL, BR, TL, TR.
    inline constexpr int32 MaxRegions = 8;
    using FNativeRegions = TArray<FVector4f, TInlineAllocator<MaxRegions>>;
    using FCutouts = TArray<FVector4f, TInlineAllocator<MaxRegions + 1>>;

    struct FViewport
    {
        FVector2D Points = FVector2D::ZeroVector;
        FMargin Insets;
        FMargin BleedInsets;
        FVector4f CornerPoints{0, 0, 0, 0};
        FCutouts Cutouts;
        FNativeRegions Divisions;
        float PixelsPerPoint = 1.f;
        float NativeDisplayScale = 0.f;
        bool bHandheld = false;
        bool bTabletHardware = false;

        bool operator==(const FViewport&) const = default;

        bool IsLarge() const { return bHandheld && Points.GetMin() >= 600.; }
        FVector2D ToPixels(FVector2D BottomLeft) const
        {
            return FVector2D(BottomLeft.X, Points.Y - BottomLeft.Y) * PixelsPerPoint;
        }
    };

#if PLATFORM_IOS
    namespace IOS
    {
        struct FMetrics
        {
            FVector2D Points = FVector2D::ZeroVector;
            FMargin Insets;
            FVector4f Corners{0, 0, 0, 0};
            FNativeRegions Occlusions;
            FNativeRegions Divisions;
            float DisplayScale = 0.f;
            float PreferredBodyPointSize = 17.f;
            int32 Orientation = 0;
            bool bReduceMotion = false;
            bool bInsetsValid = false;
            bool bTablet = false;
        };

        FMetrics ReadMetrics();
        bool HasGyroscope();
        TOptional<FVector2D> ReadGyroscope(bool bTracking);
    }
#endif

    enum class EControlPreference : uint8 { FloatingStick, RunWithStick, Scale, Opacity, LookSpeed };
    using EGyroLookMode = frontrooms::migration::touchGameplay::GyroMode;
    inline constexpr int32 LookSpeedStops[] = {60, 80, 100, 120, 150};
    inline constexpr int32 SizeStops[] = {80, 100, 120, 140};
    inline constexpr int32 OpacityStops[] = {20, 34, 50, 65};

    struct FControlPreferences
    {
        bool bFloatingStick, bRunWithStick;
        int32 ScalePercent, OpacityPercent;
    };

    void LoadControlPreferences();
    FControlPreferences ControlPreferences();
    int32 ControlPreference(EControlPreference Setting);
    void SaveControlPreference(EControlPreference Setting, int32 Value);

    TOptional<EGyroLookMode> GyroLookPreference();
    void SaveGyroLookPreference(EGyroLookMode Mode);
    TOptional<FVector2D> ReadGyroscope(bool bTracking);
#if WITH_DEV_AUTOMATION_TESTS
    void SetGyroscopeForTest(TOptional<FVector2D> ScreenRadiansPerSecond, EGyroLookMode Mode);
#endif

    bool WantsTouchControls();
    bool PrefersReducedMotion();
    float PreferredBodyPointSize();
    FViewport Query(FVector2D Pixels);
    frontrooms::migration::phoneMotion::GlassViewport PhoneViewport(FVector2D Pixels);
    void ClaimRightEdge(frontrooms::migration::phoneTouch::Rect Band, float FrameHeight, float UseRow);
    void ClearRightEdge();
}
