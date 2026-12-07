#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Source=FrontRoomsRunFarShore::Source;

    class FFarShorePlay final : public IAutomationLatentCommand
    {
    public:
        explicit FFarShorePlay(FAutomationTestBase& InTest,bool bInShort)
            : Test(InTest),bShort(bInShort),Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Far Shore viewport did not reach step %d."),Step));
                return true;
            }
            if (!Mode || !Pawn || !Viewport->Viewport) return false;
            const auto& Scene=Mode->GetFarShore();
            const auto* State=Scene.GetCycle();
            if (!Test.TestNotNull(TEXT("The client loaded the explicit RunTreatment=2 path"),State)) return true;

            const auto Put=[&](double X,double Y,double Yaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(X,Y,Pawn->GetSimpleCollisionHalfHeight()+.2),false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(0.,Yaw,0.));
            };
            const auto Press=[&](FKey Key)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Blocks=[&](FVector A,FVector B)
            {
                return World->LineTraceTestByChannel(A,B,ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(FarShorePlay),false,Pawn));
            };
            const auto FindsFloor=[&]()
            {
                FHitResult Hit;
                return World->LineTraceSingleByChannel(Hit,{2450.,0.,80.},{2450.,0.,-30.},ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(FarShoreFloor),false,Pawn))
                    && Cast<UStaticMeshComponent>(Hit.GetComponent()) && FMath::Abs(Hit.ImpactPoint.Z)<.2;
            };
            const auto FormerFrame=[&]()
            {
                return Blocks({1780.,125.,150.},{1820.,125.,150.});
            };
            const auto Blind=[&]()
            {
                return Blocks({4209.,0.,150.},{4246.,0.,150.});
            };

            switch(Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("Full shell remains physical, exact FD2 part rides, head and physical blind start at rest"),
                    State->HeadLine()==27.f && Scene.CountStockLining()==10 &&
                    Scene.GetFrame(1) && Scene.GetFrame(1)->GetAttachParent()==Scene.GetIsland() &&
                    Scene.GetFrame(0) && Scene.GetFrame(0)->GetAttachParent()!=Scene.GetIsland() &&
                    Scene.CountCarried()==14 && !State->CanOpenGoal() && Scene.IsBlindPhysical() && Blind() &&
                    FindsFloor() && FormerFrame() && State->WorkLampCount()==(bShort?3:5))) return true;
                Put(920.,0.,180.);
                break;
            case 1:
                if (State->AlarmClock()<.25f) return false;
                if (!Test.TestTrue(FString::Printf(TEXT("Crossing FD1 facing back keeps the island gated at 27 metres (beat=%d, waiting=%d, head=%.3f, controlYaw=%.3f, pawnX=%.3f)"),
                    static_cast<int32>(State->CurrentBeat()),State->Waiting(),State->HeadLine(),Player->GetControlRotation().Yaw,Pawn->GetActorLocation().X),
                    State->CurrentBeat()==Source::Beat::Gate && State->Waiting() && State->HeadLine()==27.f)) return true;
                Press(EKeys::N);
                break;
            case 2:
                if (State->Displacement()<1.f) return false;
                if (!Test.TestTrue(TEXT("The real N binding releases the island without moving the walker floor or hall blind"),
                    !State->GateOn() && State->HeadMoving() && !State->CanOpenGoal() && Scene.IsBlindPhysical() &&
                    !FormerFrame() && FindsFloor())) return true;
                Press(EKeys::T);
                break;
            case 3:
                if (State->CurrentBeat()!=Source::Beat::Docked) return false;
                if (!Test.TestTrue(TEXT("T lets the moving island finish. Only R15 at 42 metres opens the physical hall blind"),
                    State->HeadLine()==(bShort?36.f:42.f) && State->Receded() &&
                    State->CanOpenGoal()!=bShort && Scene.IsBlindPhysical()==bShort && Blind()==bShort &&
                    Blocks({(bShort?2680.:3280.),125.,150.},{(bShort?2720.:3320.),125.,150.}) && FindsFloor())) return true;
                Put(bShort?3450.:4050.,0.,0.);
                break;
            case 4:
                Press(EKeys::E);
                break;
            case 5:
                if (!Test.TestTrue(TEXT("The actual E trace swings only the full-length RN-F door by 95 degrees"),
                    State->GoalYaw()==(bShort?0.f:-95.f))) return true;
                Put(4950.,300.,0.);
                break;
            case 6:
                Press(EKeys::E);
                break;
            case 7:
                if (!Test.TestTrue(TEXT("The actual hall pad returns to the native opening marker"),
                    Pawn->GetActorLocation().X < -190.)) return true;
                // The old FD2 leaf will return through this capsule on Y. This is
                // before the automatic 26.55m return line, so it proves the overlap gate.
                Put(1740.,102.,0.);
                break;
            case 8:
                Press(EKeys::Y);
                break;
            case 9:
                Test.TestTrue(TEXT("Y restores the physical FD2, returns the trapped walker and closes the blind with the same floor"),
                    State->HeadLine()==27.f && State->CurrentAlarm()==Source::Alarm::Armed &&
                    State->GoalYaw()==0.f && !State->GateOn() && Pawn->GetActorLocation().X < -190. &&
                    Scene.IsBlindPhysical() && Blind() && FormerFrame() && FindsFloor());
                return true;
            }
            ++Step;
            return false;
        }
    private:
        FAutomationTestBase& Test;
        bool bShort;
        double Deadline;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFarShoreLongTest,"FrontRooms.RunStudy.FarShore.Long",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFarShoreShortTest,"FrontRooms.RunStudy.FarShore.Short",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFarShoreLongTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FFarShorePlay(*this,false));
    return true;
}

bool FFrontRoomsFarShoreShortTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FFarShorePlay(*this,true));
    return true;
}

#endif
