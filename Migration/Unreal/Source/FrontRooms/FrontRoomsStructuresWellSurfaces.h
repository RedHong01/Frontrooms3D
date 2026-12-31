#pragma once

#include "CoreMinimal.h"

class AActor;
class UDynamicMeshComponent;
class USceneComponent;

namespace FrontRoomsStructuresWellSurfaces
{
    inline const FVector SourceSite{-76800.,-76800.,0.};

    struct FBatch
    {
        int32 Storey;
        bool bGlazing;
        TArray<TObjectPtr<UDynamicMeshComponent>> Pieces;
    };

    struct FParts
    {
        TArray<FBatch> Batches;
    };

    bool BuildUpper(AActor& Owner,USceneComponent& Root,FParts& Parts);
    bool BuildDryShell(AActor& Owner,USceneComponent& Root,FParts& Parts);
}
