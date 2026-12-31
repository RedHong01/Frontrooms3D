#pragma once

#include "CoreMinimal.h"

class UBoxComponent;
class UDynamicMeshComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP6Casbah
{
    inline const FName DrawTag(TEXT("FrontRooms.SP6.Casbah.OriginalSurfaces"));
    inline const FName SolidTag(TEXT("FrontRooms.SP6.Casbah.OriginalCollision"));

    struct FParts
    {
        TArray<TWeakObjectPtr<UDynamicMeshComponent>> Draws;
        TArray<TWeakObjectPtr<UBoxComponent>> Solids;
        FString Error;
    };

    // Casbah shares the static SP6 district root and the already mounted Beach west arch.
    bool Mount(AActor& Owner,USceneComponent& Root,FParts& Out);
}
