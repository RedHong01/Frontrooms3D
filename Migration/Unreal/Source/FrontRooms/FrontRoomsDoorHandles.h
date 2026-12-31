#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsDoorHandle.hpp"
#include "FrontRoomsDoorHandles.generated.h"

class AFrontRoomsStreamedDoor;
class UStaticMesh;
class UStaticMeshComponent;
struct FFrontRoomsDoorCue;

/**
 * Moves the levers and latches of the doors that are being used, from the cues the doors already give to the sound.
 * Only what is drawn moves: a door's angle, its collision and its times stay the door's own.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsDoorHandles final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static void Cue(const AFrontRoomsStreamedDoor& Door, const FFrontRoomsDoorCue& Cue);
    /** An unlocked door has just been let go: its leaf is drawn springing to where it already stands. */
    static void Crack(const AFrontRoomsStreamedDoor& Door);

    void OnWorldBeginPlay(UWorld& World) override;
    void Tick(float DeltaSeconds) override;
    TStatId GetStatId() const override;

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    struct FMoving
    {
        TWeakObjectPtr<const AFrontRoomsStreamedDoor> Door;
        TWeakObjectPtr<UStaticMeshComponent> Levers[2];
        TWeakObjectPtr<UStaticMeshComponent> Latch;
        TWeakObjectPtr<USceneComponent> Leaf;
        FQuat LeverRest[2]{FQuat::Identity, FQuat::Identity};
        FVector LatchRest = FVector::ZeroVector;
        float LatchTravel = 0.f;
        float SwingSide = 1.f;
        bool bLeafBehind = false;
        frontrooms::door_handle::Motion Motion;
    };

    /** The bored latch in chrome and in brass. No door carried one before it was first used. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMesh>> LatchMeshes;

    TArray<FMoving> Moving;

    FMoving& Find(const AFrontRoomsStreamedDoor& Door);
    void MountLatch(const AFrontRoomsStreamedDoor& Door, UStaticMeshComponent& Leaf, FMoving& Into) const;
    static void Pose(FMoving& Part, const frontrooms::door_handle::Pose& To);
};
