#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMesh;

namespace FrontRoomsStairRescueSign
{
    void Mount(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube, TConstArrayView<FVector> WallBases,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);
}
