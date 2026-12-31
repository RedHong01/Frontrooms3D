#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStairPlateGeometry.hpp"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStairExitPlateVisual
{
    inline const FName Tag(TEXT("FrontRoomsAuthoredStairExitPlate"));
    inline const FName LandingTag(TEXT("FrontRoomsAuthoredStairLandingSign"));
    inline const FName LetterTag(TEXT("FrontRoomsAuthoredStairLetter"));

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Anchor, const FTransform& Pose,
        int32 DepartingFloor, bool bShown);
    // The stair's own sign beside the door of each landing: which stair this is, the landing's floor and the floors it joins.
    void MountLandingSigns(AActor& Owner, USceneComponent& Root, frontrooms::migration::stair_plates::Shell Shell,
        int32 DepartingFloor, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    // The big letter on the maze's side of the EXIT.
    void MountStairLetter(AActor& Owner, USceneComponent& LeafHinge, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    void SetShown(UStaticMeshComponent* Plate, bool bShown);
#if WITH_DEV_AUTOMATION_TESTS
    /** The departing floor that a hung plate speaks of, or nothing for any other part. */
    TOptional<int32> FloorOf(const UStaticMeshComponent& Plate);
#endif
}
