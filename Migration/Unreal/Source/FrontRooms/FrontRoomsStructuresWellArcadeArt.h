#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellArcadeArt
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        FString Error;
    };

    // Mount the three original F0 arches and piers under the existing district collision root.
    bool Build(AActor& Owner,USceneComponent& Root,FParts& Out);
}
