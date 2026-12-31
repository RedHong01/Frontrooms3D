#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWallFixtureVisuals.h"
#include "../../../UnrealCore/FrontRoomsWallFixtureWorld.hpp"

struct FFrontRoomsModuleCatalog;
struct FFrontRoomsOfficeFixtureEvent;

struct FFrontRoomsWallDevices
{
    std::vector<frontrooms::wallfixture::WallFace> Faces;
    std::vector<frontrooms::wallfixture::Fixture> Fixtures;
    FrontRoomsWallFixtureVisuals::FChunk Visuals;
    TWeakObjectPtr<USceneComponent> Root;
    TBitArray<> Hidden;
    int32 ExtraCount = 0;

    void Build(AActor& Owner, USceneComponent& Parent, FVector Offset, FIntPoint Coordinate, int32 Seed,
        const frontrooms::migration::ChunkSnapshot& Data, frontrooms::migration::MapGenerator& Generator,
        frontrooms::migration::CellRect Start, const FFrontRoomsModuleCatalog& Catalog,
        const std::vector<frontrooms::wallfixture::KeepOut>& KeepOut, TConstArrayView<FFrontRoomsOfficeFixtureEvent> Office, UMaterialInterface* Lobby, UMaterialInterface* OfficeWall,
        TFunctionRef<bool(const frontrooms::wallfixture::Fixture&)> HiddenByNeighbour);
    void Reset(AActor& Owner);
};
