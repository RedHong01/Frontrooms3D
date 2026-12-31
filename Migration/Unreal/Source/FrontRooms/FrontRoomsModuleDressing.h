#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStreamWork.h"
#include "../../../UnrealCore/FrontRoomsRoomFurnishing.hpp"

class UStaticMeshComponent;
class USceneComponent;
struct FFrontRoomsModuleCatalog;

namespace frontrooms::migration
{
    class MapGenerator;
    struct ChunkSnapshot;
    struct CellRect;
}

/** Pauses after every prop. All references must outlive the work. */
FFrontRoomsStreamWork AddFrontRoomsModuleProps(AActor& Owner, USceneComponent& Root,
    const FFrontRoomsModuleCatalog& Catalog, const frontrooms::migration::ChunkSnapshot& Chunk,
    const frontrooms::migration::MapGenerator& Generator, FVector ChunkOffset,
    TArray<TObjectPtr<UStaticMeshComponent>>& Components,
    TConstArrayView<frontrooms::migration::CellRect> ExcludedAreas,
    TArray<TArray<frontrooms::migration::RoomFurnishingRect>>& PlacedFootprints, const FFrontRoomsStreamClock& Clock);
