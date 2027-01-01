#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsLandingTranscript.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/App.h"

namespace
{
    namespace transcript = frontrooms::migration::landingTranscript;

    class FLandingTouchTranscriptRun final : public IAutomationLatentCommand
    {
    public:
        FLandingTouchTranscriptRun(FAutomationTestBase& InTest, IConsoleVariable& InTouch)
            : Test(InTest), Touch(InTouch), Previous(InTouch.GetInt()), Deadline(FPlatformTime::Seconds() + 65.)
        {
            Touch.Set(1, ECVF_SetByCode);
        }

        ~FLandingTouchTranscriptRun() { Touch.Set(Previous, ECVF_SetByCode); }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The actual touch B1 read timed out, stage %d, descent %d"),
                    Stage, int32(Arrival.GetPhase())));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport) return false;
            auto* Map = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (Mode->IsAtTitle())
            {
                if (FPlatformTime::Seconds() >= NextStart)
                {
                    Key(*Viewport, *Player, EKeys::SpaceBar, IE_Pressed);
                    Key(*Viewport, *Player, EKeys::SpaceBar, IE_Released);
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }
            if (!Map || !Pawn || !PhoneInHand.Ready(*Map) || !Map->GetPhone()->IsActive()) return false;
            if (Stage == 0)
            {
                using FrontRoomsCampaignFloorTestAccess::EProgress;
                const auto State = Arrival.Update(Test, *Map, *Pawn, *Player, *Viewport);
                if (State != EProgress::Arrived) return State == EProgress::Failed;
                if (!Locate(*Map, *Pawn, *Player)) return false;
                ++Stage;
                return false;
            }
            const auto Display = FrontRoomsTouchDisplay::Query(FVector2D(Viewport->Viewport->GetSizeXY()));
            const auto& Safe = Display.Insets;
            const transcript::Point Frame{float(Display.Points.X), float(Display.Points.Y)};
            const transcript::Layout Controls({Frame, {Safe.Left, Safe.Bottom, Frame.x - Safe.Right, Frame.y - Safe.Top}},
                frontrooms::migration::touchGameplay::LayoutScale(100.f, Display.IsLarge()));
            const auto Layout = FrontRoomsLandingTranscript::Layout(Display, Controls);
            const auto Tap = [&](transcript::Point At)
            {
                const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch1);
                const auto Pixel = Display.ToPixels({At.x, At.y});
                const bool bBegan = Viewport->InputTouch(Viewport->Viewport, Finger, ETouchType::Began, Pixel,
                    1.f, FPlatformTime::Cycles64());
                const bool bEnded = Viewport->InputTouch(Viewport->Viewport, Finger, ETouchType::Ended, Pixel,
                    0.f, FPlatformTime::Cycles64());
                return bBegan && bEnded;
            };
            const auto Rows = Pawn->VisibleLandingTranscript();
            const transcript::Point Sheet{Frame.x * .33f, Frame.y * .55f};
            switch (Stage)
            {
                case 1:
                    if (!Pawn->CanPressUseWithTouch()) return false;
                    if (!Test.TestTrue(TEXT("Real viewport USE opens the mounted B1 sheet"), Tap(Controls.UseCentre())))
                        return true;
                    break;
                case 2:
                    if (!World->IsPaused()) return false;
                    if (!Test.TestTrue(TEXT("Actual handheld B1 read offers TEXT off by default"),
                        Pawn->OffersLandingTranscript() && !Rows && Tap(Layout.Chip))) return true;
                    break;
                case 3:
                {
                    const FString Language = FrontRoomsPhoneText::Language();
                    if (!Test.TestTrue(TEXT("Actual TEXT chip reveals authored localized rows on the same paused read"),
                        World->IsPaused() && Rows && Rows->Language == Language && Rows->Lines.Num() >= 18)) return true;
                    const auto EHead = transcript::LineKind::Heading;
                    const auto Alarm = FrontRoomsPhoneText::Translate(TEXT("IN CASE OF ALARM"), Language);
                    if (Language == TEXT("zh-Hans") && !Test.TestEqual(TEXT("The real Chinese heading uses the shipped translation"),
                        Alarm, FString(TEXT("警报时")))) return true;
                    int32 Heads = 0, AlarmCount = 0;
                    for (const auto& Line : Rows->Lines)
                    {
                        Heads += Line.Kind == EHead;
                        AlarmCount += Line.Text == Alarm;
                    }
                    if (!Test.TestTrue(TEXT("The original local transcript has four heading runs and one alarm heading"),
                        Heads == 4 && AlarmCount == 1)) return true;
                    if (Settle += FApp::GetDeltaTime(); Settle < .62) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("landing-b1-handheld-transcript"), Map->Seed, 8)) return false;
                    HeldRows = Rows;
                    if (!Test.TestTrue(TEXT("The same mounted diagram accepts its original second touch"), Tap(Sheet))) return true;
                    break;
                }
                case 4:
                    if (!Test.TestTrue(TEXT("Full View suspends both the transcript and TEXT tap without dropping this reading"),
                        Pawn->IsLandingFullView() && !Rows && !Pawn->OffersLandingTranscript() && Tap(Sheet))) return true;
                    break;
                case 5:
                    if (!Test.TestTrue(TEXT("Returning to the mounted view restores the same localized transcript"),
                        !Pawn->IsLandingFullView() && Rows && Rows == HeldRows && Tap(Controls.InspectBackCentre()))) return true;
                    break;
                case 6:
                    if (World->IsPaused()) return false;
                    if (!Test.TestTrue(TEXT("The touch back closes the reader and clears its TEXT presentation"),
                        !Pawn->OffersLandingTranscript() && !Rows)) return true;
                    if (ResumeAt < 0.) ResumeAt = World->GetTimeSeconds();
                    if (World->GetTimeSeconds() - ResumeAt < .73) return false;
                    if (!Test.TestTrue(TEXT("Reopening uses the same world contact after the normal cooldown"), Tap(Controls.UseCentre())))
                        return true;
                    Settle = 0.;
                    break;
                case 7:
                    if (!World->IsPaused()) return false;
                    if (Settle += FApp::GetDeltaTime(); Settle < .30) return false;
                    if (!Test.TestTrue(TEXT("A new B1 read starts with its own default-off text state"),
                        Pawn->OffersLandingTranscript() && !Rows && Tap(Controls.InspectBackCentre()))) return true;
                    break;
                case 8:
                    if (World->IsPaused()) return false;
                    Test.TestTrue(TEXT("Final touch BACK restores input and removes the transcript chip and panel"),
                        !Pawn->HasLandingRead() && !Pawn->OffersLandingTranscript() && !Rows);
                    return true;
                default:
                    return true;
            }
            ++Stage;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        IConsoleVariable& Touch;
        const int32 Previous;
        const double Deadline;
        int32 Stage = 0;
        double NextStart = 0., Settle = 0., ResumeAt = -1.;
        TSharedPtr<const FFrontRoomsLandingTranscript> HeldRows;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        FrontRoomsCampaignFloorTestAccess::FFirstLowerFloor Arrival;
        FrontRoomsViewportAudit::FFrame Capture;

        static void Key(UGameViewportClient& View, APlayerController& Player, FKey Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(View.Viewport, FInputDeviceId::CreateFromInternalId(0),
                Key, Event, FPlatformTime::Cycles64()));
        }

        static bool Locate(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player)
        {
            const TInlineComponentArray<UStaticMeshComponent*> Parts(&Map);
            for (const auto* Part : Parts)
            {
                if (!Part || !Part->IsVisible() || !Part->ComponentHasTag(TEXT("FrontRooms.StairLanding.Frame"))) continue;
                const FVector At = Part->Bounds.Origin;
                for (double Distance : {113., 146., 87.})
                {
                    FVector Feet = At + Part->GetForwardVector() * Distance;
                    Feet.Z = Map.GetActorLocation().Z;
                    const auto Ground = FrontRoomsCampaignFloorTestAccess::GroundAt(Pawn, Feet);
                    if (Ground && Map.AimLandingPrint(Ground->Eye, (At - Ground->Eye).GetSafeNormal(), &Pawn))
                        return FrontRoomsCampaignFloorTestAccess::Place(Pawn, Player, *Ground, At);
                }
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingTouchTranscriptTest, "FrontRooms.Stair.Landing.TouchTranscript",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingTouchTranscriptTest::RunTest(const FString&)
{
    auto* Touch = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
    if (!TestNotNull(TEXT("The real handheld HUD input path is available"), Touch)) return false;
    ADD_LATENT_AUTOMATION_COMMAND(FLandingTouchTranscriptRun(*this, *Touch));
    return true;
}
#endif
