#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsTouchHud.h"
#include "FrontRoomsTouchDisplay.h"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Framework/Application/SlateApplication.h"
#include "UnrealClient.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    using frontrooms::migration::PlayerGait;
    using FHaptics = UFrontRoomsMobileHapticsSubsystem;
    using namespace frontrooms::migration::touchGameplay;

    class FFrontRoomsTouchHudRun final : public IAutomationLatentCommand
    {
    public:
        FFrontRoomsTouchHudRun(FAutomationTestBase& InTest, IConsoleVariable& InPreview, IConsoleVariable& InHapticsPreview)
            : Test(InTest), Preview(InPreview), HapticsPreview(InHapticsPreview), PreviousPreview(Preview.GetInt()),
              PreviousHapticsPreview(HapticsPreview.GetInt()),
              bRequireWarmSlot(FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestRequireWarmSlot"))),
              Deadline(FPlatformTime::Seconds() + (bRequireWarmSlot ? 130. : 60.))
        {
            Preview.Set(1, ECVF_SetByCode);
            HapticsPreview.Set(1, ECVF_SetByCode);
        }

        ~FFrontRoomsTouchHudRun()
        {
            if (Feedback.IsValid()) Feedback->OnPulse.Remove(PulseListener);
            Preview.Set(PreviousPreview, ECVF_SetByCode);
            HapticsPreview.Set(PreviousHapticsPreview, ECVF_SetByCode);
        }

        static TSharedPtr<SWidget> FindTaggedWidget(const TSharedRef<SWidget>& Widget, FName Tag)
        {
            if (!Widget->GetVisibility().IsVisible() || Widget->GetRenderOpacity() < .99f) return nullptr;
            if (Widget->GetTag() == Tag) return Widget;
            if (FChildren* Children = Widget->GetChildren())
                for (int32 Index = 0; Index < Children->Num(); ++Index)
                    if (auto Match = FindTaggedWidget(Children->GetChildAt(Index), Tag)) return Match;
            return nullptr;
        }

        enum class EMenuResult : uint8 { Wait, Complete, Failed };

        static void ConfirmMenuChoice(FSlateApplication& Slate)
        {
            const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
            Slate.ProcessKeyDownEvent(Enter);
            Slate.ProcessKeyUpEvent(Enter);
        }

#if PLATFORM_WINDOWS
        EMenuResult CheckGraphicsFocus(AFrontRoomsCampaignController& Player, AFrontRoomsCampaignMode& Mode,
            UGameViewportClient& Viewport)
        {
            if (GraphicsStep == 0 && Mode.GetPauseTabForTest() != 0)
            {
                Mode.StepSettingsTab(Player, -Mode.GetPauseTabForTest());
                return EMenuResult::Wait;
            }
            const auto Window = Viewport.GetWindow();
            if (!Window) return EMenuResult::Wait;
            const auto Scrolling = FindTaggedWidget(Window->GetContent(), TEXT("FrontRooms.Pause.SettingsScroll"));
            const auto Reset = Scrolling ? FindTaggedWidget(Scrolling.ToSharedRef(), TEXT("FrontRooms.Graphics.Reset")) : nullptr;
            if (!Reset || Scrolling->GetCachedGeometry().GetLocalSize().Y < 10.f) return EMenuResult::Wait;
            const auto Scroll = StaticCastSharedPtr<SScrollBox>(Scrolling);
            if (GraphicsStep == 0)
            {
                if (!FSlateApplication::Get().SetUserFocus(0, Reset, EFocusCause::Navigation))
                    return EMenuResult::Wait;
                ++GraphicsStep;
                return EMenuResult::Wait;
            }
            if (GraphicsStep == 1)
            {
                const auto View = Viewport.GetGameViewportWidget();
                if (!View) return EMenuResult::Wait;
                const FSlateRect Button = Reset->GetCachedGeometry().GetLayoutBoundingRect();
                const FSlateRect Area = Scroll->GetCachedGeometry().GetLayoutBoundingRect();
                const FSlateRect Screen = View->GetCachedGeometry().GetLayoutBoundingRect();
                if (!Test.TestTrue(TEXT("The compact graphics page has overflow inside the actual viewport"),
                    Scroll->GetScrollOffsetOfEnd() > 1.f && Area.Top >= Screen.Top - 1.f && Area.Bottom <= Screen.Bottom + 1.f))
                    return EMenuResult::Failed;
                if (Button.Top < Area.Top - 1.f || Button.Bottom > Area.Bottom + 1.f)
                    return EMenuResult::Wait;
                if (!Test.TestTrue(TEXT("The actual graphics page scrolls its last control into the constrained viewport"),
                    Reset->HasUserFocus(0).IsSet() && Scroll->GetScrollOffset() > 0.f))
                    return EMenuResult::Failed;
                Test.AddInfo(FString::Printf(TEXT("Keyboard focus revealed the real graphics reset at scroll %.1f of %.1f"),
                    Scroll->GetScrollOffset(), Scroll->GetScrollOffsetOfEnd()));
                ++GraphicsStep;
                if (OriginalTab != 0) Mode.StepSettingsTab(Player, OriginalTab);
            }
            return EMenuResult::Complete;
        }
#endif

        EMenuResult CheckCameraMotion(AFrontRoomsCampaignController& Player, AFrontRoomsCampaignMode& Mode,
            UGameViewportClient& Viewport)
        {
            if (MotionStep == 0)
            {
                Mode.StepSettingsTab(Player, 1 - OriginalTab);
                ++MotionStep;
                return EMenuResult::Wait;
            }

            constexpr int32 Stops[] = {50, 0, 100};
            if (MotionStep <= UE_ARRAY_COUNT(Stops))
            {
                const auto Window = Viewport.GetWindow();
                if (!Window) return EMenuResult::Wait;
                const auto Target = FindTaggedWidget(Window.ToSharedRef(), TEXT("FrontRooms.Motion.Slider"));
                auto& Slate = FSlateApplication::Get();
                if (!Target || (GFrameCounter < MotionReadyFrame) ||
                    (!Target->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Target, EFocusCause::Navigation)))
                    return EMenuResult::Wait;
                const auto Slider = StaticCastSharedPtr<SSlider>(Target);
                if (!bMotionCaptured)
                {
                    ConfirmMenuChoice(Slate);
                    bMotionCaptured = true;
                }
                const int32 Percent = Stops[MotionStep - 1];
                const int32 Displayed = FMath::RoundToInt(Slider->GetValue() * 100.f);
                if (Displayed != Percent)
                {
                    const FKeyEvent Direction(Displayed > Percent ? EKeys::Left : EKeys::Right, FModifierKeysState(), 0, false, 0, 0);
                    Slate.ProcessKeyDownEvent(Direction);
                    Slate.ProcessKeyUpEvent(Direction);
                    MotionReadyFrame = GFrameCounter + 2;
                    return EMenuResult::Wait;
                }

                const auto* Value = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
                int32 Stored = -1;
                if (!Test.TestTrue(FString::Printf(TEXT("The handheld slider at %d changes active motion and the saved preference"), Percent),
                    Value && FMath::IsNearlyEqual(Value->GetFloat(), Percent * .01f) && GConfig &&
                    GConfig->GetInt(TEXT("FrontRooms.Comfort"), TEXT("CameraMotion"), Stored, GGameUserSettingsIni) && Stored == Percent))
                    return EMenuResult::Failed;
                ++MotionStep;
                if (MotionStep <= UE_ARRAY_COUNT(Stops)) return EMenuResult::Wait;
                ConfirmMenuChoice(Slate);
                Mode.StepSettingsTab(Player, OriginalTab - 1);
                if (!Test.TestEqual(TEXT("Comfort returns to the original settings tab"), Mode.GetPauseTabForTest(), OriginalTab))
                    return EMenuResult::Failed;
            }
            return EMenuResult::Complete;
        }

        EMenuResult CheckLanguageMenu(AFrontRoomsCampaignController& Player, AFrontRoomsCampaignMode& Mode,
            UGameViewportClient& Viewport)
        {
            if (LanguageStep == 0)
            {
                Mode.StepSettingsTab(Player, 3 - OriginalTab);
                ++LanguageStep;
                return EMenuResult::Wait;
            }

            const auto Window = Viewport.GetWindow();
            if (!Window) return EMenuResult::Wait;
            auto Find = [&Window](FName Tag) { return FindTaggedWidget(Window.ToSharedRef(), Tag); };
            const auto Area = Find(TEXT("FrontRooms.Language.Menu"));
            if (!Area) return EMenuResult::Wait;
            if (LanguageStep == 1)
            {
                StaticCastSharedPtr<SExpandableArea>(Area)->SetExpanded(true);
                ++LanguageStep;
                return EMenuResult::Wait;
            }

            auto& Slate = FSlateApplication::Get();
            const auto Focus = [&Find, &Slate](const TCHAR* Code)
            {
                const auto Target = Find(FName(*FString::Printf(TEXT("FrontRooms.Language.Grid.%s"), Code)));
                return Target && Slate.SetKeyboardFocus(Target, EFocusCause::Navigation);
            };

            if (LanguageStep == 2)
            {
                if (!Focus(TEXT("ja"))) return EMenuResult::Wait;
                ++LanguageStep;
                return EMenuResult::Wait;
            }
            if (LanguageStep == 3)
            {
                const auto Japanese = Find(TEXT("FrontRooms.Language.Grid.ja"));
                if (!Japanese || !Japanese->HasKeyboardFocus()) return EMenuResult::Wait;
                if (!Test.TestTrue(TEXT("The handheld grid shows the actual Japanese choice without changing language on focus"),
                    FrontRoomsPhoneText::Language() == TEXT("en")))
                    return EMenuResult::Failed;
                FString FramePath;
                if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsLanguageScreenshot="), FramePath))
                    FScreenshotRequest::RequestScreenshot(FramePath, true, false);
                ++LanguageStep;
                return EMenuResult::Wait;
            }
            if (LanguageStep == 4)
            {
                ConfirmMenuChoice(Slate);
                if (!Test.TestTrue(TEXT("Enter selects the focused charm through Slate"), FrontRoomsPhoneText::Language() == TEXT("ja")))
                    return EMenuResult::Failed;
                ++LanguageStep;
                return EMenuResult::Wait;
            }
            if (LanguageStep == 5)
            {
                if (!Focus(TEXT("en"))) return EMenuResult::Wait;
                ConfirmMenuChoice(Slate);
                if (!Test.TestTrue(TEXT("The native picker can restore English"), FrontRoomsPhoneText::Language() == TEXT("en")))
                    return EMenuResult::Failed;
                Mode.StepSettingsTab(Player, OriginalTab - 3);
                ++LanguageStep;
            }
            return Mode.GetPauseTabForTest() == OriginalTab ? EMenuResult::Complete : EMenuResult::Wait;
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            if (Now > Deadline)
            {
                const auto* Hud = Player ? Player->GetTouchHudForTest() : nullptr;
                Test.AddError(FString::Printf(TEXT("Touch HUD timed out at step %d (Hud=%d Alpha=%.3f Verb=%s Owns=%d Paused=%d LanguageStep=%d)."),
                    Step, Hud != nullptr, Hud ? Hud->GetHudAlpha() : 0.f,
                    Hud ? *Hud->GetUseVerb().ToString() : TEXT(""), Player && Player->UsesTouchActionPrompt(),
                    Mode && Mode->IsCampaignPaused(), LanguageStep));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            if (!Feedback.IsValid())
            {
                Feedback = World->GetSubsystem<FHaptics>();
                if (!Test.TestTrue(TEXT("The playable world has a haptic timeline"), Feedback.IsValid())) return true;
                PulseListener = Feedback->OnPulse.AddLambda([this, World](FHaptics::FChannel Channel, FHaptics::FStyle Style, float Strength)
                {
                    Pulses.Add({Channel, Style, Strength, World->GetRealTimeSeconds(), World->IsPaused()});
                });
            }
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const auto Key = [&](FKey Input, EInputEvent Event, float Amount = 1.f)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, Device, Input, Event,
                    Amount, false, FPlatformTime::Cycles64()));
            };
            const FTouchId TitleFinger(Device, ETouchIndex::Touch3);
            const auto TouchTitle = [&](ETouchType::Type Type)
            {
                return Viewport->InputTouch(Viewport->Viewport, TitleFinger, Type, FVector2D(210., 200.),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            if (bReleaseTitle)
            {
                if (!Test.TestTrue(TEXT("A new title touch is held until release"), Mode->IsAtTitle())) return true;
                if (!Test.TestTrue(TEXT("A real touch release is consumed at the title"), TouchTitle(ETouchType::Ended))) return true;
                bReleaseTitle = false;
            }
            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Gate = Runtime ? Runtime->GetReception() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Pawn || !Phone || !Gate || (Step == 0 && (!PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone())))
            {
                if (Step == 0 && Mode->IsAtTitle() && Now >= NextStart)
                {
                    if (bRequireWarmSlot)
                    {
                        TActorIterator<AFrontRoomsTitleCamera> Title(World);
                        if (!Title || !Title->ShouldShowStartPrompt() || Title->GetCurtainOpacity() > 0.f) return false;
                        for (TActorIterator<AFrontRoomsProceduralWorld> Candidate(World); Candidate; ++Candidate)
                            if (Candidate->ActorHasTag(TEXT("FrontRooms.TitleWarmLamps"))) WarmSlot = *Candidate;
                        if (!Test.TestTrue(TEXT("The visible title holds 25 parked opening chunks before the prompt"),
                            WarmSlot.IsValid() && WarmSlot->GetLoadedChunkCount() == 25)) return true;
                    }
                    if (!Test.TestTrue(TEXT("The title accepts a new viewport touch"), TouchTitle(ETouchType::Began))) return true;
                    bReleaseTitle = true;
                    NextStart = Now + .75;
                }
                return false;
            }

            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 500 || Height < 400) return false;
            const auto Display = FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
            const Point Frame{float(Display.Points.X), float(Display.Points.Y)};
            const auto& Inset = Display.Insets;
            const Layout TouchLayout({Frame, {Inset.Left, Inset.Bottom, Frame.x - Inset.Right, Frame.y - Inset.Top}},
                LayoutScale(100.f, Display.IsLarge()));
            const Point Stick{150.f, 150.f};
            const Point HeldRun{Stick.x, Stick.y + TouchLayout.RunLineRadius() + 11.f};
            const FTouchId MoveFinger(Device, ETouchIndex::Touch1);
            const FTouchId ButtonFinger(Device, ETouchIndex::Touch2);
            const auto Send = [&](FTouchId Id, ETouchType::Type Type, Point P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Id, Type, Display.ToPixels({P.x, P.y}),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            const auto Tap = [&](FTouchId Id, Point At)
            {
                const bool bHandled = Send(Id, ETouchType::Began, At);
                Send(Id, ETouchType::Ended, At);
                return bHandled;
            };
            const auto* Hud = Player->GetTouchHudForTest();
            const auto Shows = [&](const TCHAR* Verb)
            {
                return Hud && Hud->GetHudAlpha() > .9f && Hud->GetPaintState().useAlpha > .1f &&
                    Player->UsesTouchActionPrompt() && Hud->GetUseVerb().ToString() == Verb;
            };
            const auto PhysicalPrompt = [&]
            {
                return Hud && Hud->GetHudAlpha() <= .01f && !Player->UsesTouchActionPrompt() && !Gate->GetPrompt().IsEmpty();
            };

            switch (Step)
            {
            case 0:
                if (!Hud || ++HandoffFrames <= 4) return false;
                if (bRequireWarmSlot && !Test.TestTrue(TEXT("The same prepared world becomes the actual player world"),
                    WarmSlot.Get() == Runtime && !Runtime->ActorHasTag(TEXT("FrontRooms.TitleWarmLamps")))) return true;
                if (!Test.TestTrue(TEXT("A real left-side viewport touch claims the HUD and movement"),
                    Send(MoveFinger, ETouchType::Began, Stick))) return true;
                Send(MoveFinger, ETouchType::Moved, HeldRun);
                break;
            case 1:
                if (!Hud || Hud->GetPaintCount() == 0 || Hud->GetHudAlpha() < .9f || Hud->GetPaintState().liveAlpha < .9f)
                    return false;
                if (!Test.TestTrue(TEXT("The painted floating stick uses the real run input and finger origin"),
                    Pawn->GetPlayerGait() == PlayerGait::Run &&
                    FMath::IsNearlyEqual(Hud->GetPaintState().liveOrigin.x, Stick.x, .5f) &&
                    FMath::IsNearlyEqual(Hud->GetPaintState().liveOrigin.y, Stick.y, .5f))) return true;
                if (!Test.TestTrue(TEXT("A real drag across the run threshold produces the original rigid click"),
                    HasPulse(FHaptics::FChannel::Controls, FHaptics::FStyle::Rigid, .8f))) return true;
                if (!Test.TestTrue(TEXT("The real touch pause accepts an independent finger during held run"),
                    Tap(ButtonFinger, TouchLayout.PauseCentre()) && Mode->IsCampaignPaused())) return true;
                RattleAt = World->GetRealTimeSeconds();
                Feedback->Play(FHaptics::FMoment::DoorRattle, 0.f);
                break;
            case 2:
                if (World->GetRealTimeSeconds() - RattleAt < .20f) return false;
                {
                    TArray<double> Rattle;
                    for (const FPulse& Pulse : Pulses)
                        if (Pulse.bPaused && Pulse.Channel == FHaptics::FChannel::Gameplay && Pulse.Style == FHaptics::FStyle::Rigid)
                            Rattle.Add(Pulse.At - RattleAt);
                    if (!Test.TestTrue(TEXT("Both original locked-door beats play on the unscaled clock while the world is paused"),
                        Rattle.Num() == 2 && Rattle[0] >= .049f && Rattle[0] < .14f &&
                        Rattle[1] >= .159f && Rattle[1] < .25f)) return true;
                }
                if (!Test.TestTrue(TEXT("Pause removes its touch overlay and clears the held move"),
                    Mode->IsCampaignPaused() && !Hud && !Player->UsesTouchActionPrompt() &&
                    Pawn->GetPlayerMoveIntent().IsNearlyZero())) return true;
                if (TabCheck == 0)
                {
                    OriginalTab = Mode->GetPauseTabForTest();
                    Key(EKeys::E, IE_Pressed);
                    Key(EKeys::E, IE_Released);
                    ++TabCheck;
                    return false;
                }
                if (TabCheck == 1)
                {
                    if (Mode->GetPauseTabForTest() != (OriginalTab + 1) % 4) return false;
                    Key(EKeys::Q, IE_Pressed);
                    Key(EKeys::Q, IE_Released);
                    ++TabCheck;
                    return false;
                }
#if PLATFORM_WINDOWS
                if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestGraphicsFocus")))
                {
                    const EMenuResult Result = CheckGraphicsFocus(*Player, *Mode, *Viewport);
                    if (Result != EMenuResult::Complete) return Result == EMenuResult::Failed;
                }
#endif
                if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestCameraMotion")))
                {
                    const EMenuResult Result = CheckCameraMotion(*Player, *Mode, *Viewport);
                    if (Result != EMenuResult::Complete) return Result == EMenuResult::Failed;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestLanguagePause")))
                {
                    const EMenuResult Result = CheckLanguageMenu(*Player, *Mode, *Viewport);
                    if (Result != EMenuResult::Complete) return Result == EMenuResult::Failed;
                }
                if (Mode->GetPauseTabForTest() != OriginalTab) return false;
                Send(MoveFinger, ETouchType::Ended, HeldRun);
                Mode->ToggleCampaignPause(*Player);
                break;
            case 3:
            {
                if (!Hud || Mode->IsCampaignPaused()) return false;
                if (!Test.TestTrue(TEXT("Resuming keeps the canceled touch released"), Pawn->GetPlayerGait() == PlayerGait::Still &&
                    Pawn->GetPlayerMoveIntent().IsNearlyZero())) return true;
                const auto* Station = Runtime->GetOpeningStation();
                const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
                if (!Test.TestTrue(TEXT("The actual reception plan is available"),
                    Station && Station->PlacardTarget.IsValid() && Camera)) return true;
                const FVector Target = Station->PlacardTarget->Bounds.Origin;
                const FVector Eye = Target + Station->PlacardPose.GetRotation().GetForwardVector() * 140.;
                Pawn->SetActorLocation(Eye - (Camera->GetComponentLocation() - Pawn->GetActorLocation()),
                    false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation((Target - Eye).Rotation());
                Key(EKeys::LeftMouseButton, IE_Pressed);
                Key(EKeys::LeftMouseButton, IE_Released);
                break;
            }
            case 4:
                if (!PhysicalPrompt()) return false;
                if (!Tap(MoveFinger, Stick)) return false;
                break;
            case 5:
                if (!Shows(TEXT("READ"))) return false;
                if (!Test.TestTrue(TEXT("The original desktop key caption remains available during touch prompt takeover"),
                    Gate->GetPrompt().ToString().StartsWith(TEXT("E ")))) return true;
                Key(EKeys::Gamepad_RightTriggerAxis, IE_Axis, .55f);
                Key(EKeys::Gamepad_RightTriggerAxis, IE_Axis, 0.f);
                break;
            case 6:
                if (!PhysicalPrompt()) return false;
                if (!Tap(MoveFinger, Stick)) return false;
                break;
            case 7:
                if (!Shows(TEXT("READ"))) return false;
                if (!Test.TestTrue(TEXT("The real USE disc opens the same reception plan"), Tap(ButtonFinger, TouchLayout.UseCentre())))
                    return true;
                if (!Test.TestTrue(TEXT("USE and the real plan opening emit distinct controls and gameplay pulses"),
                    HasPulse(FHaptics::FChannel::Controls, FHaptics::FStyle::Rigid, .55f) &&
                    HasPulse(FHaptics::FChannel::Gameplay, FHaptics::FStyle::Light, .45f))) return true;
                ReadAt = World->GetRealTimeSeconds();
                break;
            case 8:
                if (!Gate->IsCloseUpOpen() || !Shows(TEXT("BACK")) || World->GetRealTimeSeconds() - ReadAt < .05f) return false;
                if (!Test.TestTrue(TEXT("The shifted inspect BACK disc consumes the real viewport tap"),
                    Tap(ButtonFinger, TouchLayout.InspectBackCentre()))) return true;
                if (!Test.TestTrue(TEXT("BACK emits its own control click after the per-channel merge interval"),
                    HasPulse(FHaptics::FChannel::Controls, FHaptics::FStyle::Rigid, .55f, ReadAt + .03f))) return true;
                break;
            default:
                if (Gate->IsCloseUpOpen()) return false;
                if (!Test.TestTrue(TEXT("No canceled move leaks out of the inspection during the return"),
                    Pawn->GetPlayerMoveIntent().IsNearlyZero() && !Mode->IsCampaignPaused())) return true;
                if (!Phone->IsLiveForPhone() || !Hud || Hud->GetPaintCount() == 0 ||
                    Hud->GetUseVerb().ToString() == TEXT("BACK") || Hud->GetHudAlpha() < .9f) return false;
                if (!Test.TestTrue(TEXT("The returned HUD displays the resting stick without a held touch"),
                    Hud->GetPaintState().ghostAlpha > .9f && Hud->GetPaintState().liveAlpha < .01f)) return true;
                const auto PaintedFrame = Hud->FrameSizeForTest();
                if (!Test.TestTrue(TEXT("The drawn HUD and real touches use the same viewport point extent"),
                    PaintedFrame.Equals({Width / double(Display.PixelsPerPoint), Height / double(Display.PixelsPerPoint)}, .01))) return true;
                Test.AddInfo(FString::Printf(TEXT("Verified real touch-only title start, RUN, pause, prompt handoff, reception READ/BACK and haptics at %.3f px/point, %.1fx%.1f points."),
                    Display.PixelsPerPoint, Display.Points.X, Display.Points.Y));
                return true;
            }
            ++Step;
            return false;
        }

    private:
        struct FPulse
        {
            FHaptics::FChannel Channel;
            FHaptics::FStyle Style;
            float Strength;
            double At;
            bool bPaused;
        };

        bool HasPulse(FHaptics::FChannel Channel, FHaptics::FStyle Style, float Strength, double After = -1.) const
        {
            return Pulses.ContainsByPredicate([=](const FPulse& Pulse)
            {
                return Pulse.Channel == Channel && Pulse.Style == Style && Pulse.At > After &&
                    FMath::IsNearlyEqual(Pulse.Strength, Strength);
            });
        }

        FAutomationTestBase& Test;
        IConsoleVariable& Preview;
        IConsoleVariable& HapticsPreview;
        int32 PreviousPreview, PreviousHapticsPreview;
        TWeakObjectPtr<FHaptics> Feedback;
        FDelegateHandle PulseListener;
        TArray<FPulse> Pulses;
        double RattleAt = 0., ReadAt = 0.;
        const bool bRequireWarmSlot;
        TWeakObjectPtr<AFrontRoomsProceduralWorld> WarmSlot;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        double Deadline, NextStart = 0.;
        int32 Step = 0, HandoffFrames = 0, TabCheck = 0, OriginalTab = 0, LanguageStep = 0;
#if PLATFORM_WINDOWS
        int32 GraphicsStep = 0;
#endif
        int32 MotionStep = 0;
        uint64 MotionReadyFrame = 0;
        bool bMotionCaptured = false;
        bool bReleaseTitle = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchHudPlayTest, "FrontRooms.Touch.Play.Hud",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchHudPlayTest::RunTest(const FString&)
{
    auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
    auto* HapticsPreview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HapticsPreview"));
    if (!TestNotNull(TEXT("Registered handheld HUD preview control"), Preview) ||
        !TestNotNull(TEXT("Registered handheld haptics preview control"), HapticsPreview)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsTouchHudRun>(*this, *Preview, *HapticsPreview));
    return true;
}

#endif
