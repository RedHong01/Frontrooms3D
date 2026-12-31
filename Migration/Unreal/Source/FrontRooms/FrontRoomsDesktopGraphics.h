#pragma once

#include "CoreMinimal.h"

class SWidget;
class UGameUserSettings;

namespace FrontRoomsDesktopGraphics
{
    struct FFrameRate
    {
        double Measured;
        int32 Target;
    };

    FFrameRate ReadFrameRate();
#if PLATFORM_WINDOWS
    enum class ERenderDetail : uint8 { Upscaling, AntiAliasing, AmbientOcclusion, Shadows, Bloom };
    bool CanAdjust(ERenderDetail Detail);
    int32 ReadDetail(ERenderDetail Detail);
    void WriteDetail(UGameUserSettings& Settings, ERenderDetail Detail, int32 Value);
    void ResetDetails(UGameUserSettings& Settings, int32 Preset);
#endif
    void ApplySavedSettings();
#if PLATFORM_WINDOWS
    bool CanAdjustSceneHdr();
    bool IsSceneHdrEnabled();
    void SetSceneHdrEnabled(bool bEnabled);
#endif
#if PLATFORM_WINDOWS && WITH_EDITOR
    void BeginSceneHDRPIE(bool bSimulating);
    void EndSceneHDRPIE(bool bSimulating);
#endif
    void SampleFrameTiming();
#if PLATFORM_WINDOWS && WITH_DEV_AUTOMATION_TESTS
    /** The size a level fits its render scale to, whatever the window has. Without a value, the window's own again. */
    void SetWindowForTest(TOptional<FIntPoint> Size);
#endif
    void AppendDesktopRows(UGameUserSettings& Settings, TArray<TSharedRef<SWidget>>& Rows);
}
