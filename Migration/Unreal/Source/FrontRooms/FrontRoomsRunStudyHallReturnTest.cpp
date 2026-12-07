#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    namespace Leaves=Run::light_leaves;
    using Phase=Run::look_back::Phase;

    class FHallReturnPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FHallReturnPlay(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+80.) {}
        ~FHallReturnPlay() override
        {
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
                Test.AddError(FString::Printf(TEXT("SP7 hall return timed out at row %d, step %d, speed peaks %d."),
                    Rows[Trial]+1,int32(Step),SpeedPeaks));
                return true;
            }

            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Viewport || !Viewport->Viewport || !Walker || !Rig || Player->GetViewTarget()!=Walker) return false;
            const auto* End=Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("Actual Light Leaves runtime"),End)) return true;
            const auto& Alarm=Rig->GetStudyAlarm();
            auto* Movement=Walker->GetCharacterMovement();
            const double Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const auto Place=[&](double X,double Y,double Z,float Yaw)
            {
                Movement->StopMovementImmediately();
                Walker->SetActorLocation({X,Y,Z+Height},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(0.,Yaw,0.));
            };
            const auto Press=[&](FKey Key)
            {
                PressedFrame=GFrameCounter;
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
            };
            const auto TraceDoorCapsule=[&](FHitResult& Hit)
            {
                return World->SweepSingleByChannel(Hit,{4075.,0.,Height+2.},{4250.,0.,Height+2.},FQuat::Identity,ECC_Pawn,
                    Walker->GetCapsuleComponent()->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(SP7HallReturn),false,Walker));
            };
            const auto CanWalkThroughDoor=[&]()
            {
                FHitResult Hit;
                return !TraceDoorCapsule(Hit);
            };

            switch (Step)
            {
                case EStep::Begin:
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bHasFixed=true;
                    [[fallthrough]];
                case EStep::StartRow:
                {
                    const auto Model=Trial==2?Leaves::Model::LetGo:Leaves::Model::Rigid;
                    if (!Test.TestTrue(TEXT("Rows 2, 4, 8 and 18 use their source rigid/glide or let-go/breath choice"),
                        !Rig->IsReducingFlashes() && Rig->GetLightLeavesFinalLine()==42.f && End->PickIndex()==Rows[Trial] &&
                        End->Pick().motion==(Trial==2?Leaves::Motion::Breath:Leaves::Motion::Glide) &&
                        End->Pick().model==Model && End->Line()==27.f && Rig->GetLightLeavesOpen()==9 && !Mode->CanUseStudyGoal()))
                        return true;
                    bFastBefore=false;
                    SpeedPeaks=0;
                    Place(1025.,0.,2.,180.);
                    Step=EStep::WaitGate;
                    return false;
                }
                case EStep::WaitGate:
                    if (Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.25f) return false;
                    if (!Test.TestTrue(TEXT("Reversing view leaves the source wall at 27m and the future cells shut until the player turns"),
                        End->Waiting() && End->Line()==27.f && Rig->GetLightLeavesShown()==9 && !Mode->CanUseStudyGoal()))
                        return true;
                    if (Trial==3)
                    {
                        Place(1800.,0.,2.,0.);
                        Step=EStep::Swallowed;
                    }
                    else
                    {
                        Player->SetControlRotation(FRotator::ZeroRotator);
                        Step=EStep::Transit;
                    }
                    return false;
                case EStep::Swallowed:
                {
                    constexpr float Delay=(27.f-10.25f)/12.f+.06f+.1f;
                    if (Alarm.Clock()<Delay)
                    {
                        if (!Test.TestTrue(TEXT("On row 18 forward gaze and 18m cannot skip the source swallowed delay"),
                            End->Waiting() && End->Line()==27.f && Rig->GetLightLeavesShown()==9)) return true;
                        return false;
                    }
                    if (!Test.TestTrue(TEXT("The swallowed gate uses the original trip-foot front arrival even after walking forward"),
                        Alarm.Clock()<Delay+.035f && End->CurrentBeat()==Leaves::Beat::Tell &&
                        Rig->GetLightLeavesShown()==14 && !Mode->CanUseStudyGoal())) return true;
                    Step=EStep::Transit;
                    return false;
                }
                case EStep::Transit:
                {
                    const bool bFast=End->CurrentBeat()==Leaves::Beat::Travel && End->HeadSpeed()>6.f;
                    if (bFast && !bFastBefore) ++SpeedPeaks;
                    bFastBefore=bFast;
                    if (!End->Receded()) return false;
                    if (!Test.TestTrue(TEXT("Each original row completes the expected number of actual speed surges and seats before opening"),
                        SpeedPeaks==(Trial==2?3:1) && End->Line()==42.f && Mode->CanUseStudyGoal() &&
                        Rig->GetLightLeavesOpen()==14 && !CanWalkThroughDoor())) return true;
                    Place(4070.,0.,2.,0.);
                    Step=EStep::PressGoal;
                    return false;
                }
                case EStep::PressGoal:
                    Press(EKeys::E);
                    Step=EStep::OpenGoal;
                    return false;
                case EStep::OpenGoal:
                {
                    if (GFrameCounter<PressedFrame+2) return false;
                    FHitResult Hit;
                    const bool bBlocked=TraceDoorCapsule(Hit);
                    const double Yaw=Rig->GetGoalMount()->GetRelativeRotation().Yaw;
                    Test.AddInfo(FString::Printf(TEXT("SP7 row %d open leaf yaw %.17g; capsule R=%.4f H=%.4f blocked=%d "
                        "component=%s, actor=%s time %.4f penetration=%d depth %.6f, impact=%s contact normal=%s, center=%s"),
                        Rows[Trial]+1,Yaw,Walker->GetCapsuleComponent()->GetScaledCapsuleRadius(),Height,int32(bBlocked),
                        *GetNameSafe(Hit.GetComponent()),*GetNameSafe(Hit.GetActor()),Hit.Time,int32(Hit.bStartPenetrating),
                        Hit.PenetrationDepth,*Hit.ImpactPoint.ToString(),*Hit.ImpactNormal.ToString(),*Hit.Location.ToString()));
                    const bool bYaw=Test.TestTrue(TEXT("Actual E swings the original 42m leaf to its authored open yaw"),
                        FMath::IsNearlyEqual(Yaw,-5.,.0001));
                    const bool bClear=Test.TestFalse(TEXT("The full pawn-width capsule route through the open leaf is clear"),bBlocked);
                    if (!bYaw || !bClear) return true;
                    if (Trial==0)
                    {
                        // Both individual axes are inside 45cm, but this is outside the original circle.
                        Place(4983.,333.,2.,180.);
                        Press(EKeys::E);
                        Step=EStep::Outside;
                    }
                    else
                    {
                        Place(4950.,300.,2.,180.);
                        Step=EStep::PressPad;
                    }
                    return false;
                }
                case EStep::Outside:
                    if (GFrameCounter<PressedFrame+2) return false;
                    if (!Test.TestTrue(TEXT("The floor return uses a circular boundary"),Walker->GetActorLocation().X>4900.)) return true;
                    Movement->SetMovementMode(MOVE_Flying);
                    Place(4950.,300.,61.,180.);
                    Press(EKeys::E);
                    Step=EStep::TooHigh;
                    return false;
                case EStep::TooHigh:
                    if (GFrameCounter<PressedFrame+2) return false;
                    if (!Test.TestTrue(TEXT("A player directly above the pad but beyond 60cm of feet clearance does not return"),
                        Walker->GetActorLocation().X>4900. && Walker->GetActorLocation().Z>Height+60.)) return true;
                    Movement->SetMovementMode(MOVE_Walking);
                    Place(4950.,300.,2.,180.);
                    Step=EStep::PressPad;
                    return false;
                case EStep::PressPad:
                    FinalSeat=Alarm.FinalSeatTime();
                    BeforeClock=Alarm.Clock();
                    Press(EKeys::E);
                    Step=EStep::Returned;
                    return false;
                case EStep::Returned:
                {
                    if (GFrameCounter<PressedFrame+2) return false;
                    if (!Test.TestTrue(TEXT("Real E at the hall pad restores the source entry pose but preserves the completed route and alarm"),
                        FMath::IsNearlyEqual(Walker->GetActorLocation().X,-200.,.15) &&
                        FMath::Abs(Walker->GetActorLocation().Y)<.15 && FMath::Abs(Player->GetControlRotation().Yaw)<.01 &&
                        End->Line()==42.f && End->Receded() && Mode->CanUseStudyGoal() && CanWalkThroughDoor() &&
                        Alarm.ArmLine()==1.5f && Alarm.Current()==Phase::Tripped &&
                        Alarm.FinalSeatTime()==FinalSeat && Alarm.Clock()>=BeforeClock))
                        return true;
                    if (Trial==3)
                    {
                        Press(EKeys::T);
                        Step=EStep::PassiveGate;
                        return false;
                    }
                    const int32 From=Rows[Trial++];
                    Selection=Rows[Trial]-From;
                    Step=EStep::NextRow;
                    return false;
                }
                case EStep::PassiveGate:
                    if (!Mode->IsStudyArmed()) return false;
                    Place(140.,0.,2.,0.);
                    ReadyFrame=GFrameCounter;
                    Step=EStep::PassiveTrip;
                    return false;
                case EStep::PassiveTrip:
                    if (GFrameCounter<ReadyFrame+2) return false;
                    if (!Test.TestTrue(TEXT("At 1.4m the rearmed alarm stays off"),Mode->IsStudyArmed())) return true;
                    Place(155.,0.,2.,0.);
                    Step=EStep::PassiveResult;
                    return false;
                case EStep::PassiveResult:
                    if (Alarm.Current()!=Phase::Tripped) return false;
                    Test.TestTrue(TEXT("The original restored 1.5m crossing trips passively without moving the seated wall again"),
                        End->Receded() && !End->Waiting() && !End->HeadMoving() && End->Line()==42.f && CanWalkThroughDoor());
                    return true;
                case EStep::NextRow:
                    if (GFrameCounter<PressedFrame+2) return false;
                    if (Selection>0)
                    {
                        --Selection;
                        Press(EKeys::N);
                        return false;
                    }
                    if (!Test.TestTrue(TEXT("N queues the next authored row before Y"),End->QueuedIndex()==Rows[Trial])) return true;
                    Press(EKeys::Y);
                    Step=EStep::Reset;
                    return false;
                case EStep::Reset:
                    if (!Mode->IsStudyArmed()) return false;
                    Step=EStep::StartRow;
                    return false;
            }
            return true;
        }

    private:
        enum class EStep { Begin,StartRow,WaitGate,Swallowed,Transit,PressGoal,OpenGoal,Outside,TooHigh,PressPad,Returned,
            PassiveGate,PassiveTrip,PassiveResult,NextRow,Reset };
        static constexpr int32 Rows[]={1,3,7,17};
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        uint64 PressedFrame=0,ReadyFrame=0;
        float FinalSeat=0.f,BeforeClock=0.f;
        int32 Trial=0,Selection=0,SpeedPeaks=0;
        bool bHasFixed=false,bOriginalFixed=false,bFastBefore=false;
        EStep Step=EStep::Begin;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyHallReturn,"FrontRooms.Run.LightLeaves.HallReturn",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyHallReturn::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FHallReturnPlay(*this));
    return true;
}

#endif
