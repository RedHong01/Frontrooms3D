#include "FrontRoomsRunStudy.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

void AFrontRoomsRunStudyMode::CycleRunLength(AFrontRoomsRunStudyWalker& Walker)
{
    auto* Player=Cast<APlayerController>(Walker.GetController());
    if (!Player || !Mechanism) return;

    const auto Previous=ReadStudyPreferences();
    const FTransform Corridor=Mechanism->GetRootComponent()->GetComponentTransform();
    const float Travel=static_cast<float>(Corridor.InverseTransformPosition(Walker.GetActorLocation()).X/100.);
    const auto PreviousFrame=FrameChoices;
    DiscardStudy(Walker);
    StudyPreferences=Previous;
    StudyPreferences.variant=frontrooms::migration::run_study::NextLength(Previous.variant);
    using frontrooms::migration::run_study::DescribeLength;
    FrameChoices.Rearm(DescribeLength(StudyPreferences.variant).Receding());
    StudyPreferences.doorEntrance=FrameChoices.doorEntrance;
    if (!BuildSelectedStudy())
    {
        DiscardStudy(Walker);
        StudyPreferences=Previous;
        FrameChoices=PreviousFrame;
        FrameChoices.Rearm(DescribeLength(StudyPreferences.variant).Receding());
        if (!BuildSelectedStudy())
        {
            DiscardStudy(Walker);
            UE_LOG(LogTemp,Error,TEXT("SP7 could not restore its previous route after changing length."));
            return;
        }
    }

    const auto* Capsule=Walker.GetCapsuleComponent();
    const float Height=Capsule->GetScaledCapsuleHalfHeight();
    const float Radius=Capsule->GetScaledCapsuleRadius();
    const auto OverlapCapsule=FCollisionShape::MakeCapsule(FMath::Max(.1f,Radius-2.f),FMath::Max(.1f,Height-2.f));
    const bool bOverlap=GetWorld()->OverlapBlockingTestByChannel(Walker.GetActorLocation(),Walker.GetActorQuat(),ECC_Pawn,
        OverlapCapsule,FCollisionQueryParams(SCENE_QUERY_STAT(SP7LengthReset),false,&Walker));
    if (frontrooms::migration::run_recede::look_back::AlarmCycle::ReturnsToEntrance(
        Travel,Mechanism->GetStudyRestLine(),bOverlap))
        GoToStudyStop(Walker,0);

    Mechanism->SeedStudyArrival(Walker);
    FarShore.SeedArrival(*Player);
    BindDreamWalker(Walker);
}
