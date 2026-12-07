#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStairExitPlateVisual
{
    inline const FName Tag(TEXT("FrontRoomsAuthoredStairExitPlate"));

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Anchor, const FTransform& Pose,
        int32 DepartingFloor, bool bShown);
    void SetShown(UStaticMeshComponent* Plate, bool bShown);
}
