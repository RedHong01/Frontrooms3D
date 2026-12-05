#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsTouchHud.h"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using frontrooms::migration::PlayerGait;
    using namespace frontrooms::migration::touchGameplay;

    class FFrontRoomsTouchHudRun final : public IAutomationLatentCommand
    {
    public:
        FFrontRoomsTouchHudRun(FAutomationTestBase& InTest, IConsoleVariable& InPreview)
            : Test(InTest), Preview(InPreview), PreviousPreview(Preview.GetInt()), Deadline(FPlatformTime::Seconds() + 60.)
        {
            Preview.Set(1, ECVF_SetByCode);
        }

        ~FFrontRoomsTouchHudRun()
        {
            Preview.Set(PreviousPreview, ECVF_SetByCode);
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
                Test.AddError(FString::Printf(TEXT("Touch HUD timed out at step %d (Hud=%d Alpha=%.3f Verb=%s Owns=%d Paused=%d)."),
                    Step, Hud != nullptr, Hud ? Hud->GetHudAlpha() : 0.f,
                    Hud ? *Hud->GetUseVerb().ToString() : TEXT(""), Player && Player->UsesTouchActionPrompt(),
                    Mode && Mode->IsCampaignPaused()));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const auto Key = [&](FKey Input, EInputEvent Event, float Amount = 1.f)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, Device, Input, Event,
                    Amount, false, FPlatformTime::Cycles64()));
            };
            if (bReleaseTitle)
            {
                Key(EKeys::SpaceBar, IE_Released);
                bReleaseTitle = false;
            }
            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Gate = Runtime ? Runtime->GetReception() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Pawn || !Phone || !Gate || (Step == 0 && !Phone->IsLiveForPhone()))
            {
                if (Step == 0 && Now >= NextStart)
                {
                    Key(EKeys::SpaceBar, IE_Pressed);
                    bReleaseTitle = true;
                    NextStart = Now + .75;
                }
                return false;
            }

            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 500 || Height < 400) return false;
            const Point Frame{float(Width), float(Height)};
            const Layout TouchLayout({Frame, {0.f, 0.f, Frame.x, Frame.y}});
            const Point Stick{150.f, 150.f};
            const FTouchId MoveFinger(Device, ETouchIndex::Touch1);
            const FTouchId ButtonFinger(Device, ETouchIndex::Touch2);
            const auto Send = [&](FTouchId Id, ETouchType::Type Type, Point P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Id, Type, FVector2D(P.x, Frame.y - P.y),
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
                if (!Test.TestTrue(TEXT("A real left-side viewport touch claims the HUD and movement"),
                    Send(MoveFinger, ETouchType::Began, Stick))) return true;
                Send(MoveFinger, ETouchType::Moved, {Stick.x, Stick.y + 95.f});
                break;
            case 1:
                if (!Hud || Hud->GetPaintCount() == 0 || Hud->GetHudAlpha() < .9f || Hud->GetPaintState().liveAlpha < .9f)
                    return false;
                if (!Test.TestTrue(TEXT("The painted floating stick uses the real run input and finger origin"),
                    Pawn->GetPlayerGait() == PlayerGait::Run &&
                    FMath::IsNearlyEqual(Hud->GetPaintState().liveOrigin.x, Stick.x, .5f) &&
                    FMath::IsNearlyEqual(Hud->GetPaintState().liveOrigin.y, Stick.y, .5f))) return true;
                if (!Test.TestTrue(TEXT("The real touch pause accepts an independent finger during held run"),
                    Tap(ButtonFinger, TouchLayout.PauseCentre()) && Mode->IsCampaignPaused())) return true;
                break;
            case 2:
                if (!Test.TestTrue(TEXT("Pause removes its touch overlay and clears the held move"),
                    Mode->IsCampaignPaused() && !Hud && !Player->UsesTouchActionPrompt() &&
                    Pawn->GetPlayerMoveIntent().IsNearlyZero())) return true;
                Send(MoveFinger, ETouchType::Ended, {Stick.x, Stick.y + 95.f});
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
                break;
            case 8:
                if (!Gate->IsCloseUpOpen() || !Shows(TEXT("BACK"))) return false;
                if (!Test.TestTrue(TEXT("The shifted inspect BACK disc consumes the real viewport tap"),
                    Tap(ButtonFinger, TouchLayout.InspectBackCentre()))) return true;
                break;
            default:
                if (Gate->IsCloseUpOpen()) return false;
                if (!Test.TestTrue(TEXT("No canceled move leaks out of the inspection during the return"),
                    Pawn->GetPlayerMoveIntent().IsNearlyZero() && !Mode->IsCampaignPaused())) return true;
                if (!Phone->IsLiveForPhone() || !Hud || Hud->GetPaintCount() == 0 ||
                    Hud->GetUseVerb().ToString() == TEXT("BACK") || Hud->GetHudAlpha() < .9f) return false;
                if (!Test.TestTrue(TEXT("The returned HUD displays the resting stick without a held touch"),
                    Hud->GetPaintState().ghostAlpha > .9f && Hud->GetPaintState().liveAlpha < .01f)) return true;
                Test.AddInfo(TEXT("Verified viewport touch RUN, pause lifetime, mouse and pad prompt handoff, and real reception READ/BACK."));
                return true;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        IConsoleVariable& Preview;
        int32 PreviousPreview;
        double Deadline, NextStart = 0.;
        int32 Step = 0, HandoffFrames = 0;
        bool bReleaseTitle = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchHudPlayTest, "FrontRooms.Touch.Play.Hud",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchHudPlayTest::RunTest(const FString&)
{
    auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
    if (!TestNotNull(TEXT("Registered handheld HUD preview control"), Preview)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsTouchHudRun>(*this, *Preview));
    return true;
}

#endif
