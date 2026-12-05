#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "../../../UnrealCore/FrontRoomsFurniturePile.hpp"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace frontrooms::migration { struct RoomFurnishingPlan; }

namespace FrontRoomsFurniturePileRuntime
{
    struct FSourceBox
    {
        FVector CentreCm, SizeCm;
    };

    class FCatalog final
    {
    public:
        static TSharedPtr<FCatalog> Load(FString& Error);
        int32 Num() const { return Meshes.Num(); }

    private:
        std::vector<frontrooms::migration::PileKit> Kits;
        TArray<FSoftObjectPath> Meshes;
        TArray<TArray<FSourceBox>> Collision;

        friend bool Build(AActor&, USceneComponent&, const FCatalog&, const frontrooms::migration::RoomFurnishingPlan&,
            const FVector&, TArray<TObjectPtr<UStaticMeshComponent>>&, FString&);
    };

    // Adds objects to the caller's normal chunk lifetime list only after every selected kit resolves.
    bool Build(AActor& Owner, USceneComponent& Root, const FCatalog& Catalog,
        const frontrooms::migration::RoomFurnishingPlan& Furnishing, const FVector& ChunkOffset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, FString& Error);
}
