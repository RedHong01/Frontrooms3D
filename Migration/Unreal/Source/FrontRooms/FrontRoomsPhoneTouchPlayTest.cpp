#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneVisuals.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using frontrooms::migration::phoneTouch::Point;

    class FPhoneViewportTouchRun final : public IAutomationLatentCommand
    {
    public:
        explicit FPhoneViewportTouchRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Native phone touch timed out at step %d."), Step));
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
            if (!Phone || !Phone->IsLiveForPhone() || !Visuals)
            {
                if (FPlatformTime::Seconds() >= NextStart)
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

            switch (Step)
            {
            case 0:
                if (!Test.TestFalse(TEXT("The normal reception starts with the phone away"), Phone->IsRaised())) return true;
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
            default:
                if (Phone->GetLift() > 0.f) return false;
                Test.TestFalse(TEXT("Lifting an already committed finger does not recall the phone again"), Phone->IsRaised());
                Test.AddInfo(TEXT("Real viewport touch ran both directions, focus cancellation, TAB interruption and edge commit."));
                return true;
            }
            ++Step;
            return false;
        }

    private:
        int32 HandoffFrames = 0;
        float FingerDownSeconds = 0.f, InwardAge = 0.f;

        static void Key(APlayerController& Player, UGameViewportClient& Viewport, FKey Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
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
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhoneViewportTouchRun>(*this));
    return true;
}
#endif
