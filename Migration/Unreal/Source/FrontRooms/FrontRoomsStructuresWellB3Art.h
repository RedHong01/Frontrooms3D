#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellB3Art
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        FString Error;
    };

    // The existing B3 body colliders stay installed on the same district root.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
