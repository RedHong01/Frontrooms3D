#include "FrontRoomsStreamedDoor.h"

#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

using namespace frontrooms::migration;

bool AFrontRoomsStreamedDoor::UseVestibuleNorthAppearance(FFrontRoomsExitEnvironment& Art)
{
    LeafMesh->AttachToComponent(Hinge, FAttachmentTransformRules::KeepRelativeTransform);
    LeafMesh->SetRelativeTransform(FTransform::Identity);
    FrameMesh->SetRelativeTransform(FTransform::Identity);
    if (!DressFrontRoomsWalkableStairDoor(*FrameMesh, *LeafMesh, EFrontRoomsWalkableStairDoor::VestibuleNorth, &Art)) return false;
    HideOrdinaryHardware();
    return true;
}

void AFrontRoomsStreamedDoor::HoldWalkableStairFarDoor()
{
    check(bWalkableStairFarDoor);
    WalkableStairFarDoor.Hold();
    PoseWalkableStairFarDoor();
}

void AFrontRoomsStreamedDoor::OpenWalkableStairFarDoor()
{
    check(bWalkableStairFarDoor);
    WalkableStairFarDoor.Open();
    PoseWalkableStairFarDoor();
}

void AFrontRoomsStreamedDoor::CloseWalkableStairFarDoor()
{
    check(bWalkableStairFarDoor);
    WalkableStairFarDoor.Close();
    PoseWalkableStairFarDoor();
}

void AFrontRoomsStreamedDoor::AdvanceWalkableStairFarDoor(float DeltaSeconds)
{
    const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
    WalkableStairFarDoor.Tick(DeltaSeconds, [&](float ProposedAngle)
    {
        if (!Capsule || !Capsule->IsCollisionEnabled()) return false;
        const FQuat Rotation = GetActorQuat() * FQuat(FVector::UpVector, FMath::DegreesToRadians(ProposedAngle));
        constexpr double HalfLength = 49.;
        constexpr double HalfHeight = 104.;
        constexpr double HalfThicknessWithClearance = 4.5;
        const FVector Centre = GetActorLocation() + Rotation.RotateVector(FVector(HalfLength, 0., HalfHeight));
        return Capsule->OverlapComponent(Centre, Rotation,
            FCollisionShape::MakeBox(FVector(HalfLength, HalfThicknessWithClearance, HalfHeight)));
    });
    PoseWalkableStairFarDoor();
}

void AFrontRoomsStreamedDoor::PoseWalkableStairFarDoor()
{
    SwingDirection = 1.f;
    Angle = WalkableStairFarDoor.Angle();
    bOpeningLocked = WalkableStairFarDoor.IsLatched();
    bTargetOpen = WalkableStairFarDoor.IsOpen();
    switch (WalkableStairFarDoor.Phase())
    {
    case StairFarDoorPhase::Hold:
    case StairFarDoorPhase::Lever:
        Motion = EFrontRoomsDoorMotion::Lever;
        break;
    case StairFarDoorPhase::Swing:
        Motion = EFrontRoomsDoorMotion::Swing;
        break;
    case StairFarDoorPhase::Shutting:
        Motion = EFrontRoomsDoorMotion::Shut;
        break;
    default:
        Motion = EFrontRoomsDoorMotion::Rest;
        break;
    }

    PoseLeaf();
    if (auto* Lever = StairPullLever.Get())
        Lever->SetRelativeRotation(FQuat(FVector::ForwardVector,
            FMath::DegreesToRadians(-WalkableStairFarDoor.LeverAngle())));
    SetActorTickEnabled(Motion != EFrontRoomsDoorMotion::Rest);
}
