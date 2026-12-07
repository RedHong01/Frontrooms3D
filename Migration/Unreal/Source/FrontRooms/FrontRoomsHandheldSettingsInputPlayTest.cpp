#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "HAL/IConsoleManager.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"
#include "Widgets/Colors/SColorBlock.h"

UObject* FrontRoomsPauseFrostResourceForTest(const SWidget& Overlay);

namespace
{
    TSharedPtr<SWidget> FindHandheldSettingsWidget(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (!Widget->GetVisibility().IsVisible()) return nullptr;
        if (Widget->GetTag() == Tag) return Widget;
        if (FChildren* Children = Widget->GetChildren())
            for (int32 Index = 0; Index < Children->Num(); ++Index)
                if (auto Found = FindHandheldSettingsWidget(Children->GetChildAt(Index), Tag)) return Found;
        return nullptr;
    }

    namespace Touch = FrontRoomsTouchDisplay;
    namespace Layout = frontrooms::migration::touchGameplay;
    using Touch::EControlPreference;
    constexpr TCHAR ControlsSection[] = TEXT("FrontRooms.Touch");

    bool ConfirmSavedHandheldControls(FAutomationTestBase& Test, const FString& ConfigPath)
    {
        FConfigFile FromDisk;
        FromDisk.Read(ConfigPath);
        bool bFloating = true, bStick = true;
        int32 Scale = 0, Opacity = 0;
        return Test.TestTrue(TEXT("The isolated settings file contains FIXED, BUTTON, 140% size and 20% opacity"),
            FromDisk.GetBool(ControlsSection, TEXT("FloatingStick"), bFloating) && !bFloating &&
            FromDisk.GetBool(ControlsSection, TEXT("SprintSocket"), bStick) && !bStick &&
            FromDisk.GetInt(ControlsSection, TEXT("Scale"), Scale) && Scale == 140 &&
            FromDisk.GetInt(ControlsSection, TEXT("Opacity"), Opacity) && Opacity == 20);
    }

    class FFrontRoomsHandheldControlsRun final : public IAutomationLatentCommand
    {
    public:
        FFrontRoomsHandheldControlsRun(FAutomationTestBase& InTest, IConsoleVariable& InPreview, FString InConfigPath)
            : Test(InTest), Preview(InPreview), ConfigPath(MoveTemp(InConfigPath)), OldPreview(Preview.GetInt()),
              Deadline(FPlatformTime::Seconds() + 70.)
        {
            Preview.Set(1, ECVF_SetByCode);
        }

        ~FFrontRoomsHandheldControlsRun()
        {
            Preview.Set(OldPreview, ECVF_SetByCode);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Handheld Controls timed out in phase %d"), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Window || !Window->GetNativeWindow() || !Viewport->Viewport) return false;

            if (Mode->IsAtTitle())
            {
                const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (Camera && Camera->CanAcceptStart()) Mode->StartFromTitle(*Player);
                return false;
            }

            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Pawn || Player->GetViewTarget() != Pawn || !Mode->GetRuntimeWorld()) return false;
            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 500 || Height < 400) return false;
            const auto Display = Touch::Query({double(Width), double(Height)});
            using Layout::Point;
            const Point Frame{float(Display.Points.X), float(Display.Points.Y)};
            const auto& Safe = Display.Insets;
            const auto Prefs = Touch::ControlPreferences();
            const Layout::Layout Geometry({Frame, {Safe.Left, Safe.Bottom, Frame.x - Safe.Right, Frame.y - Safe.Top}},
                Layout::LayoutScale(float(Prefs.ScalePercent), Display.IsLarge()), PLATFORM_ANDROID ? 24.f : 0.f);
            const auto Send = [&](ETouchIndex::Type Finger, ETouchType::Type Type, Point P)
            {
                const FTouchId Id(Device(), Finger);
                return Viewport->InputTouch(Viewport->Viewport, Id, Type, Display.ToPixels({P.x, P.y}),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            const auto Tap = [&](ETouchIndex::Type Finger, Point P)
            {
                const bool bDown = Send(Finger, ETouchType::Began, P);
                return Send(Finger, ETouchType::Ended, P) && bDown;
            };
            const auto* Hud = Player->GetTouchHudForTest();
            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindHandheldSettingsWidget(Window->GetContent(), FName(Tag));
            };
            auto& Slate = FSlateApplication::Get();

            switch (Phase)
            {
            case EPhase::Start:
                if (!Hud || Hud->GetPaintCount() == 0) return false;
                if (!Test.TestTrue(TEXT("Fresh handheld Controls use FLOATING, STICK, 100% size and 34% opacity"),
                        Prefs.bFloatingStick && Prefs.bRunWithStick && Prefs.ScalePercent == 100 && Prefs.OpacityPercent == 34) ||
                    !Test.TestTrue(TEXT("A real touch opens the Settings sheet"),
                        Tap(ETouchIndex::Touch2, Geometry.PauseCentre()) && Mode->IsCampaignPaused()))
                    return true;
                Mode->StepSettingsTab(*Player, 2 - Mode->GetPauseTabForTest());
                Phase = bStickHints ? EPhase::Hints : EPhase::Fixed;
                return false;

            case EPhase::Hints:
            {
                const auto Row = Find(TEXT("FrontRooms.Pause.StickHints"));
                const auto PhoneHints = Find(TEXT("FrontRooms.Pause.PhoneHints"));
                if (GFrameCounter < StableFrame || !PhoneHints || !Ready(Row, Find(TEXT("FrontRooms.Pause.SettingsScroll"))))
                    return false;
                const auto Check = StaticCastSharedPtr<SCheckBox>(Row);
                bool bSlow = false, bRun = false;
                const bool bReadSlow = GConfig->GetBool(TEXT("FrontRooms.Touch.Taught"), TEXT("Slow"), bSlow, GGameUserSettingsIni);
                const bool bReadRun = GConfig->GetBool(TEXT("FrontRooms.Touch.Taught"), TEXT("Run"), bRun, GGameUserSettingsIni);
                const bool bEnabled = HintStep % 2 == 0;
                if (!Test.TestTrue(FString::Printf(TEXT("STICK HINTS touch %d has the authored checked state and retains PHONE HINTS"), HintStep),
                        Check->IsChecked() == bEnabled && StaticCastSharedPtr<SCheckBox>(PhoneHints)->IsChecked() &&
                        (HintStep == 0 || (bReadSlow && bReadRun && bSlow == !bEnabled && bRun == !bEnabled))))
                    return true;
                if (HintStep == 3)
                {
                    Phase = EPhase::Fixed;
                    return false;
                }
                const auto& At = Row->GetCachedGeometry();
                const auto Centre = At.LocalToAbsolute(At.GetLocalSize() * .5);
                Slate.OnTouchStarted(Window->GetNativeWindow(), Centre, 1.f, 0, User(), Device());
                Slate.OnTouchEnded(Centre, 0, User(), Device());
                ++HintStep;
                StableFrame = GFrameCounter + 2;
                return false;
            }

            case EPhase::Fixed:
            {
                const auto Floating = Find(TEXT("FrontRooms.Pause.TouchStick.1"));
                const auto Fixed = Find(TEXT("FrontRooms.Pause.TouchStick.0"));
                if (!Floating || !Ready(Fixed, Find(TEXT("FrontRooms.Pause.SettingsScroll")))) return false;
                if (!Test.TestTrue(TEXT("The authored FLOATING choice is selected by default"), !Floating->IsEnabled() && Fixed->IsEnabled()))
                    return true;
                const auto& At = Fixed->GetCachedGeometry();
                const auto Centre = At.LocalToAbsolute(At.GetLocalSize() * .5);
                Slate.OnTouchStarted(Window->GetNativeWindow(), Centre, 1.f, 0, User(), Device());
                Slate.OnTouchEnded(Centre, 0, User(), Device());
                StableFrame = GFrameCounter + 2;
                Phase = EPhase::FixedApplied;
                return false;
            }

            case EPhase::FixedApplied:
            {
                if (GFrameCounter < StableFrame) return false;
                const auto Floating = Find(TEXT("FrontRooms.Pause.TouchStick.1"));
                const auto Fixed = Find(TEXT("FrontRooms.Pause.TouchStick.0"));
                if (!Floating || !Fixed) return false;
                if (!Test.TestTrue(TEXT("A touch on the FIXED choice updates the Settings row and live control preference"),
                        !Fixed->IsEnabled() && Floating->IsEnabled() && !Touch::ControlPreferences().bFloatingStick))
                    return true;
                Phase = EPhase::RunButton;
                return false;
            }

            case EPhase::RunButton:
            {
                const auto Stick = Find(TEXT("FrontRooms.Pause.TouchRun.1"));
                const auto Button = Find(TEXT("FrontRooms.Pause.TouchRun.0"));
                if (!Stick || !Ready(Button, Find(TEXT("FrontRooms.Pause.SettingsScroll"))) ||
                    (!Button->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Button, EFocusCause::Navigation))) return false;
                if (!Test.TestTrue(TEXT("The authored STICK run choice is selected by default"), !Stick->IsEnabled() && Button->IsEnabled()))
                    return true;
                Press(EKeys::Enter);
                StableFrame = GFrameCounter + 2;
                Phase = EPhase::RunApplied;
                return false;
            }

            case EPhase::RunApplied:
            {
                if (GFrameCounter < StableFrame) return false;
                const auto Stick = Find(TEXT("FrontRooms.Pause.TouchRun.1"));
                const auto Button = Find(TEXT("FrontRooms.Pause.TouchRun.0"));
                if (!Stick || !Button) return false;
                if (!Test.TestTrue(TEXT("Keyboard Accept on BUTTON changes the row and live run preference"),
                        !Button->IsEnabled() && Stick->IsEnabled() && !Touch::ControlPreferences().bRunWithStick))
                    return true;
                Phase = EPhase::Scale;
                return false;
            }

            case EPhase::Scale:
                if (!CheckSlider(Find(TEXT("FrontRooms.Pause.TouchSize")), Find(TEXT("FrontRooms.Pause.SettingsScroll")),
                        EControlPreference::Scale, {80, 100, 120, 140}, false, false)) return false;
                if (bFailed) return true;
                Phase = EPhase::Opacity;
                return false;

            case EPhase::Opacity:
                if (!CheckSlider(Find(TEXT("FrontRooms.Pause.TouchOpacity")), Find(TEXT("FrontRooms.Pause.SettingsScroll")),
                        EControlPreference::Opacity, {20, 34, 50, 65}, true, true)) return false;
                if (bFailed || !ConfirmSavedHandheldControls(Test, ConfigPath)) return true;
                Press(EKeys::Escape);
                if (!Test.TestTrue(TEXT("The real Settings sheet releases pause before the layout check"), !Mode->IsCampaignPaused()))
                    return true;
                Phase = EPhase::BeginMove;
                return false;

            case EPhase::BeginMove:
            {
                const Point Start{Frame.x * .26f, Frame.y * .3f};
                const Point Origin = Geometry.StickRest();
                if (!Test.TestTrue(TEXT("The test touch and fixed origin are distinct"),
                        (Start - Origin).Magnitude() > 24.f && Geometry.InMoveZone(Start)) ||
                    !Test.TestTrue(TEXT("A real touch claims movement after changing Settings"),
                        Send(ETouchIndex::Touch1, ETouchType::Began, Start)))
                    return true;
                Ahead = {Origin.x, Origin.y + Geometry.RunLineRadius() + 16.f};
                Phase = EPhase::FixedOrigin;
                return false;
            }

            case EPhase::FixedOrigin:
                if (!Hud || Hud->GetPaintCount() == 0 || Hud->GetPaintState().liveAlpha < .8f) return false;
                {
                    const auto& Painted = Hud->GetPaintState();
                    const auto Origin = Geometry.StickRest();
                    const auto Faint = frontrooms::migration::touchHud::StickColors(0.f, 0.f, 0.f, 0.f, 0.f, 20.f / 34.f, false);
                    if (!Test.TestTrue(TEXT("HUD uses the 140% fixed-stick origin and 20% ghost opacity"),
                            (Painted.liveOrigin - Origin).Magnitude() < .5f &&
                            FMath::IsNearlyEqual(Painted.ghostStyle.rim.alpha, Faint.rim.alpha, .01f) &&
                            FMath::IsNearlyEqual(Painted.runStyle.label.alpha, 1.f, .01f)))
                        return true;
                }
                Send(ETouchIndex::Touch1, ETouchType::Moved, Ahead);
                Phase = EPhase::MoveForward;
                return false;

            case EPhase::MoveForward:
                if (Pawn->GetPlayerGait() == frontrooms::migration::PlayerGait::Still) return false;
                if (!Test.TestTrue(TEXT("Pushing past the ring in BUTTON mode does not start sprint"),
                        Pawn->GetPlayerGait() == frontrooms::migration::PlayerGait::Walk) ||
                    !Test.TestTrue(TEXT("The resized RUN button consumes a real second viewport touch"),
                        Tap(ETouchIndex::Touch2, Geometry.RunCentre())))
                    return true;
                Phase = EPhase::RunActive;
                return false;

            case EPhase::RunActive:
                if (Pawn->GetPlayerGait() != frontrooms::migration::PlayerGait::Run) return false;
                Send(ETouchIndex::Touch1, ETouchType::Ended, Ahead);
                if (bStickHints)
                {
                    FConfigFile Disk;
                    Disk.Read(ConfigPath);
                    bool bSlow = false, bRun = false;
                    if (!Test.TestTrue(TEXT("The isolated INI retained both retired stick lessons after the real Settings inputs"),
                            Disk.GetBool(TEXT("FrontRooms.Touch.Taught"), TEXT("Slow"), bSlow) && bSlow &&
                            Disk.GetBool(TEXT("FrontRooms.Touch.Taught"), TEXT("Run"), bRun) && bRun))
                        return true;
                }
                Test.AddInfo(TEXT("Real handheld Controls rows, stepped values, isolated INI and live stick/RUN crossed the authored checks."));
                return true;
            }
            return false;
        }

    private:
        static FPlatformUserId User() { return FPlatformUserId::CreateFromInternalId(0); }
        static FInputDeviceId Device() { return FInputDeviceId::CreateFromInternalId(0); }

        static void Press(FKey Key)
        {
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
            Slate.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
        }

        static bool Ready(const TSharedPtr<SWidget>& Target, const TSharedPtr<SWidget>& Scrolling)
        {
            if (!Target || !Scrolling || Scrolling->GetCachedGeometry().GetLocalSize().Y < 20.f) return false;
            const auto Area = Scrolling->GetCachedGeometry().GetLayoutBoundingRect();
            const auto Rect = Target->GetCachedGeometry().GetLayoutBoundingRect();
            if (Target->GetCachedGeometry().GetLocalSize().GetMin() < 1.f ||
                Rect.Top < Area.Top || Rect.Bottom > Area.Bottom)
            {
                StaticCastSharedPtr<SScrollBox>(Scrolling)->ScrollDescendantIntoView(Target, false, EDescendantScrollDestination::Center);
                return false;
            }
            return Target->GetRenderOpacity() > .99f;
        }

        bool CheckSlider(const TSharedPtr<SWidget>& Target, const TSharedPtr<SWidget>& Scrolling, EControlPreference Setting,
            TConstArrayView<int32> Stops, bool bPad, bool bReturnToLow)
        {
            if (GFrameCounter < StableFrame || !Ready(Target, Scrolling) ||
                (!Target->HasKeyboardFocus() && !FSlateApplication::Get().SetKeyboardFocus(Target, EFocusCause::Navigation)))
                return false;
            const auto Slider = StaticCastSharedPtr<SSlider>(Target);
            if (SliderStep == INDEX_NONE)
            {
                Press(EKeys::Enter);
                SliderStep = 0;
                StableFrame = GFrameCounter + 2;
                return false;
            }

            // Bound Slate attributes refresh on later UI ticks between the input events.
            const int32 Last = Stops.Num() - 1;
            TArray<int32, TInlineAllocator<12>> Targets{0, 0};
            for (int32 Index = 1; Index <= Last; ++Index)
                Targets.Add(Index);
            Targets.Add(Last);
            if (bReturnToLow)
                for (int32 Index = Last - 1; Index >= 0; --Index)
                    Targets.Add(Index);

            const int32 Previous = SliderStep == 0 ? 1 : Targets[SliderStep - 1];
            if (SliderStep > 0)
            {
                const int32 Actual = Touch::ControlPreference(Setting);
                const float Displayed = Slider->GetValue();
                if (!Test.TestTrue(FString::Printf(TEXT("The authored slider stop is %d%% (runtime %d%%, normalized %.3f)"),
                    Stops[Previous], Actual, Displayed),
                    Actual == Stops[Previous] && FMath::IsNearlyEqual(Displayed, float(Previous) / float(Last), .001f)))
                {
                    bFailed = true;
                    return true;
                }
            }
            if (SliderStep == Targets.Num())
            {
                Press(EKeys::Enter);
                SliderStep = INDEX_NONE;
                return true;
            }
            const bool bMoveLeft = Targets[SliderStep] == 0 || Targets[SliderStep] < Previous;
            Press(bPad ? (bMoveLeft ? EKeys::Gamepad_DPad_Left : EKeys::Gamepad_DPad_Right) :
                (bMoveLeft ? EKeys::Left : EKeys::Right));
            ++SliderStep;
            StableFrame = GFrameCounter + 2;
            return false;
        }

        enum class EPhase { Start, Hints, Fixed, FixedApplied, RunButton, RunApplied, Scale, Opacity, BeginMove, FixedOrigin, MoveForward, RunActive };
        FAutomationTestBase& Test;
        IConsoleVariable& Preview;
        FString ConfigPath;
        int32 OldPreview;
        const double Deadline;
        EPhase Phase = EPhase::Start;
        uint64 StableFrame = 0;
        int32 SliderStep = INDEX_NONE;
        int32 HintStep = 0;
        const bool bStickHints = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestStickHintsSettings"));
        Layout::Point Ahead;
        bool bFailed = false;
    };

    class FFrontRoomsHandheldSettingsRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsHandheldSettingsRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.),
              bCurtainProof(FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestHandheldCurtain"))) {}

        ~FFrontRoomsHandheldSettingsRun() override { RemoveCurtainWitness(); }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Handheld settings timed out in phase %d"), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Window || !Window->GetNativeWindow()) return false;

            if (Phase == EPhase::Start)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart()) Mode->StartFromTitle(*Player);
                    return false;
                }
                const APawn* Pawn = Player->GetPawn();
                if (!Pawn || Player->GetViewTarget() != Pawn || Player->IsMoveInputIgnored() || !Mode->GetRuntimeWorld())
                    return false;
                if (bCurtainProof) return OpenCurtain(*Viewport, *Window, *Mode, *Player, *World);
                Mode->ToggleCampaignPause(*Player);
                Phase = EPhase::Shade;
                return false;
            }

            if (bCurtainProof) return UpdateCurtain(*Viewport, *Window, *Mode, *Player, *World);

            if (Phase == EPhase::OpenAssist)
            {
                Mode->ToggleCampaignPause(*Player);
                Mode->StepSettingsTab(*Player, 3 - Mode->GetPauseTabForTest());
                Phase = EPhase::Pad;
                return false;
            }

            if (Phase == EPhase::OpenAndroid)
            {
                Mode->ToggleCampaignPause(*Player);
                Phase = EPhase::Android;
                return false;
            }

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindHandheldSettingsWidget(Window->GetContent(), FName(Tag));
            };
            const auto Sheet = Find(TEXT("FrontRooms.Pause.HandheldSheet"));
            if (!Sheet || Sheet->GetCachedGeometry().GetLocalSize().GetMin() <= 0.) return false;

            if (Phase == EPhase::Shade)
            {
                const auto Tabs = Find(TEXT("FrontRooms.Pause.Frame.Tabs"));
                if (!Tabs || Tabs->GetCachedGeometry().GetLocalSize().GetMin() <= 0.) return false;
                if (!Paused(*Mode, *World, TEXT("The handheld pause opens the actual Settings sheet"))) return true;
                if (!Test.TestTrue(TEXT("The handheld modal owns Slate keyboard focus"), Sheet->HasKeyboardFocus()))
                    return true;

                const auto& Modal = Sheet->GetCachedGeometry();
                const auto& TabStrip = Tabs->GetCachedGeometry();
                const double HalfHeight = Modal.GetLocalSize().Y * .5;
                const auto Outside = Modal.LocalToAbsolute({8., HalfHeight});
                const auto InSheetBlank = TabStrip.LocalToAbsolute({TabStrip.GetLocalSize().X * .5, TabStrip.GetLocalSize().Y + 5.});
                const auto Drag = Modal.LocalToAbsolute({8., HalfHeight + Modal.GetLocalSize().Y * .25});

                TouchStart(*Window, InSheetBlank);
                TouchEnd(InSheetBlank);
                if (!Paused(*Mode, *World, TEXT("A blank press inside the sheet does not resume"))) return true;

                TouchStart(*Window, Outside);
                TouchMove(Drag);
                TouchEnd(Drag);
                if (!Paused(*Mode, *World, TEXT("An outside drag exceeding slop does not resume"))) return true;

                TouchStart(*Window, Outside);
                TouchStart(*Window, Outside, 1);
                TouchEnd(Outside, 1);
                if (!Paused(*Mode, *World, TEXT("A second pointer cannot release the owner’s capture"))) return true;
                TouchMove(InSheetBlank);
                TouchEnd(InSheetBlank);
                if (!Paused(*Mode, *World, TEXT("A captured outside touch released over the sheet does not resume"))) return true;

                TouchStart(*Window, Outside);
                if (!Paused(*Mode, *World, TEXT("The outside touch remains armed until release"))) return true;
                TouchEnd(Outside);
                if (!Resumed(*Mode, *World, TEXT("A valid captured scrim tap resumes through actual Slate"))) return true;
                Phase = EPhase::OpenAssist;
                return false;
            }

            const auto LanguageWidget = Find(TEXT("FrontRooms.Language.Menu"));
            if (!LanguageWidget) return false;
            const auto Language = StaticCastSharedPtr<SExpandableArea>(LanguageWidget);
            Language->SetExpanded(true);
            if (!Test.TestTrue(TEXT("The actual language subpanel is expanded"), Language->IsExpanded())) return true;
            if (Phase == EPhase::Pad)
            {
                const auto Device = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad);
                const auto Back = Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo
                    ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
                Press(Back);
                if (!Paused(*Mode, *World, TEXT("The first controller Back keeps Settings paused")) ||
                    !Test.TestFalse(TEXT("The first controller Back folds the actual language subpanel"), Language->IsExpanded()))
                    return true;
                Press(Back, true);
                if (!Paused(*Mode, *World, TEXT("A repeated controller Back does not resume"))) return true;
                Press(Back);
                if (!Resumed(*Mode, *World, TEXT("A distinct second controller Back resumes"))) return true;
                Phase = EPhase::OpenAndroid;
                return false;
            }

            Press(EKeys::Android_Back);
            Resumed(*Mode, *World, TEXT("Android platform Back resumes directly from the handheld sheet"));
            return true;
        }

    private:
        struct FCurtain
        {
            TSharedPtr<SWidget> Root;
            TSharedPtr<SImage> Frost;
            TSharedPtr<SWidget> Veil;

            bool IsValid() const { return Root && Frost && Veil; }

            float Alpha() const
            {
                const float Black = Veil->GetRenderOpacity();
                return Black + (1.f - Black) * Frost->GetRenderOpacity();
            }

            UObject* Resource() const
            {
                return FrontRoomsPauseFrostResourceForTest(*Root);
            }
        };

        static FCurtain FindCurtain(SWindow& Window)
        {
            const auto& Content = Window.GetContent();
            return {
                FindHandheldSettingsWidget(Content, TEXT("FrontRooms.Pause.HandheldSheet")),
                StaticCastSharedPtr<SImage>(FindHandheldSettingsWidget(Content, TEXT("FrontRooms.Pause.Glass.Frost"))),
                FindHandheldSettingsWidget(Content, TEXT("FrontRooms.Pause.Glass.Veil"))
            };
        }

        void RemoveCurtainWitness()
        {
            if (CurtainWitness && CurtainViewport.IsValid())
                CurtainViewport->RemoveViewportWidgetContent(CurtainWitness.ToSharedRef());
            CurtainWitness.Reset();
            CurtainViewport.Reset();
        }

        static bool TapHudPause(UGameViewportClient& Client, APlayerController& Player)
        {
            int32 Width = 0, Height = 0;
            Player.GetViewportSize(Width, Height);
            if (!Client.Viewport || Width < 500 || Height < 400) return false;
            const auto Display = Touch::Query({double(Width), double(Height)});
            const Layout::Point Frame{float(Display.Points.X), float(Display.Points.Y)};
            const auto& Safe = Display.Insets;
            const auto Prefs = Touch::ControlPreferences();
            const Layout::Layout Geometry({Frame, {Safe.Left, Safe.Bottom, Frame.x - Safe.Right, Frame.y - Safe.Top}},
                Layout::LayoutScale(float(Prefs.ScalePercent), Display.IsLarge()), PLATFORM_ANDROID ? 24.f : 0.f);
            const auto Centre = Geometry.PauseCentre();
            const auto Pixel = Display.ToPixels({Centre.x, Centre.y});
            const FTouchId Finger(Device(), ETouchIndex::Touch2);
            const bool bDown = Client.InputTouch(Client.Viewport, Finger, ETouchType::Began, Pixel, 1.f,
                FPlatformTime::Cycles64());
            return Client.InputTouch(Client.Viewport, Finger, ETouchType::Ended, Pixel, 0.f,
                FPlatformTime::Cycles64()) && bDown;
        }

        bool OpenCurtain(UGameViewportClient& Client, SWindow& Window, AFrontRoomsCampaignMode& Mode,
            APlayerController& Player, UWorld& World)
        {
            const auto* Controller = Cast<AFrontRoomsCampaignController>(&Player);
            const auto* Hud = Controller ? Controller->GetTouchHudForTest() : nullptr;
            if (!Hud || Hud->GetPaintCount() == 0) return false;
            if (!CurtainWitness)
            {
                CurtainWitness = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
                    + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(64.f)
                    [
                        SNew(SBox).WidthOverride(180.f).HeightOverride(180.f)
                        [ SNew(SColorBlock).Color(FLinearColor(1.f, 0.f, 1.f)) ]
                    ];
                CurtainViewport = &Client;
                Client.AddViewportWidgetContent(CurtainWitness.ToSharedRef(), 54);
                WitnessFrame = GFrameCounter;
                return false;
            }
            if (GFrameCounter <= WitnessFrame + 1) return false;

            CurtainAt = FPlatformTime::Seconds();
            if (!Test.TestTrue(TEXT("The real HUD pause touch reaches the current campaign Settings"),
                    TapHudPause(Client, Player)) || !Paused(Mode, World, TEXT("The HUD tap pauses on release")))
                return true;
            const auto Curtain = FindCurtain(Window);
            if (!Test.TestTrue(TEXT("Opening starts with only the capped press-frame glass"),
                Curtain.IsValid() && Curtain.Alpha() > 0.f && Curtain.Alpha() <= .16f)) return true;
            Phase = EPhase::CurtainOpening;
            return false;
        }

        bool VerifyFrozenCamera(const FCurtain& Curtain)
        {
            auto* Target = Cast<UTextureRenderTarget2D>(Curtain.Resource());
            if (!Test.TestTrue(TEXT("The handheld curtain has the real 480x268 sRGB camera frost"),
                Target && Target->SizeX == 480 && Target->SizeY == 268 && Target->SRGB && Target->GetFormat() == PF_B8G8R8A8))
                return false;
            auto* Resource = Target->GameThread_GetRenderTargetResource();
            TArray<FColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_UNorm);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Handheld camera frost reads back from the real GPU resource"),
                Resource && Resource->ReadPixels(Pixels, Flags) && Pixels.Num() == Target->SizeX * Target->SizeY))
                return false;
            int32 Darkest = 255, Lightest = 0, Witness = 0;
            for (const auto Color : Pixels)
            {
                const int32 Luma = (Color.R * 54 + Color.G * 183 + Color.B * 19) >> 8;
                Darkest = FMath::Min(Darkest, Luma);
                Lightest = FMath::Max(Lightest, Luma);
                Witness += Color.R > 215 && Color.G < 35 && Color.B > 215;
            }
            if (!Test.TestTrue(TEXT("Frozen gameplay has scene range and excludes the underneath Slate sentinel"),
                Lightest - Darkest >= 15 && Witness == 0)) return false;
            FrozenCamera = Target;
            return true;
        }

        bool UpdateCurtain(UGameViewportClient& Client, SWindow& Window, AFrontRoomsCampaignMode& Mode,
            APlayerController& Player, UWorld& World)
        {
            const auto Curtain = FindCurtain(Window);
            const double Age = FPlatformTime::Seconds() - CurtainAt;

            if (Phase == EPhase::CurtainFinished)
            {
                if (Age < .49 && Curtain.Root) return false;
                Test.TestTrue(TEXT("The closing glass detaches between its .32 s endpoint and the next Slate ticks"),
                    !Curtain.Root && Age >= .30 && Age < .50 && !World.IsPaused() && !Player.IsMoveInputIgnored());
                return true;
            }

            if (!Test.TestTrue(TEXT("The active curtain remains attached"), Curtain.IsValid())) return true;
            const float Alpha = Curtain.Alpha();
            if (Phase == EPhase::CurtainOpening)
            {
                if (Age >= .04 && Age <= .24)
                {
                    const double Expected = 1. - FMath::Pow(1. - Age / .32, 3.);
                    bOpeningSample |= Alpha > .12f && Alpha < .985f && FMath::Abs(Alpha - Expected) <= .19;
                }
                if (Age < .34) return false;
                if (!Test.TestTrue(TEXT("Opening sampled the rising curve and settled to a full .86 black veil"),
                    bOpeningSample && Alpha >= .995f && FMath::IsNearlyEqual(Curtain.Veil->GetRenderOpacity(), .86f, .01f) &&
                    Curtain.Root->HasKeyboardFocus() && Curtain.Root->GetCachedGeometry().GetLocalSize().GetMin() > 0.) ||
                    !VerifyFrozenCamera(Curtain)) return true;

                const auto& Geometry = Curtain.Root->GetCachedGeometry();
                const auto Outside = Geometry.LocalToAbsolute({8., Geometry.GetLocalSize().Y * .5});
                TouchStart(Window, Outside);
                if (!Paused(Mode, World, TEXT("A physical scrim press keeps the run paused until release"))) return true;
                CurtainAt = FPlatformTime::Seconds();
                TouchEnd(Outside);
                WorldAtCurtainClose = World.GetTimeSeconds();
                if (!Resumed(Mode, World, TEXT("A physical scrim release resumes immediately")) ||
                    !Test.TestTrue(TEXT("The release holds the glass while giving world input back immediately"),
                        !Player.IsMoveInputIgnored() && !Player.IsLookInputIgnored() &&
                        !Curtain.Root->GetVisibility().AreChildrenHitTestVisible() &&
                        FMath::IsNearlyEqual(Curtain.Alpha(), Alpha, .002f) &&
                        !FindHandheldSettingsWidget(Window.GetContent(), TEXT("FrontRooms.Pause.Frame.Tabs")))) return true;
                Phase = EPhase::CurtainLifting;
                return false;
            }
            if (Phase == EPhase::CurtainLifting)
            {
                if (Age < .08) return false;
                const double Expected = FMath::Pow(FMath::Clamp(1. - Age / .32, 0., 1.), 2.5);
                if (!Test.TestTrue(TEXT("The .32 s lift follows its curve while game time and input have resumed"),
                    Age < .24 && Alpha > 0.f && Alpha < .75f && FMath::Abs(Alpha - Expected) <= .20 &&
                    World.GetTimeSeconds() > WorldAtCurtainClose && !Player.IsMoveInputIgnored() &&
                    !Mode.IsCampaignPaused() && Curtain.Resource() == FrozenCamera.Get())) return true;
                CurtainAt = FPlatformTime::Seconds();
                if (!Test.TestTrue(TEXT("The real HUD pause still works underneath a closing glass"), TapHudPause(Client, Player)) ||
                    !Paused(Mode, World, TEXT("A physical HUD reopen pauses immediately"))) return true;
                const auto Reopened = FindCurtain(Window);
                if (!Test.TestTrue(TEXT("A reopen turns the same live glass and camera resource around"),
                    Reopened.IsValid() && Reopened.Root == Curtain.Root && Reopened.Frost == Curtain.Frost &&
                    Reopened.Resource() == FrozenCamera.Get() && Reopened.Alpha() >= Alpha - .14f)) return true;
                Phase = EPhase::CurtainReopened;
                return false;
            }

            if (Age < .34) return false;
            if (!Test.TestTrue(TEXT("The reopened Settings has focus and the same frozen camera"),
                Curtain.Root->HasKeyboardFocus() && Alpha >= .995f && Curtain.Resource() == FrozenCamera.Get())) return true;
            CurtainAt = FPlatformTime::Seconds();
            Press(EKeys::Android_Back);
            if (!Resumed(Mode, World, TEXT("Android Back immediately resumes after the re-open"))) return true;
            Phase = EPhase::CurtainFinished;
            return false;
        }

        static FPlatformUserId User() { return FPlatformUserId::CreateFromInternalId(0); }
        static FInputDeviceId Device() { return FInputDeviceId::CreateFromInternalId(0); }

        static void TouchStart(SWindow& Window, FVector2D Point, int32 Pointer = 0)
        {
            FSlateApplication::Get().OnTouchStarted(Window.GetNativeWindow(), Point, 1.f, Pointer, User(), Device());
        }

        static void TouchMove(FVector2D Point)
        {
            FSlateApplication::Get().OnTouchMoved(Point, 1.f, 0, User(), Device());
        }

        static void TouchEnd(FVector2D Point, int32 Pointer = 0)
        {
            FSlateApplication::Get().OnTouchEnded(Point, Pointer, User(), Device());
        }

        static void Press(FKey Key, bool bRepeat = false)
        {
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, bRepeat, 0, 0));
            Slate.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
        }

        bool Paused(const AFrontRoomsCampaignMode& Mode, const UWorld& World, const TCHAR* Label)
        {
            return Test.TestTrue(Label, Mode.IsCampaignPaused() && World.IsPaused());
        }

        bool Resumed(const AFrontRoomsCampaignMode& Mode, const UWorld& World, const TCHAR* Label)
        {
            return Test.TestTrue(Label, !Mode.IsCampaignPaused() && !World.IsPaused());
        }

        enum class EPhase
        {
            Start, Shade, OpenAssist, Pad, OpenAndroid, Android,
            CurtainOpening, CurtainLifting, CurtainReopened, CurtainFinished
        };
        FAutomationTestBase& Test;
        const double Deadline;
        const bool bCurtainProof;
        EPhase Phase = EPhase::Start;
        double CurtainAt = 0., WorldAtCurtainClose = 0.;
        bool bOpeningSample = false;
        uint64 WitnessFrame = 0;
        TWeakObjectPtr<UGameViewportClient> CurtainViewport;
        TSharedPtr<SWidget> CurtainWitness;
        TWeakObjectPtr<UTextureRenderTarget2D> FrozenCamera;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsHandheldSettingsInputTest, "FrontRooms.Settings.Play.HandheldInput",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsHandheldSettingsInputTest::RunTest(const FString&)
{
    const bool bControls = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestHandheldControls"));
    const bool bReloadOnly = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestHandheldControlsReload"));
    if (bControls || bReloadOnly)
    {
        // Use the actual UE config branch path, not the bare GameUserSettings alias.
        const FConfigBranch* Branch = GConfig ? GConfig->FindBranch(FName(*GGameUserSettingsIni), GGameUserSettingsIni) : nullptr;
        const FString Path = Branch ? FPaths::ConvertRelativePathToFull(Branch->IniPath) : FString();
        FString Requested;
        FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Requested);
        const FString Name = FPaths::GetCleanFilename(Path);
        if (!Branch || Requested.IsEmpty() || !FPaths::IsSamePath(Path, FPaths::ConvertRelativePathToFull(Requested)) ||
            !FPaths::IsUnderDirectory(Path, FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir())) ||
            !Name.StartsWith(TEXT("FrontRoomsHandheldControls-")) || !Name.EndsWith(TEXT(".ini")))
        {
            AddError(TEXT("Handheld Controls proof requires -UserDir and -GameUserSettingsINI inside it with a FrontRoomsHandheldControls-<id>.ini file."));
            return false;
        }
        if (bReloadOnly)
        {
            const auto Live = Touch::ControlPreferences();
            return ConfirmSavedHandheldControls(*this, Path) &&
                TestTrue(TEXT("A new process restored saved choices through the campaign's real preference loader"),
                    !Live.bFloatingStick && !Live.bRunWithStick && Live.ScalePercent == 140 && Live.OpacityPercent == 20);
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("NoWrite")) ||
            (FParse::Param(FCommandLine::Get(), TEXT("Multiprocess")) &&
             !FParse::Param(FCommandLine::Get(), TEXT("MultiprocessSaveConfig"))))
        {
            AddError(TEXT("Handheld Controls proof reads the saved profile. Allow config writes in the isolated process."));
            return false;
        }
        auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
        if (!TestNotNull(TEXT("Handheld HUD preview console variable"), Preview)) return false;
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsHandheldControlsRun>(*this, *Preview, Path));
        return true;
    }

    if (!TestTrue(TEXT("This test uses the handheld settings sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsHandheldSettingsRun>(*this));
    return true;
}

#endif
