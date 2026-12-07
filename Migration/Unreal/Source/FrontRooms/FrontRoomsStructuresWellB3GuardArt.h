#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresWellB3GuardArt
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Fittings;
        FString Error;
    };

    // Mount the original scissor surfaces and top guard under the existing SP2 root.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
