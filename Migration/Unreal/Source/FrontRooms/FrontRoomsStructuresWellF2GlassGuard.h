#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;
class UInstancedStaticMeshComponent;

namespace FrontRoomsStructuresWellF2GlassGuard
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        TWeakObjectPtr<UInstancedStaticMeshComponent> ShoeEnds;
        FString Error;
    };

    // Mount only the original F2 west gallery and bridge glazing hardware.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
