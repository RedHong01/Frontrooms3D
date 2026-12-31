#pragma once

#include "CoreMinimal.h"

class AActor;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsExitSign
{
    inline const FName LampWeights(TEXT("ExitSignLampWeights"));
}

struct FFrontRoomsExitEnvironment
{
    TArray<TWeakObjectPtr<USceneComponent>> Components;
    TWeakObjectPtr<USceneComponent> StairKeyPresentation;
    TWeakObjectPtr<UPrimitiveComponent> StairKeyTarget;
    TWeakObjectPtr<UStaticMeshComponent> ExitSign;
    TWeakObjectPtr<UStaticMeshComponent> StairPullLever;
};

/** Poses are in world space. The threshold is at floor level, with +X pointing into the stairs. */
bool BuildFrontRoomsExitEnvironment(AActor& Owner, USceneComponent& Root, const TOptional<FTransform>& FloorKeyPose,
    const FTransform& ExitThresholdPose, bool bCorridorPastExit, FFrontRoomsExitEnvironment& State);

/** Call for the dedicated EXIT leaf while its physical hinge, at the left jamb, is closed. */
bool DressFrontRoomsExitDoor(AActor& Door, UStaticMeshComponent& FrameMesh, UStaticMeshComponent& LeafMesh,
    USceneComponent& MovingLeafRoot, FFrontRoomsExitEnvironment& State);


enum class EFrontRoomsWalkableStairDoor : uint8
{
    UpperSealed,
    Far,
    VestibuleNorth
};

/** Frame and leaf use the shell's fixed and moving hinge poses. ExtraArt owns the removable wired lite or levers. */
bool DressFrontRoomsWalkableStairDoor(UStaticMeshComponent& FrameMesh, UStaticMeshComponent& LeafMesh,
    EFrontRoomsWalkableStairDoor Kind, FFrontRoomsExitEnvironment* ExtraArt = nullptr);

void DestroyFrontRoomsExitEnvironment(AActor& Owner, FFrontRoomsExitEnvironment& State);
