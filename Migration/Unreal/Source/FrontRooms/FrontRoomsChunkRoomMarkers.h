#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRoomMarkerPlan.hpp"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace frontrooms::migration
{
    class MapGenerator;
    struct StairFloorReservation;
    struct StartGroupLayout;
}

namespace FrontRoomsProceduralLighting { struct FFixture; }

struct FFrontRoomsPhoneSpace
{
    frontrooms::migration::roomMarkers::SpaceKind Kind = frontrooms::migration::roomMarkers::SpaceKind::Room;
    FIntPoint Id = FIntPoint::ZeroValue;
    TArray<FIntPoint> Cells;
};

TOptional<FFrontRoomsPhoneSpace> DescribeFrontRoomsPhoneSpace(const frontrooms::migration::ChunkSnapshot& Chunk,
    FIntPoint At, const frontrooms::migration::StartGroupLayout* Layout,
    const frontrooms::migration::StairFloorReservation* Stairs);

struct FFrontRoomsRoomMarkerPlacement
{
    FIntPoint Room;
    FIntPoint Cell;
    int32 Tile = INDEX_NONE;
    int32 Relax = 0;
    FVector RelativeLocation = FVector::ZeroVector;
    float Yaw = 0.f;
};

struct FChunkRoomMarkers
{
    TArray<FFrontRoomsRoomMarkerPlacement> Placements;

    void Build(AActor& Owner, USceneComponent& MapRoot, const frontrooms::migration::ChunkSnapshot& Chunk,
        frontrooms::migration::MapGenerator& Generator, const frontrooms::migration::StartGroupLayout* Layout,
        const frontrooms::migration::StairFloorReservation* Stairs,
        TConstArrayView<TObjectPtr<UStaticMeshComponent>> Props,
        TConstArrayView<FrontRoomsProceduralLighting::FFixture> Fixtures,
        std::vector<frontrooms::migration::roomMarkers::Rect> Renovated = {});
    int32 KeepOff(frontrooms::migration::roomMarkers::Disc Disc);
    void Destroy(AActor& Owner);

private:
    struct FEntry
    {
        frontrooms::migration::roomMarkers::SpaceKind Kind;
        std::vector<frontrooms::migration::roomMarkers::CellFacts> Facts;
        frontrooms::migration::roomMarkers::Choice Choice;
        int32 FirstPart, EndPart;
    };

    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    TArray<FEntry> Entries;
    std::vector<frontrooms::migration::roomMarkers::Rect> Keepouts, Renovations;
    std::vector<frontrooms::migration::roomMarkers::Disc> Piles;
    frontrooms::migration::GridCoord Origin;
    FVector Offset = FVector::ZeroVector;
    int32 Seed = 0;
};
