#pragma once

#include "CoreMinimal.h"

class UBoxComponent;
class UDynamicMeshComponent;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresSP6C8
{
    inline const FName DrawTag(TEXT("FrontRooms.SP6.C8.OriginalSurfaces"));
    inline const FName SolidTag(TEXT("FrontRooms.SP6.C8.OriginalCollision"));
    inline const FName FittingTag(TEXT("FrontRooms.SP6.C8.OriginalRailFittings"));

    struct FParts
    {
        TArray<TWeakObjectPtr<UDynamicMeshComponent>> Draws;
        TArray<TWeakObjectPtr<UBoxComponent>> Solids;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Fittings;
        FString Error;
    };

    // C8 shares the static SP6 district root and the already mounted Corridor opening.
    bool Mount(AActor& Owner,USceneComponent& Root,FParts& Out);
}
