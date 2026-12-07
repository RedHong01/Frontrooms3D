#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellF1MeshGuard
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        FString Error;
    };

    // The existing district shell already owns the block upstand and its physical guard strip.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
