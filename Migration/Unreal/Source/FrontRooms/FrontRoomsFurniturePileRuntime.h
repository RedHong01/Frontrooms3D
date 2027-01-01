#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStreamWork.h"
#include "UObject/SoftObjectPath.h"
#include "../../../UnrealCore/FrontRoomsFurniturePile.hpp"
#include "../../../UnrealCore/FrontRoomsFurniturePileSettle.hpp"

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

    class FCatalog final : public TSharedFromThis<FCatalog>
    {
    public:
        static TSharedPtr<FCatalog> Load(FString& Error);
        static const FCatalog* Shared(); // read once, nullptr when it cannot be read
        int32 Num() const { return Meshes.Num(); }
        TConstArrayView<FSoftObjectPath> GetMeshes() const { return Meshes; }
        const std::vector<frontrooms::migration::PileShape>& GetShapes() const { return Shapes; }
        /** Unity's plan of a pile. It takes every piece for the box around it. */
        frontrooms::migration::FurniturePilePlan Plan(float Radius, float Ceiling, int32 Seed) const;
        /** The same pile come to rest on the real shapes of its pieces: nothing hangs in the air or sticks in another thing. Takes some hundredths of a second; any thread. */
        frontrooms::migration::FurniturePilePlan Settled(float Radius, float Ceiling, int32 Seed, std::vector<frontrooms::migration::PileSettled>* Report = nullptr) const;

    private:
        std::vector<frontrooms::migration::PileKit> Kits;
        std::vector<frontrooms::migration::PileShape> Shapes;      // furniture-pile-shapes.bin, in the order of the kits
        TArray<FSoftObjectPath> Meshes;
        TArray<TArray<FSourceBox>> Collision;

        friend FFrontRoomsStreamWork BuildInSteps(AActor&, USceneComponent&, const FCatalog&,
            const frontrooms::migration::RoomFurnishingPlan&, FVector, TArray<TObjectPtr<UStaticMeshComponent>>&, FString&,
            const FFrontRoomsStreamClock&);
    };

    // Adds objects to the caller's normal chunk lifetime list only after every selected kit resolves.
    bool Build(AActor& Owner, USceneComponent& Root, const FCatalog& Catalog,
        const frontrooms::migration::RoomFurnishingPlan& Furnishing, const FVector& ChunkOffset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, FString& Error);

    // The same with a pause after every piece. It failed when Error has text at the end. All references must outlive the work.
    FFrontRoomsStreamWork BuildInSteps(AActor& Owner, USceneComponent& Root, const FCatalog& Catalog,
        const frontrooms::migration::RoomFurnishingPlan& Furnishing, FVector ChunkOffset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, FString& Error, const FFrontRoomsStreamClock& Clock);
}
