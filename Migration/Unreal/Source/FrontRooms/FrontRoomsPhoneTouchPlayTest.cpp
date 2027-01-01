#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SWindow.h"
#include "../../../UnrealCore/FrontRoomsPhoneHints.hpp"

namespace
{
    using frontrooms::migration::phoneTouch::Point;
    namespace TouchLayout = frontrooms::migration::touchGameplay;
    namespace Hints = frontrooms::migration::phone_hints;

    class FPhoneViewportTouchRun final : public IAutomationLatentCommand
    {
    public:
        FPhoneViewportTouchRun(FAutomationTestBase& InTest, IConsoleVariable* InPreview)
            : Test(InTest), Preview(InPreview), Deadline(FPlatformTime::Seconds() + (Preview ? 60. : 45.))
        {
            if (Preview)
            {
                PreviousPreview = Preview->GetInt();
                Preview->Set(1, ECVF_SetByCode);
            }
        }

        ~FPhoneViewportTouchRun()
        {
            if (Preview) Preview->Set(PreviousPreview, ECVF_SetByCode);
        }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
                const auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
                const auto* Hud = Player ? Player->GetTouchHudForTest() : nullptr;
                Test.AddError(FString::Printf(TEXT("Native phone touch timed out at step %d (A78 teaching=%d, settings=%d, touch=%d, live=%d, pose=%d, lift=%.3f, HUD=%d, aside hit=%d alpha=%.3f)."),
                    Step, TeachingPhase, SettingsPhase, Player && Player->UsesHandsetTouchLayout(),
                    Phone && Phone->IsLiveForPhone(), Phone ? int32(Phone->GetPose()) : -1, Phone ? Phone->GetLift() : -1.f,
                    Hud != nullptr, Hud && Hud->PhoneCueChromeForTest().aside.hit,
                    Hud ? Hud->PhoneCueChromeForTest().aside.alpha : -1.f));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport || !Player->GetLocalPlayer()) return false;
            if (bReleaseTitle)
            {
                Key(*Player, *Viewport, EKeys::SpaceBar, IE_Released);
                bReleaseTitle = false;
            }
            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            APawn* Pawn = Player->GetPawn();
            auto* Visuals = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;
            if (!Phone || !PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone() || !Visuals)
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextStart)
                {
                    Key(*Player, *Viewport, EKeys::SpaceBar, IE_Pressed);
                    bReleaseTitle = true;
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }
            const auto Geometry = Visuals->QueryPhoneTouchGeometry(*Player);
            if (!Geometry) return false;
            // Let the handoff camera and the hidden handset tick before the first touch.
            if (Step == 0 && ++HandoffFrames <= 3) return false;
            const auto& G = Geometry.GetValue();
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const FTouchId Finger(Device, ETouchIndex::Touch1);
            const auto Send = [&](ETouchType::Type Type, Point P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Finger, Type, FVector2D(P.x, G.Frame.y - P.y),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };

            const auto TapDot = [&](float X, float Y)
            {
                const Point At{
                    G.Glass.left + (G.Glass.right - G.Glass.left) * X / 144.f,
                    G.Glass.top - (G.Glass.top - G.Glass.bottom) * Y / 192.f
                };
                return Send(ETouchType::Began, At) && Send(ETouchType::Ended, At);
            };
            switch (Step)
            {
            case 0:
                if (Preview && !ExpectTouchLearning(false, false)) return true;
                if (!Test.TestFalse(TEXT("The normal reception starts with the phone away"), Phone->IsRaised())) return true;
                if (Preview && !Player->UsesHandsetTouchLayout())
                {
                    // The title SPACE leaves keyboard in use. Just as in Unity, a look-zone band stroke preserves it.
                    const Point Neutral{G.Frame.x * .23f, G.Frame.y * .30f};
                    if (!Test.TestTrue(TEXT("An off-look viewport touch takes the handset HUD back from the title keyboard"),
                        Send(ETouchType::Began, Neutral) && Send(ETouchType::Ended, Neutral) && Player->UsesHandsetTouchLayout()))
                        return true;
                }
                Start = {G.Frame.x - 15.f, 120.f};
                FingerDownSeconds = World->GetRealTimeSeconds();
                if (!Test.TestTrue(TEXT("The actual game viewport captures a finger inside its right bring-back band"),
                    Send(ETouchType::Began, Start))) return true;
                break;
            case 1:
                InwardAge = World->GetRealTimeSeconds() - FingerDownSeconds;
                if (!Test.TestTrue(TEXT("A quick inward touch move starts driving instead of sending PHONE"),
                    Send(ETouchType::Moved, {Start.x - 33.f, Start.y}))) return true;
                break;
            case 2:
                if (!Test.TestTrue(FString::Printf(TEXT("The real viewport touch changes lift while rules still say away (Age=%.3f Lift=%.5f Raised=%d Held=%d Aside=%d Travel=%.1f View=%.0fx%.0f)"),
                    InwardAge, Phone->GetLift(), Phone->IsRaised(), Phone->HasHeldPhoneTouch(), Phone->UsesAsideLift(), G.Travel, G.Frame.x, G.Frame.y),
                    !Phone->IsRaised() && Phone->HasHeldPhoneTouch() && Phone->GetLift() > 0.f && Phone->GetLift() < 1.f)) return true;
                Send(ETouchType::Moved, {Start.x - 147.f, Start.y});
                Send(ETouchType::Ended, {Start.x - 147.f, Start.y});
                break;
            case 3:
                if (!Phone->IsRaised() || Phone->GetLift() < 1.f) return false;
                if (Preview)
                {
                    const auto* Hud = Player->GetTouchHudForTest();
                    if (!Hud || !Hud->PhoneCueChromeForTest().aside.hit ||
                        Hud->PhoneCueChromeForTest().aside.alpha < .5f)
                        return false;
                    if (!ExpectTouchLearning(false, false)) return true;
                }
                Start = {(G.Body.left + G.Body.right) * .5f, (G.Glass.top + G.Body.top) * .5f};
                if (!Test.TestTrue(TEXT("A touch on the real shell is eligible for a push"),
                    Send(ETouchType::Began, Start))) return true;
                break;
            case 4:
                Send(ETouchType::Moved, {Start.x + 38.f, Start.y});
                break;
            case 5:
                if (!Test.TestTrue(TEXT("A push has physical lift before it has made a gameplay decision"),
                    Phone->IsRaised() && Phone->HasHeldPhoneTouch() && Phone->GetLift() < 1.f)) return true;
                Player->FlushPressedKeys();
                Send(ETouchType::Ended, {Start.x + 38.f, Start.y});
                break;
            case 6:
                if (!Phone->IsRaised())
                {
                    Test.AddError(TEXT("Discarding a real touch via focus loss toggled the phone."));
                    return true;
                }
                if (Phone->GetLift() < 1.f) return false;
                Send(ETouchType::Began, Start);
                break;
            case 7:
                Send(ETouchType::Moved, {Start.x + 38.f, Start.y});
                break;
            case 8:
                // The original keyboard action wins while the touch is still down.
                Key(*Player, *Viewport, EKeys::Tab, IE_Pressed);
                break;
            case 9:
                Key(*Player, *Viewport, EKeys::Tab, IE_Released);
                Send(ETouchType::Ended, {Start.x + 190.f, Start.y});
                if (!Test.TestTrue(TEXT("TAB ends a live push and its later touch-up has no decision"),
                    !Phone->IsRaised() && !Phone->HasHeldPhoneTouch())) return true;
                break;
            case 10:
                if (Phone->GetLift() > 0.f) return false;
                if (Preview && TeachingPhase != 3)
                {
                    if (!CheckTeachingTap(*Player, *Phone, G, Send)) return false;
                    if (TeachingPhase != 3) return true;
                }
                Start = {G.Frame.x - 15.f, 120.f};
                Send(ETouchType::Began, Start);
                break;
            case 11:
                Send(ETouchType::Moved, {Start.x - 45.f, Start.y});
                Send(ETouchType::Moved, {Start.x - 156.f, Start.y});
                Send(ETouchType::Ended, {Start.x - 156.f, Start.y});
                break;
            case 12:
                if (!Phone->IsRaised() || Phone->GetLift() < 1.f) return false;
                if (Preview && !ExpectTouchLearning(true, false)) return true;
                Start = {(G.Body.left + G.Body.right) * .5f, (G.Glass.top + G.Body.top) * .5f};
                Send(ETouchType::Began, Start);
                break;
            case 13:
                Send(ETouchType::Moved, {G.Frame.x - 5.f, Start.y});
                break;
            case 14:
                if (!Test.TestTrue(TEXT("Crossing the original right-edge threshold commits before touch-up"),
                    !Phone->IsRaised() && !Phone->HasHeldPhoneTouch())) return true;
                Send(ETouchType::Ended, {G.Frame.x - 5.f, Start.y});
                break;
            case 15:
                if (Phone->GetLift() > 0.f) return false;
                if (!Test.TestFalse(TEXT("Lifting a committed finger leaves the phone away"), Phone->IsRaised())) return true;
                if (Preview && !ExpectTouchLearning(true, true)) return true;
                if (!FrontRoomsTouchDisplay::WantsTouchControls()) return Finish();
                Phone->SetPhoneByTap(true);
                Phone->SetHoldToRaise(false);
                // Hand the HUD back from the physical TAB used above to a real viewport finger.
                Send(ETouchType::Began, {G.Frame.x * .23f, G.Frame.y * .30f});
                Send(ETouchType::Ended, {G.Frame.x * .23f, G.Frame.y * .30f});
                break;
            case 16:
            {
                if (Preview && SettingsPhase != 5)
                {
                    if (!CheckHintSettings(*Mode, *Player, *Viewport, *Phone, G, Send)) return false;
                    if (SettingsPhase != 5) return true;
                }
                const auto* Hud = Player->GetTouchHudForTest();
                if (!Hud || !Hud->PhoneGrooveForTest()) return false;
                const auto Position = Hud->PhoneGrooveForTest().GetValue();
                const float Density = FrontRoomsTouchDisplay::Query({G.Frame.x, G.Frame.y}).PixelsPerPoint;
                Start = {float(Position.X) * Density, float(Position.Y) * Density};
                FingerDownSeconds = World->GetRealTimeSeconds();
                Send(ETouchType::Began, Start);
                break;
            }
            case 17:
                if (World->GetRealTimeSeconds() - FingerDownSeconds < .55f) return false;
                Send(ETouchType::Ended, Start);
                if (!Test.TestFalse(TEXT("A resting thumb lifting from the groove keeps the phone away"), Phone->IsRaised())) return true;
                Send(ETouchType::Began, Start);
                Send(ETouchType::Ended, Start);
                if (!Test.TestTrue(TEXT("A short tap on the painted groove recalls the phone"), Phone->IsRaised())) return true;
                break;
            case 18:
            {
                if (Phone->GetLift() < 1.f) return false;
                if (Preview && !ExpectTouchLearning(true, true)) return true;
                const Point Plastic{(G.Body.left + G.Body.right) * .5f, (G.Glass.top + G.Body.top) * .5f};
                Send(ETouchType::Began, Plastic);
                Send(ETouchType::Ended, Plastic);
                if (!Test.TestFalse(TEXT("A short tap on the raised plastic puts the phone away"), Phone->IsRaised())) return true;
                break;
            }
            case 19:
                if (Phone->GetLift() > 0.f) return false;
                Phone->SetHoldToRaise(true);
                Send(ETouchType::Began, Start);
                if (!Test.TestTrue(TEXT("HOLD mode raises on contact with the groove"), Phone->IsRaised())) return true;
                break;
            case 20:
                Send(ETouchType::Ended, Start);
                if (!Test.TestFalse(TEXT("HOLD mode releases the phone on the groove's finger-up"), Phone->IsRaised())) return true;
                Phone->SetPhoneByTap(false);
                Phone->SetHoldToRaise(false);
                break;
            case 21:
            {
                if (Phone->GetLift() > 0.f) return false;
                FFrontRoomsPhoneDocument Document;
                Document.Id = TEXT("d21-viewport-fixture");
                Document.Title = TEXT("UNDERGROUND GUIDANCE");
                Document.Body = TEXT("When the alarm sounds keep to the marked route and remain clear of both doors.");
                Phone->FilePhoneDocument(MoveTemp(Document));
                Phone->SetTextPercent(200);
                Phone->HandlePhoneInput(true, true);
                break;
            }
            case 22:
                if (Phone->GetLift() < 1.f) return false;
                if (G.Frame.x == 1280.f && G.Frame.y == 720.f &&
                    !Test.TestTrue(TEXT("LARGE uses the original 1280×720 desktop glass rectangle"),
                        G.Glass.left == 858.f && G.Glass.bottom == 288.f &&
                        G.Glass.right == 1166.f && G.Glass.top == 698.f)) return true;
                if (!Test.TestTrue(TEXT("Touch the large DOCS key above the standard soft-key band"), TapDot(120.f, 169.f)))
                    return true;
                break;
            case 23:
                if (!Test.TestTrue(TEXT("Touch the first document at its enlarged row"), TapDot(12.f, 50.f))) return true;
                break;
            case 24:
                if (!Test.TestTrue(TEXT("LARGE opens the reflowed document from real viewport touch"), Visuals->IsReaderOpen()))
                    return true;
                if (!Test.TestTrue(TEXT("Touch the large reader's BACK key"), TapDot(72.f, 169.f))) return true;
                break;
            case 25:
                if (!Test.TestFalse(TEXT("LARGE routes BACK to the document list"), Visuals->IsReaderOpen())) return true;
                Phone->SetTextPercent(100);
                Phone->HandlePhoneInput(true, true);
                break;
            default:
                if (Phone->GetLift() > 0.f) return false;
                return Finish();
            }
            ++Step;
            return false;
        }

    private:
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        int32 HandoffFrames = 0;
        int32 PreviousPreview = 0, TeachingPhase = 0, SettingsPhase = 0;
        float FingerDownSeconds = 0.f, InwardAge = 0.f;
        static constexpr TCHAR Taught[] = TEXT("FrontRooms.Touch.Taught");

        bool ExpectTouchLearning(bool Edge, bool Aside)
        {
            bool ActualEdge = false, ActualAside = false;
            GConfig->GetBool(Taught, TEXT("PhoneEdge"), ActualEdge, GGameUserSettingsIni);
            GConfig->GetBool(Taught, TEXT("PhoneAside"), ActualAside, GGameUserSettingsIni);
            return Test.TestTrue(FString::Printf(TEXT("Committed gestures leave learned flags edge=%d aside=%d"), Edge, Aside),
                ActualEdge == Edge && ActualAside == Aside);
        }

        template<typename FSend>
        bool CheckTeachingTap(AFrontRoomsCampaignController& Player, const UFrontRoomsPlayerPhoneComponent& Phone,
            const FFrontRoomsPhoneTouchGeometry& G, const FSend& Send)
        {
            if (TeachingPhase == 0)
            {
                // Return to touch after the keyboard cancelled the previous live push.
                const Point Neutral{G.Frame.x * .23f, G.Frame.y * .30f};
                Send(ETouchType::Began, Neutral);
                Send(ETouchType::Ended, Neutral);
                ++TeachingPhase;
                return false;
            }
            const auto* Hud = Player.GetTouchHudForTest();
            if (!Hud || !Hud->PhoneGrooveForTest() || Hud->GetPaintCount() == 0) return false;
            const auto& Chrome = Hud->PhoneCueChromeForTest().edge;
            if (TeachingPhase == 1)
            {
                if (Chrome.alpha < .95f || Chrome.wordAlpha > .01f) return false;
                const auto Position = *Hud->PhoneGrooveForTest();
                const float Density = FrontRoomsTouchDisplay::Query({G.Frame.x, G.Frame.y}).PixelsPerPoint;
                const Point Mark{float(Position.X) * Density, float(Position.Y) * Density};
                if (!Test.TestTrue(TEXT("The teaching-only groove consumes a real touch without raising the phone"),
                        !Phone.UsesPhoneByTap() && Send(ETouchType::Began, Mark) && Send(ETouchType::Ended, Mark) &&
                        !Phone.IsRaised()))
                    return true;
                ++TeachingPhase;
                return false;
            }
            if (Chrome.wordAlpha < .5f) return false;
            if (!ExpectTouchLearning(false, false)) return true;
            Test.AddInfo(TEXT("Tapping the teaching-only groove brought the expired PHONE label back."));
            ++TeachingPhase;
            return true;
        }

        static TSharedPtr<SCheckBox> FindPhoneHintsRow(const TSharedRef<SWidget>& Widget)
        {
            if (!Widget->GetVisibility().IsVisible() || Widget->GetRenderOpacity() < .99f) return nullptr;
            if (Widget->GetTag() == FName(TEXT("FrontRooms.Pause.PhoneHints"))) return StaticCastSharedRef<SCheckBox>(Widget);
            if (auto* Children = Widget->GetChildren())
                for (int32 Index = 0; Index < Children->Num(); ++Index)
                    if (auto Match = FindPhoneHintsRow(Children->GetChildAt(Index))) return Match;
            return nullptr;
        }

        template<typename FSend>
        bool CheckHintSettings(AFrontRoomsCampaignMode& Mode, AFrontRoomsCampaignController& Player,
            UGameViewportClient& Viewport, const UFrontRoomsPlayerPhoneComponent& Phone,
            const FFrontRoomsPhoneTouchGeometry& G, const FSend& Send)
        {
            if (SettingsPhase == 0)
            {
                const auto Display = FrontRoomsTouchDisplay::Query({G.Frame.x, G.Frame.y});
                const Point Frame{float(Display.Points.X), float(Display.Points.Y)};
                const auto& Safe = Display.Insets;
                const TouchLayout::Layout Layout({Frame, {Safe.Left, Safe.Bottom, Frame.x - Safe.Right, Frame.y - Safe.Top}},
                    TouchLayout::LayoutScale(100.f, Display.IsLarge()), PLATFORM_ANDROID ? 24.f : 0.f);
                const auto PausePoint = Layout.PauseCentre();
                const Point Pause{PausePoint.x * Display.PixelsPerPoint, PausePoint.y * Display.PixelsPerPoint};
                if (!Test.TestTrue(TEXT("A real touch opens the handset Settings"),
                        Send(ETouchType::Began, Pause) && Send(ETouchType::Ended, Pause) && Mode.IsCampaignPaused()))
                    return true;
                Mode.StepSettingsTab(Player, 2 - Mode.GetPauseTabForTest());
                ++SettingsPhase;
                return false;
            }
            if (SettingsPhase == 4)
            {
                Mode.ToggleCampaignPause(Player);
                ++SettingsPhase;
                return true; // The following native step waits for the reattached HUD.
            }
            const auto Window = Viewport.GetWindow();
            if (!Window || !FSlateApplication::IsInitialized()) return false;
            const auto Row = FindPhoneHintsRow(Window->GetContent());
            auto& Slate = FSlateApplication::Get();
            if (!Row || (!Row->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Row, EFocusCause::Navigation))) return false;
            const bool bEnable = SettingsPhase == 2;
            if (!Test.TestTrue(TEXT("The actual PHONE HINTS row presents the expected current value"), Row->IsChecked() != bEnable))
                return true;
            const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
            Slate.ProcessKeyDownEvent(Accept);
            Slate.ProcessKeyUpEvent(Accept);

            int32 Keys = -1, Pad = -1;
            GConfig->GetInt(Taught, TEXT("PhoneKeys"), Keys, GGameUserSettingsIni);
            GConfig->GetInt(Taught, TEXT("PhonePad"), Pad, GGameUserSettingsIni);
            const int32 Expected = bEnable ? 0 : Hints::AllBits;
            if (!Test.TestTrue(TEXT("The modal toggle changes both hardware modes without changing PHONE BY TAP"),
                    Row->IsChecked() == bEnable && Keys == Expected && Pad == Expected && Phone.UsesPhoneByTap()) ||
                !ExpectTouchLearning(!bEnable, !bEnable))
                return true;
            ++SettingsPhase;
            return false;
        }

        bool Finish()
        {
            Test.AddInfo(TEXT("Real viewport touch ran both directions, focus cancellation, TAB interruption and edge commit."));
            if (FrontRoomsTouchDisplay::WantsTouchControls())
                Test.AddInfo(TEXT("Painted phone groove passed short tap, thumb rest, plastic dismissal and HOLD. The expanded D21 document opened and closed by touch."));
            return true;
        }

        static void Key(APlayerController& Player, UGameViewportClient& Viewport, FKey Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        IConsoleVariable* Preview = nullptr;
        double Deadline = 0., NextStart = 0.;
        int32 Step = 0;
        bool bReleaseTitle = false;
        Point Start;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneTouchPlayTest, "FrontRooms.Phone.Play.Touch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneTouchPlayTest::RunTest(const FString&)
{
    IConsoleVariable* Preview = nullptr;
    if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestA78TouchCues")))
    {
        // The modal deliberately writes its real preferences. Do not teach or reset a player's actual profile.
        const FConfigBranch* Branch = GConfig ? GConfig->FindBranch(FName(*GGameUserSettingsIni), GGameUserSettingsIni) : nullptr;
        const FString SettingsPath = Branch ? FPaths::ConvertRelativePathToFull(Branch->IniPath) : FString();
        const FString File = FPaths::GetCleanFilename(SettingsPath);
        if (!Branch || !FPaths::IsUnderDirectory(SettingsPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir())) ||
            !File.StartsWith(TEXT("FrontRoomsA78-")) || !File.EndsWith(TEXT(".ini")))
        {
            AddError(TEXT("A78 proof needs a fresh -GameUserSettingsINI=<scratch>/FrontRoomsA78-<id>.ini"));
            return false;
        }
        Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
        if (!Preview)
        {
            AddError(TEXT("A78 proof needs the handset HUD preview console variable."));
            return false;
        }
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhoneViewportTouchRun>(*this, Preview));
    return true;
}
#endif
