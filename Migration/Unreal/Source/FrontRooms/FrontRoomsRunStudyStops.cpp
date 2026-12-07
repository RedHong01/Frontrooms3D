#include "FrontRoomsRunStudy.h"

#include "Components/CapsuleComponent.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "../../../UnrealCore/FrontRoomsRunStudyStops.hpp"

namespace Study=frontrooms::migration::run_study;
namespace Run=frontrooms::migration::run_recede;

float AFrontRoomsRunStudyMode::StudyStopReviewLine() const
{
    const auto Length=Study::DescribeLength(StudyPreferences.variant);
    if (const auto* Shore=FarShore.GetCycle())
        return Shore->CurrentBeat()==FrontRoomsRunFarShore::Source::Beat::Docked?Shore->HeadLine():Length.rest;
    if (const auto* Leaves=Mechanism->GetLightLeaves())
        return Leaves->Receded()?Length.final:Length.rest;
    if (const auto* LookBack=Mechanism->GetLookBack())
        return LookBack->HeadLine()>=Length.final-.01f?Length.final:Length.rest;
    if (const auto* Stock=Mechanism->GetMotion())
        return Stock->Current().phase==Run::Phase::Seated?Length.final:Length.rest;
    // The Dream Run belt drives the walker; its end wall never calls Done().
    return Length.rest;
}

void AFrontRoomsRunStudyMode::GoToStudyStop(AFrontRoomsRunStudyWalker& Walker,int32 Index)
{
    auto* Player=Cast<APlayerController>(Walker.GetController());
    if (!Player || !Mechanism) return;

    const auto Stop=Study::StudyStop(Index,StudyStopReviewLine());
    const auto Aim=Study::FaceStop(Stop);
    const auto Corridor=Mechanism->GetRootComponent()->GetComponentTransform();
    const auto HalfHeight=Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Local{100.*Stop.floor.along,100.*Stop.floor.across,100.*Stop.floor.up+HalfHeight+2.};
    const FRotator Body=Corridor.TransformRotation(FRotator(0.,Aim.yaw,0.).Quaternion()).Rotator();
    const FRotator View=Corridor.TransformRotation(FRotator(Aim.pitch,Aim.yaw,0.).Quaternion()).Rotator();
    Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    Walker.GetCharacterMovement()->StopMovementImmediately();
    Walker.SetActorLocationAndRotation(Corridor.TransformPosition(Local),Body,false,nullptr,ETeleportType::TeleportPhysics);
    Player->SetControlRotation(View);
    StudyStop=Index;

    Mechanism->RebaseStudyFeet(Stop.floor.along);
    FarShore.SeedArrival(*Player);
    if (DreamRun.IsReady()) DreamRun.Rebase(Walker);
}

void AFrontRoomsRunStudyMode::ShiftStudyStop(AFrontRoomsRunStudyWalker& Walker,int32 By)
{
    GoToStudyStop(Walker,Study::ShiftStop(StudyStop,By));
}

void AFrontRoomsRunStudyMode::TryStudyHallReturn(AFrontRoomsRunStudyWalker& Walker)
{
    const auto Corridor=Mechanism->GetRootComponent()->GetComponentTransform();
    const auto HalfHeight=Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Feet=Corridor.InverseTransformPosition(Walker.GetActorLocation()-FVector::UpVector*HalfHeight)/100.;
    if (FrontRoomsRunFarShore::Source::Cycle::HasHallReturnPrompt({float(Feet.Y),float(Feet.Z),float(Feet.X)}))
        GoToStudyStop(Walker,0);
}
