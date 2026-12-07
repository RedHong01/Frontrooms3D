#include "FrontRoomsRecedingRun.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRunStudy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    namespace Leaves=Run::light_leaves;
    using Phase=Run::look_back::Phase;

    // One real study visit, changing the authored choices with the same key bindings as a player.
    class FHaulTrio final : public IAutomationLatentCommand
    {
    public:
        explicit FHaulTrio(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+75.) {}
        ~FHaulTrio() override
        {
            if (auto* Rig=Watched.Get())
            {
                Rig->OnCue.Remove(CueHandle);
                Rig->OnLightLeavesSignal.Remove(SignalHandle);
            }
            if (bHasFixed)
            {
                FApp::SetFixedDeltaTime(OriginalDelta);
                FApp::SetUseFixedTimeStep(bOriginalFixed);
            }
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 HAUL rows did not finish: step %d, trip %d, %d seat events."),
                    int32(Step),Trial,Seats.Num()));
                return true;
            }

            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            auto* Rig=Mode?const_cast<AFrontRoomsRecedingRun*>(Mode->GetMechanism()):nullptr;
            if (!Viewport || !Viewport->Viewport || !Pawn || !Rig || Player->GetViewTarget()!=Pawn) return false;
            const auto* End=Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("SP7 Light Leaves is installed"),End)) return true;
            const auto& Alarm=Rig->GetLightLeavesAlarm();
            const float Final=Rig->GetLightLeavesFinalLine();
            const float Now=World->GetTimeSeconds();
            const auto Place=[&](double X,double Yaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({X,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(0.,Yaw,0.));
            };
            const auto Key=[&](FKey Name)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Name,Event,FPlatformTime::Cycles64()));
            };

            switch (Step)
            {
                case EStage::Begin:
                    if (!Test.TestTrue(TEXT("Today starts at original row 3, T2 RESTACK, and a seated blind hall"),
                        End->PickIndex()==2 && End->Pick().model==Leaves::Model::Restack && End->UsesHaul() &&
                        Final==42.f && !Rig->IsReducingFlashes() && Rig->GetLightLeavesOpen()==9 &&
                        Mode->IsLightLeavesBlindVisible() && !Mode->CanUseStudyGoal())) return true;
                    Watched=Rig;
                    CueHandle=Rig->OnCue.AddLambda([this](Run::Cue Cue,int32,FVector At)
                    {
                        if (Cue==Run::Cue::Seat || Cue==Run::Cue::FinalSeat) Seats.Add(float(At.X/100.));
                    });
                    SignalHandle=Rig->OnLightLeavesSignal.AddLambda([this](const Leaves::Signal& Signal)
                    {
                        if (Signal.event==Leaves::Event::StartRunway) ++Runways;
                    });
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bHasFixed=true;
                    Place(1025.,34.);
                    Step=EStage::VerifyDelay;
                    return false;
                case EStage::VerifyDelay:
                {
                    const float Threshold=Trial==2?.75f:.638f;
                    if (Alarm.Current()!=Phase::Tripped || Alarm.Clock()<Threshold-.050f) return false;
                    if (Alarm.Clock()<Threshold)
                    {
                        if (!Test.TestTrue(TEXT("Today holds the first door and future cells until the authored heads-up gate"),
                            End->Waiting() && End->Line()==27.f && Rig->GetLightLeavesShown()==9 &&
                            Rig->GetLightLeavesOpen()==9 && Seats.IsEmpty() && !Mode->CanUseStudyGoal())) return true;
                        bSawDelay=true;
                        return false;
                    }
                    if (End->Waiting() && Alarm.Clock()<Threshold+.04f) return false;
                    if (!Test.TestTrue(TEXT("Only the first two cells are shown by the first tell, with no skipped seat"),
                        bSawDelay && Alarm.Clock()<=Threshold+.04f && End->HeadMoving() &&
                        Rig->GetLightLeavesShown()==11 && Rig->GetLightLeavesOpen()==9 && Seats.IsEmpty() &&
                        !Mode->CanUseStudyGoal())) return true;
                    Step=Trial==1?EStage::FirstSeat:EStage::AtFinal;
                    return false;
                }
                case EStage::QuietGate:
                    if (Alarm.Clock()<.85f || Alarm.Current()!=Phase::Tripped) return false;
                    if (!Test.TestTrue(TEXT("Row 7 still waits when the walker looks away below 18 m"),
                        End->Waiting() && !End->HeadMoving() && Seats.IsEmpty() && Rig->GetLightLeavesShown()==9))
                        return true;
                    Key(EKeys::T);
                    Step=EStage::WaitCancelled;
                    return false;
                case EStage::WaitCancelled:
                    if (Alarm.Current()!=Phase::Resetting || Alarm.Clock()<.1f) return false;
                    if (!Test.TestTrue(TEXT("T cancels a waiting HAUL without moving the door or unlocking the hall"),
                        !End->Waiting() && !End->HeadMoving() && End->Line()==27.f &&
                        Rig->GetLightLeavesShown()==9 && !Mode->CanUseStudyGoal())) return true;
                    Place(600.,180.);
                    Key(EKeys::Y);
                    Step=EStage::Fallback;
                    return false;
                case EStage::Fallback:
                    if (Alarm.Current()!=Phase::Armed) return false;
                    Place(1800.,180.);
                    Step=EStage::VerifyDelay;
                    return false;
                case EStage::FirstSeat:
                    if (Seats.IsEmpty()) return false;
                    if (!Test.TestTrue(TEXT("The 18 m fallback still seats the two-cell step and retains the LET GO cloud"),
                        Seats.Num()==1 && Seats[0]==33.f && Rig->GetLightLeavesOpen()==11 &&
                        Rig->GetLightLeavesBody().IsVisible() && !Mode->CanUseStudyGoal())) return true;
                    SeatedAt=Now;
                    Place(2100.,180.);
                    Step=EStage::AtDwell;
                    return false;
                case EStage::AtDwell:
                    if (Now-SeatedAt<.235f) return false;
                    if (!Test.TestTrue(TEXT("At exactly twelve metres the first dwell does not release the remaining cells"),
                        Seats.Num()==1 && Rig->GetLightLeavesShown()==11 && Rig->GetLightLeavesOpen()==11)) return true;
                    Place(2102.,180.);
                    Step=EStage::DuringGlide;
                    return false;
                case EStage::DuringGlide:
                    if (Rig->GetLightLeavesShown()==11) return false;
                    if (!Test.TestTrue(TEXT("Inside twelve metres the frame shows all remaining cells and keeps the existing cloud"),
                        Rig->GetLightLeavesShown()==14 && Rig->GetLightLeavesOpen()==11 &&
                        Rig->GetLightLeavesBody().IsVisible() && !Mode->CanUseStudyGoal() && Seats.Num()==1)) return true;
                    Key(EKeys::T);
                    Step=EStage::AtFinal;
                    return false;
                case EStage::AtFinal:
                {
                    if (Seats.Num()==0 || End->HeadMoving()) return false;
                    const TArray<float> Expected=Trial==1?TArray<float>{33.f,42.f}:TArray<float>{33.f,36.f,39.f,42.f};
                    if (!Test.TestTrue(TEXT("Actual HAUL ends on the expected discrete seats, only a live trip starts the runway"),
                        Seats==Expected && End->Line()==Final && Mode->CanUseStudyGoal() &&
                        Rig->GetLightLeavesShown()==14 && Rig->GetLightLeavesOpen()==14 &&
                        Runways==(Trial==1?0:1) &&
                        World->LineTraceTestByChannel({4180.,0.,145.},{4220.,0.,145.},ECC_Pawn))) return true;
                    if (Trial==2) return true;
                    ++Trial;
                    Seats.Reset();
                    Runways=0;
                    bSawDelay=false;
                    Place(600.,180.);
                    ToSelect=Trial==1?4:3;
                    SelectFrom=End->PickIndex();
                    Step=EStage::NextKey;
                    return false;
                }
                case EStage::NextKey:
                    if (ToSelect>0)
                    {
                        --ToSelect;
                        Key(EKeys::N);
                        return false;
                    }
                    if (End->PickIndex()==SelectFrom && Alarm.Current()==Phase::Armed) return false;
                    Key(EKeys::Y);
                    Step=EStage::NextRow;
                    return false;
                case EStage::NextRow:
                    if (Alarm.Current()!=Phase::Armed) return false;
                    if (!Test.TestTrue(TEXT("N and Y activate the intended next authored HAUL row"),
                        End->UsesHaul() && End->PickIndex()==(Trial==1?6:9) &&
                        End->Pick().model==(Trial==1?Leaves::Model::LetGo:Leaves::Model::Restack) &&
                        End->Line()==27.f && !Mode->CanUseStudyGoal())) return true;
                    if (Trial==1)
                    {
                        Place(1025.,180.);
                        Step=EStage::QuietGate;
                    }
                    else
                    {
                        Key(EKeys::F);
                        Step=EStage::Reduced;
                    }
                    return false;
                case EStage::Reduced:
                    if (!Rig->IsReducingFlashes()) return false;
                    Place(1025.,34.);
                    Step=EStage::VerifyDelay;
                    return false;
            }
            return true;
        }

    private:
        enum class EStage { Begin,VerifyDelay,QuietGate,WaitCancelled,Fallback,FirstSeat,AtDwell,DuringGlide,
            AtFinal,NextKey,NextRow,Reduced };
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        float SeatedAt=0.f;
        int32 Trial=0,Runways=0,ToSelect=0,SelectFrom=0;
        bool bHasFixed=false,bOriginalFixed=false,bSawDelay=false;
        EStage Step=EStage::Begin;
        TWeakObjectPtr<AFrontRoomsRecedingRun> Watched;
        FDelegateHandle CueHandle,SignalHandle;
        TArray<float> Seats;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesHaulTrio,"FrontRooms.Run.LightLeaves.Haul.Trio",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesHaulTrio::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FHaulTrio(*this));
    return true;
}

#endif
