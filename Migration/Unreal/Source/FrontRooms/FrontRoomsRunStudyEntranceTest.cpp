#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AnyOf.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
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
    namespace Study=frontrooms::migration::run_study;
    namespace Run=frontrooms::migration::run_recede;
    using Phase=Run::look_back::Phase;
    using Variant=Study::LengthVariant;

    class FEntranceControls final : public IAutomationLatentCommand
    {
    public:
        explicit FEntranceControls(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+65.) {}
        ~FEntranceControls() override
        {
            if (bFixed)
            {
                FApp::SetFixedDeltaTime(OldDelta);
                FApp::SetUseFixedTimeStep(bOldFixed);
            }
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 O test timed out at step %d."),int32(Step)));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Viewport || !Viewport->Viewport || !Rig || !Walker || Player->GetViewTarget()!=Walker) return false;
            const auto& Alarm=Rig->GetStudyAlarm();
            const auto& Input=Mode->GetFrameChoices();
            const auto Options=Mode->ReadStudyPreferences();
            const auto* Capsule=Walker->GetCapsuleComponent();
            const double Z=Capsule->GetScaledCapsuleHalfHeight()+2.;
            const auto Place=[&](double X)
            {
                Walker->GetCharacterMovement()->StopMovementImmediately();
                Walker->SetActorLocation({X,0.,Z},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                Frame=GFrameCounter;
            };
            const auto Press=[&](std::initializer_list<FKey> Keys)
            {
                Frame=GFrameCounter;
                for (const auto& Key : Keys)
                    for (const auto Event : {IE_Pressed,IE_Released})
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
            };
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP7Entrance),false,Walker);
            const auto RayBlocked=[&](double Across,double Height)
            {
                return World->LineTraceTestByChannel({-48.,Across,Height},{48.,Across,Height},ECC_Visibility,Query);
            };
            const auto SweepOpen=[&](double Start,double End)
            {
                return !World->SweepTestByChannel({Start,0.,Z},{End,0.,Z},FQuat::Identity,ECC_Pawn,
                    Capsule->GetCollisionShape(),Query);
            };
            const TInlineComponentArray<UBoxComponent*> Shapes(Rig);
            const auto* const* Collider=Shapes.FindByPredicate([](const UBoxComponent* Shape)
            {
                return Shape->GetName().StartsWith(TEXT("SP7EntranceLeafCollision"));
            });
            const auto* DoorCollider=Collider?*Collider:nullptr;
            const auto DoorYaw=[&]() { return DoorCollider?DoorCollider->GetAttachParent()->GetRelativeRotation().Yaw:0.; };
            const auto GoalYaw=[&]() { return Rig->GetGoalMount()->GetRelativeRotation().Yaw; };

            switch (Step)
            {
                case EStep::Start:
                {
                    if (!Test.TestTrue(TEXT("Static 42m opens on the actual 1.40 by 2.20m arch and 1.5m alarm"),
                        Options.variant==Variant::Plain42 && Rig->IsStaticStudy() && !Input.doorEntrance && DoorCollider &&
                        DoorCollider->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Alarm.ArmLine()==1.5f &&
                        !RayBlocked(60.,215.) && RayBlocked(72.,200.) && RayBlocked(0.,221.) && SweepOpen(-100.,130.))) return true;
                    OldDelta=FApp::GetFixedDeltaTime();
                    bOldFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bFixed=true;
                    Place(140.);
                    Step=EStep::ArchBefore;
                    return false;
                }
                case EStep::ArchBefore:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("The arch remains armed just below 1.5m"),Mode->IsStudyArmed())) return true;
                    Place(155.);
                    Step=EStep::ArchTrip;
                    return false;
                case EStep::ArchTrip:
                    if (Alarm.Current()!=Phase::Tripped) return false;
                    Place(-130.);
                    Press({EKeys::O,EKeys::Y});
                    Step=EStep::DoorClosed;
                    return false;
                case EStep::DoorClosed:
                {
                    if (GFrameCounter<Frame+2) return false;
                    const TInlineComponentArray<UStaticMeshComponent*> Art(Rig);
                    const bool bLite=Algo::AnyOf(Art,[](const auto* Component)
                    {
                        return Component->GetName().StartsWith(TEXT("SP7EntranceF5Glass")) &&
                            Component->GetStaticMesh() && Component->GetVisibleFlag() &&
                            Component->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
                    });
                    if (!Test.TestTrue(TEXT("Y precedes O and installs the actual RN-F door and F5 lite in its narrower solid opening"),
                        Mode->IsStudyArmed() && Input.doorEntrance && Input.pendingDoor<0 && Alarm.ArmLine()==2.5f && bLite &&
                        DoorCollider && DoorCollider->GetUnscaledBoxExtent().Equals({2.25,49.,104.},.002) &&
                        RayBlocked(60.,215.) && RayBlocked(0.,211.) && RayBlocked(0.,162.) && !SweepOpen(-100.,130.))) return true;
                    Press({EKeys::E});
                    Step=EStep::DoorOpened;
                    return false;
                }
                case EStep::DoorOpened:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("Actual E turns the entrance inward by 95 degrees and clears the player capsule"),
                        FMath::IsNearlyEqual(DoorYaw(),-95.,.0001) && SweepOpen(-100.,130.))) return true;
                    Place(155.);
                    Step=EStep::DoorBeyondArch;
                    return false;
                case EStep::DoorBeyondArch:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("The real RN-F entrance does not trip at the former arch threshold"),Mode->IsStudyArmed())) return true;
                    Place(249.);
                    Step=EStep::DoorBefore;
                    return false;
                case EStep::DoorBefore:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("RN-F remains armed at 2.49m"),Mode->IsStudyArmed())) return true;
                    Place(255.);
                    Step=EStep::DoorTrip;
                    return false;
                case EStep::DoorTrip:
                    if (Alarm.Current()!=Phase::Tripped) return false;
                    if (!Test.TestTrue(TEXT("The static RN-F alarm crosses at 2.5m with no moving treatment"),
                        !Rig->GetLightLeaves() && !Rig->GetMotion() && Rig->GetStudyRestLine()==42.f)) return true;
                    Place(4070.);
                    Step=EStep::UseGoal;
                    return false;
                case EStep::UseGoal:
                    Press({EKeys::E});
                    Step=EStep::GoalOpened;
                    return false;
                case EStep::GoalOpened:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("Entrance ownership leaves the existing 42m goal E and capsule path intact"),
                        FMath::IsNearlyEqual(GoalYaw(),-5.,.0001) && SweepOpen(4075.,4250.))) return true;
                    Press({EKeys::O});
                    Step=EStep::OQueued;
                    return false;
                case EStep::OQueued:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("O only queues during the alarm, leaving both doors and the current threshold alone"),
                        Input.doorEntrance && Input.pendingDoor==0 && Alarm.ArmLine()==2.5f &&
                        FMath::IsNearlyEqual(DoorYaw(),-95.,.0001) && FMath::IsNearlyEqual(GoalYaw(),-5.,.0001))) return true;
                    Press({EKeys::O,EKeys::T});
                    Step=EStep::Restrike;
                    return false;
                case EStep::Restrike:
                    if (Alarm.Current()!=Phase::Resetting || Alarm.Clock()<.15f) return false;
                    if (!Test.TestTrue(TEXT("The second O toggles the pending command back during the original T restrike"),
                        Input.doorEntrance && Input.pendingDoor==1 && FMath::IsNearlyEqual(DoorYaw(),-95.,.0001) &&
                        FMath::IsNearlyEqual(GoalYaw(),-5.,.0001))) return true;
                    Step=EStep::BothClosed;
                    return false;
                case EStep::BothClosed:
                    if (!Mode->IsStudyArmed()) return false;
                    if (!Test.TestTrue(TEXT("Applying a queued O closes both real leaves even when it selects the same entrance"),
                        Input.doorEntrance && Input.pendingDoor<0 && FMath::IsNearlyZero(DoorYaw(),.0001) &&
                        FMath::IsNearlyEqual(GoalYaw(),90.,.0001) && !SweepOpen(-100.,130.) && !SweepOpen(4075.,4250.))) return true;
                    Place(-130.);
                    Press({EKeys::O,EKeys::V});
                    Step=EStep::Recede36;
                    return false;
                case EStep::Recede36:
                    if (Options.variant!=Variant::Recede36) return false;
                    if (!Test.TestTrue(TEXT("V runs before O and forces the source arch on entering a receding length"),
                        !Input.doorEntrance && Input.pendingDoor<0 && Alarm.ArmLine()==9.f && !DoorCollider &&
                        SweepOpen(-100.,130.) && Rig->GetLightLeaves())) return true;
                    Press({EKeys::O});
                    Step=EStep::BlockedO;
                    return false;
                case EStep::BlockedO:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("O cannot queue or select a door on the receding route"),
                        !Input.doorEntrance && Input.pendingDoor<0 && !DoorCollider && Alarm.ArmLine()==9.f)) return true;
                    Press({EKeys::V});
                    Step=EStep::Recede42;
                    return false;
                case EStep::Recede42:
                    if (Options.variant!=Variant::Recede42) return false;
                    Press({EKeys::O,EKeys::V});
                    Step=EStep::Plain21;
                    return false;
                case EStep::Plain21:
                    if (Options.variant!=Variant::Plain21) return false;
                    Test.TestTrue(TEXT("O applies after V enters a plain length, with the selected treatment remembered but suspended"),
                        Input.doorEntrance && Input.pendingDoor<0 && Alarm.ArmLine()==2.5f && DoorCollider &&
                        !SweepOpen(-100.,130.) && !Rig->GetLightLeaves() &&
                        Options.treatment==Study::Treatment::LightLeaves && Options.leavesRow==1 && Options.doorEntrance);
                    return true;
            }
            return true;
        }

    private:
        enum class EStep { Start,ArchBefore,ArchTrip,DoorClosed,DoorOpened,DoorBeyondArch,DoorBefore,DoorTrip,UseGoal,
            GoalOpened,OQueued,Restrike,BothClosed,Recede36,BlockedO,Recede42,Plain21 };
        FAutomationTestBase& Test;
        double Deadline,OldDelta=0.;
        uint64 Frame=0;
        bool bFixed=false,bOldFixed=false;
        EStep Step=EStep::Start;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyEntranceTest,"FrontRooms.Run.Entrance.OpeningAndAlarm",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunStudyEntranceTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEntranceControls(*this));
    return true;
}

#endif
