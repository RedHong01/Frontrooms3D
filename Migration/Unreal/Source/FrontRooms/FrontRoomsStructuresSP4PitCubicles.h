#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP4PitCubicles
{
    struct FParts
    {
        TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Batches;
        TArray<TWeakObjectPtr<UBoxComponent>> Bodies;
        TArray<TWeakObjectPtr<USceneComponent>> NewOnlyBatches;
        FString Error;

        void Reset(AActor& Owner);
    };

    bool Build(AActor& Owner,USceneComponent& Root,FParts& Parts);
    bool BuildRaised(AActor& Owner,USceneComponent& Root,FParts& Parts);
    bool BuildPanelRows(AActor& Owner,USceneComponent& Root,FParts& Parts);
}
