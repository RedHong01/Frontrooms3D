#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellSpiralArt
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        FString Error;
        bool bToday=false;
    };

    // The B4-L draw belongs under the same district root as the separate spiral collision.
    bool Build(AActor& Owner,USceneComponent& Root,FParts& Out,bool bToday=false);
}
