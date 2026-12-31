#include "FrontRoomsHdrSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HDRHelper.h"
#include "RHI.h"
#include "Widgets/SWindow.h"

/** Copies the player's HDR values into the renderer. The engine does it by itself only after some console variable has changed. */
extern ENGINE_API void HDRSettingChangedSinkCallback();

namespace FrontRoomsHdrSettings
{
    namespace
    {
        constexpr int32 Peaks[] {AutoPeak, 400, 600, 1000, 1500, 2000};
        constexpr int32 DarkestWhite = 80;
        constexpr int32 BrightestWhite = 400;
        constexpr int32 WhiteStep = 20;
        constexpr int32 StandardWhite = 300;

#if WITH_DEV_AUTOMATION_TESTS
        TOptional<bool> ScreenForTest;
#endif

        void Change(TFunctionRef<void(UGameUserSettings&)> Write)
        {
            auto* Settings = UGameUserSettings::GetGameUserSettings();
            if (!Settings) return;
            Write(*Settings);
            HDRSettingChangedSinkCallback();
            Settings->SaveSettings();
        }
    }

#if WITH_DEV_AUTOMATION_TESTS
    void SetScreenForTest(TOptional<bool> bInHdr) { ScreenForTest = bInHdr; }
#endif

    bool IsScreenInHdr()
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (ScreenForTest) return *ScreenForTest;
#endif
        if (!GDynamicRHI || !GRHISupportsHDROutput) return false;
        FDisplayInformationArray Screens;
        RHIGetDisplaysInformation(Screens);
        const auto Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
        if (!Window || Screens.IsEmpty()) return true;

        // The engine's own choice: the screen that shows the largest part of the window.
        const FSlateRect Place = Window->GetRectInScreen();
        const FIntRect On(int32(Place.Left), int32(Place.Top), int32(Place.Right), int32(Place.Bottom));
        bool bInHdr = Screens[0].bHDRSupported;
        int32 Largest = 0;
        for (const FDisplayInformation& Screen : Screens)
        {
            FIntRect Part = On;
            Part.Clip(Screen.DesktopCoordinates);
            if (Part.Area() <= Largest) continue;
            Largest = Part.Area();
            bInHdr = Screen.bHDRSupported;
        }
        return bInHdr;
    }

    bool IsOn() { return IsHDREnabled() && IsScreenInHdr(); }

    void SetOn(bool bOn)
    {
        Change([bOn](UGameUserSettings& Settings) { Settings.SetHDREnabled(bOn); });
    }

    int32 Peak()
    {
        const auto* Settings = UGameUserSettings::GetGameUserSettings();
        return Settings && Settings->IsHDRCalibrationUsed() ? Settings->GetMaximumHDRDisplayNits() : AutoPeak;
    }

    void SetPeak(int32 Nits)
    {
        Change([Nits](UGameUserSettings& Settings)
        {
            Settings.SetHDRCalibrationUsed(Nits != AutoPeak);
            // The engine must never see 0 here: it would build the picture for a screen without any light.
            Settings.SetMaximumHDRDisplayNits(Nits == AutoPeak ? 1000 : Nits);
        });
    }

    int32 PaperWhite()
    {
        const auto* Settings = UGameUserSettings::GetGameUserSettings();
        const float Nits = Settings ? Settings->GetHDRPaperWhiteNits() : float(StandardWhite);
        return FMath::Clamp(FMath::RoundToInt32(Nits / WhiteStep) * WhiteStep, DarkestWhite, BrightestWhite);
    }

    void SetPaperWhite(int32 Nits)
    {
        Change([Nits](UGameUserSettings& Settings)
        {
            // The menu and the phone follow the paper, unless a file says otherwise.
            Settings.SetHDRPaperWhiteNits(float(FMath::Clamp(Nits, DarkestWhite, BrightestWhite)));
        });
    }

    void AppendRows(TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows)
    {
        using namespace FrontRoomsDesktopSettingsRows;
        if (!IsHDRAllowed()) return;
        const auto Word = [](const TCHAR* Text) { return FText::FromString(Text); };

        const auto Switch = SwitchRow(Focus, Word(TEXT("HDR DISPLAY")), TAttribute<FText>::CreateLambda([Word]
            {
                return Word(IsScreenInHdr()
                    ? TEXT("Shows lamps and signs brighter than white paper on an HDR screen. OFF sends the normal picture.")
                    : TEXT("This screen is not in HDR. Turn HDR on for it in the Windows display settings first."));
            }),
            TEXT("FrontRooms.Display.HDR"), TAttribute<bool>::CreateLambda([] { return IsOn(); }), [](bool bOn) { SetOn(bOn); },
            false, Word(TEXT("SDR")), Word(TEXT("FULL RANGE")));
        SetLocked(*Switch, TAttribute<bool>::CreateLambda([] { return !IsScreenInHdr(); }));
        Rows.Add(Switch);

        const auto WhileOn = TAttribute<EVisibility>::CreateLambda([] { return IsOn() ? EVisibility::Visible : EVisibility::Collapsed; });
        TArray<FChoice> Limits;
        for (const int32 Nits : Peaks)
            Limits.Add({Nits == AutoPeak ? Word(TEXT("AUTO")) : FText::FromString(FString::FromInt(Nits)), {},
                FName(*FString::Printf(TEXT("FrontRooms.Display.Peak.%d"), Nits)),
                TAttribute<bool>::CreateLambda([Nits] { return Peak() == Nits; }),
                FOnClicked::CreateLambda([Nits] { SetPeak(Nits); return FReply::Handled(); })});
        const auto Limit = Segments(Focus, Word(TEXT("PEAK BRIGHTNESS")),
            Word(TEXT("The brightest light your screen can show, in nits. AUTO asks the screen. Too high, and lamps lose their shape; too low, and they look dull.")),
            MoveTemp(Limits), 0, true, WhileOn);
        Rows.Add(Limit);

        TArray<FChoice> Whites;
        TArray<float> Positions;
        for (int32 Nits = DarkestWhite; Nits <= BrightestWhite; Nits += WhiteStep)
        {
            Whites.Add({FText::FromString(FString::FromInt(Nits)), {}, NAME_None,
                TAttribute<bool>::CreateLambda([Nits] { return PaperWhite() == Nits; }),
                FOnClicked::CreateLambda([Nits] { SetPaperWhite(Nits); return FReply::Handled(); })});
            Positions.Add(float(Nits - DarkestWhite) / (BrightestWhite - DarkestWhite));
        }
        const auto Paper = SliderRow(Focus, Word(TEXT("PAPER WHITE")),
            Word(TEXT("How bright white paper and this menu are on an HDR screen, in nits. Raise it in a bright room, lower it in a dark one.")),
            TEXT("FrontRooms.Display.PaperWhite"), MoveTemp(Whites), MoveTemp(Positions), (StandardWhite - DarkestWhite) / WhiteStep, WhileOn);
        Rows.Add(Paper);

        // Windows can switch HDR off while one of the two holds the focus. It would vanish with the row, and with it the keys.
        Switch->RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateLambda(
            [WeakSwitch = Switch.ToWeakPtr(), Limit = Limit.ToWeakPtr(), Paper = Paper.ToWeakPtr()](double, float)
            {
                if (!IsOn())
                    for (const auto& Weak : {Limit, Paper})
                        if (const auto Row = Weak.Pin(); Row && Row->HasAnyUserFocus())
                            FSlateApplication::Get().SetAllUserFocus(WeakSwitch.Pin(), EFocusCause::SetDirectly);
                return EActiveTimerReturnType::Continue;
            }));
    }
}
