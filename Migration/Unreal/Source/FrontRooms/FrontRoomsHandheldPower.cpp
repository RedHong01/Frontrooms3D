#include "FrontRoomsHandheldPower.h"

#include "GameFramework/GameUserSettings.h"
#include "Math/UnrealMathUtility.h"

#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "UnrealClient.h"

namespace FrontRoomsHandheldPower::IOS
{
    bool CanPaceProMotion();
    int32 SetFramePace(int32 Requested);
}
#endif

namespace FrontRoomsHandheldPower
{
    namespace
    {
        constexpr int32 DefaultRate = 60;
        constexpr int32 BatteryRate = 30;

        int32 ClosestRate(int32 Requested, bool bFastDisplay)
        {
            constexpr int32 Standard[] = {30, 60};
            constexpr int32 ProMotion[] = {30, 40, 60, 120};
            const TConstArrayView<int32> Options = bFastDisplay ? MakeArrayView(ProMotion) : MakeArrayView(Standard);
            int32 Rate = Options[0];
            for (const int32 Choice : Options)
                if (FMath::Abs(Choice - Requested) < FMath::Abs(Rate - Requested)) Rate = Choice;
            return Rate;
        }

#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        constexpr TCHAR Section[] = TEXT("FrontRooms.HandheldGraphics");
        constexpr TCHAR PolicyKey[] = TEXT("LowPower");
        constexpr int32 Follow = 0, Ignore = 1;
        constexpr float LowPixelBudget = 2000000.f;
        const FName RenderTag(TEXT("FrontRoomsHandheldLowPower"));
        const FName PacingTag(TEXT("FrontRoomsHandheldPacing"));

        struct FRuntimePower
        {
            bool bSystemLow = false;
            bool bLowRenderActive = false;
            double NextPowerPoll = 0.;
            int32 AppliedPace = 0;
            int32 AppliedScale = 0;
        };

        FRuntimePower State;

        void SetTemporary(const TCHAR* Name, float Value, FName Tag)
        {
            if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
                Variable->Set(Value, ECVF_SetByTemp, Tag);
        }

        void ApplyRenderOverride(bool bUseLow, const FViewport* Viewport)
        {
            if (bUseLow != State.bLowRenderActive)
            {
                State.bLowRenderActive = bUseLow;
                State.AppliedScale = 0;
                if (bUseLow)
                {
                    // Keep the saved scalability groups intact and reduce only the corresponding rendering passes.
                    SetTemporary(TEXT("r.DynamicRes.OperationMode"), 0, RenderTag);
                    SetTemporary(TEXT("r.Mobile.AntiAliasing"), 0, RenderTag);
                    SetTemporary(TEXT("r.AntiAliasingMethod"), 0, RenderTag);
                    SetTemporary(TEXT("r.Mobile.SSAOHalfResolution"), 1, RenderTag);
                    SetTemporary(TEXT("r.AmbientOcclusionMaxQuality"), 50, RenderTag);
                    SetTemporary(TEXT("r.Shadow.CSM.MaxCascades"), 1, RenderTag);
                    SetTemporary(TEXT("r.Shadow.MaxCSMResolution"), 1024, RenderTag);
                    SetTemporary(TEXT("r.Shadow.MaxResolution"), 2048, RenderTag);
                    SetTemporary(TEXT("r.Shadow.DistanceScale"), .6f, RenderTag);
                    SetTemporary(TEXT("r.BloomQuality"), 4, RenderTag);
                    // The production iOS standard path already uses the analytic Air fallback when froxels are unavailable.
                    SetTemporary(TEXT("r.VolumetricFog"), 0, RenderTag);
                }
                else IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(RenderTag, ECVF_SetByTemp);
            }
            if (bUseLow && Viewport)
            {
                const FIntPoint Size = Viewport->GetSizeXY();
                if (Size.GetMin() <= 0) return;
                const float Pixels = float(Size.X) * float(Size.Y);
                const int32 Steps = int32(FMath::RoundHalfToEven(20.f * FMath::Sqrt(LowPixelBudget / Pixels)));
                const int32 Percent = 5 * FMath::Clamp(Steps, 10, 20);
                if (Percent != State.AppliedScale)
                {
                    State.AppliedScale = Percent;
                    SetTemporary(TEXT("r.ScreenPercentage"), float(Percent), RenderTag);
                }
            }
        }

        void ApplyEffectiveSettings()
        {
            if (!GEngine || !GEngine->IsInitialized()) return;
            const auto* Settings = GEngine->GetGameUserSettings();
            if (!Settings) return;
            const bool bUseLow = State.bSystemLow && ReadPolicy() == Follow;
            const int32 Target = bUseLow ? BatteryRate : RequestedFrameRate(Settings);
            if (Target != State.AppliedPace)
            {
                State.AppliedPace = Target;
                // The engine's iOS CADisplayLink only adopts a new sync interval while vsync is enabled.
                SetTemporary(TEXT("r.VSync"), 1, PacingTag);
                // Keep the game-thread cap as a fallback when the system suppresses a requested display pace.
                SetTemporary(TEXT("t.MaxFPS"), float(Target), PacingTag);
                IOS::SetFramePace(Target);
            }
            ApplyRenderOverride(bUseLow, GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr);
        }

        void PollSystem()
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= State.NextPowerPoll)
            {
                State.NextPowerPoll = Now + 2.;
                State.bSystemLow = FPlatformMisc::IsInLowPowerMode();
            }
            ApplyEffectiveSettings();
        }

        void OnSystemPowerChanged(bool bLow)
        {
            State.bSystemLow = bLow;
            ApplyEffectiveSettings();
        }

        FDelayedAutoRegisterHelper RegisterPower(EDelayedRegisterRunPhase::EndOfEngineInit, []
        {
            if (IsRunningCommandlet() || !FApp::CanEverRender()) return;
            PollSystem();
            FCoreDelegates::OnLowPowerMode.AddStatic(&OnSystemPowerChanged);
            FCoreDelegates::OnBeginFrame.AddStatic(&PollSystem);
        });
#endif
    }

    bool SupportsSystemLowPower()
    {
#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        return true;
#else
        return false;
#endif
    }

    bool SupportsProMotion()
    {
#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        return IOS::CanPaceProMotion();
#else
        return false;
#endif
    }

    int32 ReadPolicy()
    {
#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        int32 Value = Follow;
        if (GConfig) GConfig->GetInt(Section, PolicyKey, Value, GGameUserSettingsIni);
        return FMath::Clamp(Value, Follow, Ignore);
#else
        return 0;
#endif
    }

    void WritePolicy(int32 Index)
    {
#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        if (!GConfig) return;
        GConfig->SetInt(Section, PolicyKey, FMath::Clamp(Index, Follow, Ignore), GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
        ApplyEffectiveSettings();
#endif
    }

    int32 RequestedFrameRate(const UGameUserSettings* Settings)
    {
        const int32 Saved = Settings ? FMath::RoundToInt(Settings->GetFrameRateLimit()) : DefaultRate;
        return Saved > 0 ? ClosestRate(Saved, SupportsProMotion()) : DefaultRate;
    }

    int32 EffectiveFrameRate(const UGameUserSettings* Settings)
    {
#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
        if (State.bSystemLow && ReadPolicy() == Follow) return BatteryRate;
#endif
#if !PLATFORM_IOS || PLATFORM_TVOS || PLATFORM_VISIONOS
        const int32 ActualLimit = Settings ? FMath::RoundToInt(Settings->GetFrameRateLimit()) : 0;
        if (ActualLimit > 0) return ActualLimit;
#endif
        return RequestedFrameRate(Settings);
    }
}