#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Look = frontrooms::migration::run_recede::look_back;

    class FLookBackPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FLookBackPlay(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Mechanism=Mode?Mode->GetMechanism():nullptr;
            const auto* State=Mechanism?Mechanism->GetLookBack():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 Look Back viewport did not complete step %d."),Step));
                return true;
            }
            if (!Pawn || !Mechanism || !Viewport->Viewport) return false;
            if (!Test.TestNotNull(TEXT("The client was started with RunTreatment=4"),State)) return true;
            const auto PutWalker=[&](double X,double ViewYaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(X,0.,90.),false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(0.,ViewYaw,0.));
            };
            const auto Press=[&](FKey Key)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
            };
            switch (Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("The source head starts at 27m with all 17 authored render bricks and a reachable short exit"),
                    !Mechanism->GetMotion() && Mechanism->LookBackBrickCount()==17 && State->HeadLine()==27.f &&
                    State->DoorReachable() && Mode->IsShortRoomVisible() && Mode->GetShortRoomLightLevel()==0.f &&
                    Mechanism->CountLookBackMagnets(27.f)==2 && Mechanism->CountLookBackMagnets(30.f)==0 &&
                    Mechanism->CountLookBackMagnets(33.f)==0 && !Mechanism->IsLookBackGhostVisible(27))) return true;
                PutWalker(1450.,0.);
                ++Step;
                return false;
            case 1:
                if (Mechanism->GetLookBackClock()<.20f) return false;
                if (!Test.TestTrue(TEXT("Walking through FD1 while facing ahead does not move the end"),
                    State->HeadLine()==27.f && State->Steps()==0)) return true;
                Player->SetControlRotation(FRotator(0.,180.,0.));
                ++Step;
                return false;
            case 2:
                if (State->Steps()==0) return false;
                if (!Test.TestTrue(TEXT("The actual rear-facing game camera lets the head leave two cells and wait with the door held shut"),
                    State->HeadLine()==33.f && State->TailState()==Look::TailPhase::Hanging && !State->DoorReachable() &&
                    Mechanism->IsLookBackGhostVisible(27) && Mechanism->CountLookBackMagnets(27.f)==2 &&
                    Mechanism->CountLookBackMagnets(30.f)==0 && Mechanism->CountLookBackMagnets(33.f)==2)) return true;
                Player->SetControlRotation(FRotator::ZeroRotator);
                ++Step;
                return false;
            case 3:
                if (State->TailState()==Look::TailPhase::Hanging) return false;
                if (!Test.TestTrue(TEXT("Returning to the head starts settling, still holding the door shut"),
                    State->TailState()==Look::TailPhase::Settling && State->HeadMoving() && !State->DoorReachable())) return true;
                ++Step;
                return false;
            case 4:
                if (!State->DoorReachable()) return false;
                if (!Test.TestTrue(TEXT("The actual short door becomes reachable at the final block, while the knock is still running"),
                    !State->HeadMoving() && State->TailState()==Look::TailPhase::Settling &&
                    State->TailClock()>=State->Geometry().LastLand())) return true;
                PutWalker(3160.,0.);
                ++Step;
                return false;
            case 5:
                Press(EKeys::E);
                ++Step;
                return false;
            case 6:
                if (Mode->GetShortRoomLightLevel()<.95f) return false;
                if (!Test.TestTrue(TEXT("The native E push opens the short goal, lights the moving room and keeps its rear wall solid"),
                    State->HeadLine()==33.f && Mode->IsShortRoomVisible() &&
                    !World->LineTraceTestByChannel({3250.,0.,145.},{3420.,0.,145.},ECC_Pawn) &&
                    World->LineTraceTestByChannel({3550.,0.,145.},{3630.,0.,145.},ECC_Pawn))) return true;
                Press(EKeys::T);
                ++Step;
                return false;
            case 7:
                if (Mechanism->GetLookBackAlarm().Current()!=Look::Phase::Resetting) return false;
                if (!Test.TestTrue(TEXT("T starts the re-strike with the moved head, the old ghost and the open room retained"),
                    State->HeadLine()==33.f && Mechanism->IsLookBackGhostVisible(27) && Mode->GetShortRoomLightLevel()>.95f)) return true;
                ++Step;
                return false;
            case 8:
                if (Mechanism->GetLookBackAlarm().Current()!=Look::Phase::Armed) return false;
                RearmedAt=FPlatformTime::Seconds();
                ++Step;
                return false;
            case 9:
                if (FPlatformTime::Seconds()-RearmedAt<.20) return false;
                if (!Test.TestTrue(TEXT("Re-armed without instant retrip while already past FD1; the head and record stay put"),
                    Mechanism->GetLookBackAlarm().Current()==Look::Phase::Armed && State->HeadLine()==33.f &&
                    Mechanism->IsLookBackGhostVisible(27) && Pawn->GetActorLocation().X>2700.)) return true;
                Press(EKeys::T);
                ++Step;
                return false;
            case 10:
                if (Mechanism->GetLookBackAlarm().Current()!=Look::Phase::Tripped) return false;
                Press(EKeys::Y);
                ++Step;
                return false;
            default:
                if (Mechanism->GetLookBackAlarm().Current()!=Look::Phase::Armed || State->HeadLine()!=27.f) return false;
                Test.TestTrue(TEXT("Y clears the ghost, folds cells away, shuts the short door and safely returns the player from beyond 27m"),
                    State->Steps()==0 && State->DoorReachable() && !Mechanism->IsLookBackGhostVisible(27) &&
                    Mechanism->CountLookBackMagnets(27.f)==2 && Mechanism->CountLookBackMagnets(33.f)==0 &&
                    Pawn->GetActorLocation().X<-100. && Mode->GetShortRoomLightLevel()==0.f &&
                    World->LineTraceTestByChannel({2650.,0.,145.},{2750.,0.,145.},ECC_Pawn));
                return true;
            }
        }
    private:
        FAutomationTestBase& Test;
        double Deadline;
        double RearmedAt=0.;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLookBackPlayTest,"FrontRooms.Run.LookBackPlay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLookBackPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLookBackPlay(*this));
    return true;
}

#endif
