#pragma once

#include "CoreMinimal.h"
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

void AddFrontRoomsModuleProps(AActor& Owner, USceneComponent& Root,
    const FFrontRoomsModuleCatalog& Catalog, const frontrooms::migration::ChunkSnapshot& Chunk,
    const frontrooms::migration::MapGenerator& Generator, const FVector& ChunkOffset,
    TArray<TObjectPtr<UStaticMeshComponent>>& Components,
    TConstArrayView<frontrooms::migration::CellRect> ExcludedAreas,
    TArray<TArray<frontrooms::migration::RoomFurnishingRect>>& PlacedFootprints);
