#pragma once

#include "CoreMinimal.h"

class AActor;
class UDynamicMeshComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP4LaylightArt
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Canopy;
        TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> BaysByVariant;
        FString Error;
    };

    // Mount the authored Office Stack ceiling on the existing SP4 district root.
    bool Build(AActor& Owner,USceneComponent& Root,FParts& Out);
}
