#include "FrontRoomsChunkRoomMarkers.h"
#include "../../../UnrealCore/FrontRoomsRoomMarkerKeepoff.hpp"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRoomMarkerArt.h"
#include "GameFramework/Actor.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsStairExitPlanner.hpp"
#include "../../../UnrealCore/FrontRoomsStartGroup.hpp"

namespace
{
    using namespace frontrooms::migration;
    using namespace roomMarkers;
    constexpr int32 Cells = MapConstants::ChunkCells;
    constexpr float Tile = MapConstants::CellSizeMeters;
    const FIntPoint Neighbours[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

    FIntPoint ToPoint(GridCoord Cell) { return {Cell.x, Cell.y}; }
    GridCoord Grid(FIntPoint Cell) { return {Cell.X, Cell.Y}; }

    bool IsReserved(const StartGroupLayout* Layout, const StairFloorReservation* Stairs, FIntPoint Cell)
    {
        return (Stairs && Stairs->IsReserved(Grid(Cell))) || (Layout && Layout->InStrip(Grid(Cell)));
    }

    bool LeftOut(const StartGroupLayout* Layout, const StairFloorReservation* Stairs, FIntPoint Cell)
    {
        return IsReserved(Layout, Stairs, Cell) || (Layout && Layout->InStation(Grid(Cell)));
    }

    int32 TopRoom(const ChunkSnapshot& Chunk, FIntPoint Local)
    {
        for (int32 Index = static_cast<int32>(Chunk.rooms.size()) - 1; Index >= 0; --Index)
            if (Chunk.rooms[Index].Contains(Local.X, Local.Y)) return Index;
        return INDEX_NONE;
    }

    void AddCells(TArray<FIntPoint>& Out, CellRect Area, FIntPoint Origin = FIntPoint::ZeroValue)
    {
        for (int32 Y = Area.y; Y < Area.y + Area.h; ++Y)
            for (int32 X = Area.x; X < Area.x + Area.w; ++X) Out.Add(Origin + FIntPoint(X, Y));
    }

    EdgeKind ChunkEdge(const ChunkSnapshot& Chunk, FIntPoint Local, int32 Direction)
    {
        const int32 X = Local.X, Y = Local.Y;
        static_assert(East == 1 && North == 2 && West == 4 && South == 8);
        switch (Direction)
        {
        case 0: return Chunk.east[LocalIndex(X, Y)];
        case 1: return Chunk.north[LocalIndex(X, Y)];
        case 2: return X > 0 ? Chunk.east[LocalIndex(X - 1, Y)] : Chunk.west[Y];
        default: return Y > 0 ? Chunk.north[LocalIndex(X, Y - 1)] : Chunk.south[X];
        }
    }

    bool Connects(EdgeKind Edge) { return Edge == EdgeKind::Open || Edge == EdgeKind::Arch; }

    LampKind ModelKind(FrontRoomsProceduralLighting::EModelKind Kind)
    {
        using T = FrontRoomsProceduralLighting::EModelKind;
        if (Kind == T::Pendant) return LampKind::Pendant;
        if (Kind == T::Wrap) return LampKind::Wrap;
        if (Kind == T::Square) return LampKind::Square;
        return LampKind::Troffer;
    }

    bool ZoneUsesPendant(const ZoneInfo& Zone)
    {
        return Zone.theme == ZoneTheme::Office && Zone.height == ZoneHeight::Standard;
    }

    void ColumnKeepouts(const ChunkSnapshot& Chunk, MapGenerator& Generator,
        const StartGroupLayout* Layout, const StairFloorReservation* Stairs, std::vector<roomMarkers::Rect>& Keepouts)
    {
        for (int32 Y = 0; Y < Cells; ++Y)
        for (int32 X = 0; X < Cells; ++X)
        {
            const int32 Id = X + Y * (Cells + 1);
            const GridCoord Here = MapGenerator::Cell(Chunk.coord, X, Y);
            if (!Chunk.pillar[Id] || IsReserved(Layout, Stairs, ToPoint(Here))) continue;
            const uint8 Style = Chunk.pillarStyle[Id];
            const float W = Style & ChunkSnapshot::ColumnLarge ? .45f : .30f;
            const float CX = static_cast<float>(X) * Tile, CZ = static_cast<float>(Y) * Tile;
            Keepouts.push_back({CX - W, CZ - W, CX + W, CZ + W});
            if (Generator.ZoneOf(Here).theme != ZoneTheme::Office) continue;
            if (Style & ChunkSnapshot::ColumnBeamEast) Keepouts.push_back({CX + W, CZ - W, CX + 2 * Tile - W, CZ + W});
            if (Style & ChunkSnapshot::ColumnBeamNorth) Keepouts.push_back({CX - W, CZ + W, CX + W, CZ + 2 * Tile - W});
        }
    }

    void TallPropKeepouts(const ChunkSnapshot& Chunk, FVector Offset, const USceneComponent& MapRoot,
        TConstArrayView<TObjectPtr<UStaticMeshComponent>> Props, std::vector<roomMarkers::Rect>& Keepouts)
    {
        for (const UStaticMeshComponent* Part : Props)
        {
            if (!Part || !Part->GetStaticMesh()) continue;
            const FTransform Pose = Part->GetComponentTransform().GetRelativeTransform(MapRoot.GetComponentTransform());
            const FVector At = (Pose.GetLocation() - Offset) * .01;
            const int32 X = FMath::Clamp(FMath::FloorToInt32(At.Y / Tile), 0, Cells - 1);
            const int32 Y = FMath::Clamp(FMath::FloorToInt32(At.X / Tile), 0, Cells - 1);
            const FBox PropsBounds = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
            if (PropsBounds.Max.Z * .01 < MapConstants::CeilingMeters(Chunk.height[LocalIndex(X, Y)]) - .40f) continue;
            const FVector PMin = (PropsBounds.Min - Offset) * .01, PMax = (PropsBounds.Max - Offset) * .01;
            Keepouts.push_back({static_cast<float>(PMin.Y), static_cast<float>(PMin.X),
                static_cast<float>(PMax.Y), static_cast<float>(PMax.X)});
        }
    }
}

TOptional<FFrontRoomsPhoneSpace> DescribeFrontRoomsPhoneSpace(const frontrooms::migration::ChunkSnapshot& Chunk,
    FIntPoint At, const frontrooms::migration::StartGroupLayout* Layout,
    const frontrooms::migration::StairFloorReservation* Stairs)
{
    using namespace frontrooms::migration;
    using namespace roomMarkers;
    if (MapGenerator::ChunkOf(Grid(At)) != Chunk.coord) return {};
    FFrontRoomsPhoneSpace Space;
    if (Layout && Layout->InStation(Grid(At)))
    {
        AddCells(Space.Cells, Layout->station);
        Space.Kind = SpaceKind::Station;
    }
    else if (Stairs && Stairs->IsStart(Grid(At)))
    {
        AddCells(Space.Cells, Stairs->startArea);
        Space.Kind = SpaceKind::Stair;
    }
    else if (Stairs && Stairs->IsExit(Grid(At)))
    {
        AddCells(Space.Cells, Stairs->exit->area);
        Space.Kind = SpaceKind::Stair;
    }
    else if (Layout && Layout->InStrip(Grid(At))) return {};
    else
    {
        const FIntPoint Origin = ToPoint(MapGenerator::Cell(Chunk.coord, 0, 0));
        const int32 Room = TopRoom(Chunk, At - Origin);
        if (Room != INDEX_NONE)
        {
            AddCells(Space.Cells, Chunk.rooms[Room], Origin);
            Space.Cells.RemoveAll([&](FIntPoint Cell)
            {
                return LeftOut(Layout, Stairs, Cell) || TopRoom(Chunk, Cell - Origin) != Room;
            });
        }
        else
        {
            Space.Kind = SpaceKind::Hall;
            Space.Cells.Add(At);
            // PhoneSpaceAt's deterministic traversal is East, West, North, South.
            constexpr int32 HallOrder[] = {0, 2, 1, 3};
            for (int32 I = 0; I < Space.Cells.Num(); ++I)
            {
                const FIntPoint Here = Space.Cells[I];
                for (const int32 D : HallOrder)
                {
                    const FIntPoint Next = Here + Neighbours[D];
                    if (MapGenerator::ChunkOf(Grid(Next)) != Chunk.coord || Space.Cells.Contains(Next) ||
                        LeftOut(Layout, Stairs, Next) || TopRoom(Chunk, Next - Origin) != INDEX_NONE) continue;
                    if (Connects(ChunkEdge(Chunk, Here - Origin, D))) Space.Cells.Add(Next);
                }
            }
        }
    }
    if (Space.Cells.IsEmpty()) Space.Cells.Add(At);
    Space.Id = Space.Cells[0];
    for (FIntPoint P : Space.Cells)
        if (P.Y < Space.Id.Y || (P.Y == Space.Id.Y && P.X < Space.Id.X)) Space.Id = P;
    return Space;
}

void FChunkRoomMarkers::Build(AActor& Owner, USceneComponent& MapRoot, const ChunkSnapshot& Chunk, MapGenerator& Generator,
    const StartGroupLayout* Layout, const StairFloorReservation* Stairs, TConstArrayView<TObjectPtr<UStaticMeshComponent>> Props,
    TConstArrayView<FrontRoomsProceduralLighting::FFixture> Fixtures, std::vector<roomMarkers::Rect> Renovated)
{
    Destroy(Owner);
    Renovations = MoveTemp(Renovated);
    Origin = MapGenerator::Cell(Chunk.coord, 0, 0);
    Offset = FVector(Origin.y * Tile * 100., Origin.x * Tile * 100., 0.);
    Seed = Generator.Seed();
    ColumnKeepouts(Chunk, Generator, Layout, Stairs, Keepouts);
    TallPropKeepouts(Chunk, Offset, MapRoot, Props, Keepouts);
    TMap<FIntPoint, LampKind> MapLamps;
    for (const auto& Fixture : Fixtures) MapLamps.Add(Fixture.Cell, ModelKind(Fixture.ModelKind));
    TSet<FIntPoint> Seen;
    std::vector<CellFacts> Facts;
    Facts.reserve(MapConstants::CellsPerChunk);
    for (int32 Y = 0; Y < Cells; ++Y)
    for (int32 X = 0; X < Cells; ++X)
    {
        const FIntPoint Here = ToPoint(MapGenerator::Cell(Chunk.coord, X, Y));
        if (Seen.Contains(Here) || IsReserved(Layout, Stairs, Here)) continue;
        const auto Space = DescribeFrontRoomsPhoneSpace(Chunk, Here, Layout, Stairs);
        if (!Space || Space->Kind == SpaceKind::Stair) continue;
        const bool bStation = Space->Kind == SpaceKind::Station;
        Facts.clear();
        for (FIntPoint Cell : Space->Cells)
        {
            Seen.Add(Cell);
            const auto Zone = Generator.ZoneOf(Grid(Cell));
            CellFacts& F = Facts.emplace_back();
            F.cell = Grid(Cell);
            F.exitFront = Stairs && Stairs->exit && F.cell == Stairs->exit->front;
            const FIntPoint Below = Cell - FIntPoint(0, 1);
            F.southPendant = !IsReserved(Layout, Stairs, Below) && ZoneUsesPendant(Generator.ZoneOf(Grid(Below)));
            if (bStation)
            {
                // A station can straddle chunks. Each copy plans the entire station with the same generator facts.
                F.ceiling = MapConstants::CeilingMeters(Zone.height);
                F.lamp = true;
                F.lampKind = ZoneUsesPendant(Zone) ? LampKind::Pendant :
                    FrontRoomsProceduralLighting::HangsSquarePair(Zone, false) ? LampKind::Square : LampKind::Troffer;
            }
            else
            {
                const FIntPoint Local = Cell - ToPoint(Origin);
                const int32 Id = LocalIndex(Local.X, Local.Y);
                F.ceiling = MapConstants::CeilingMeters(Chunk.height[Id]);
                F.lamp = Chunk.lamp[Id] != ModuleLamp::Off;
                if (F.lamp) F.lampKind = MapLamps.FindRef(Cell);
            }
            for (int32 D = 0; D < UE_ARRAY_COUNT(Neighbours); ++D)
            {
                const FIntPoint Adjacent = Cell + Neighbours[D];
                const uint8 Bit = static_cast<uint8>(1 << D);
                if (bStation)
                {
                    if (Layout->InStation(Grid(Adjacent))) F.open |= Bit;
                    continue;
                }
                if (IsReserved(Layout, Stairs, Adjacent)) continue;
                const EdgeKind Edge = ChunkEdge(Chunk, Cell - ToPoint(Origin), D);
                const bool bSameTheme = Generator.ZoneOf(Grid(Adjacent)).theme == Zone.theme;
                if (Edge == EdgeKind::Open && bSameTheme && Space->Cells.Contains(Adjacent)) F.open |= Bit;
                if (Connects(Edge) && !bSameTheme) F.header |= Bit;
            }
        }

        const std::span<const roomMarkers::Rect> Obstacles = bStation ? std::span<const roomMarkers::Rect>{} : Keepouts;
        const Choice Selected = Plan(Space->Kind, Facts, Origin, Seed, Grid(Space->Id), Renovations, {}, Obstacles);
        if (!Selected.found || MapGenerator::ChunkOf(Selected.cell) != Chunk.coord) continue;
        const FVector MarkerLocal = Offset + FVector(Selected.local.z, Selected.local.x, Selected.local.y) * 100.;
        const int32 FirstPart = Parts.Num();
        if (FrontRoomsRoomMarkerArt::Spawn(Owner, MapRoot, MarkerLocal, Selected.yaw, false, Parts))
        {
            Entries.Add({Space->Kind, Facts, Selected, FirstPart, Parts.Num()});
            Placements.Add({Space->Id, ToPoint(Selected.cell), Selected.tile, Selected.relax, MarkerLocal, Selected.yaw});
        }
    }
}

int32 FChunkRoomMarkers::KeepOff(roomMarkers::Disc Disc)
{
    if (Entries.IsEmpty()) return 0;
    Piles.push_back(Disc);
    int32 Moved = 0;
    for (int32 Index = 0; Index < Entries.Num(); ++Index)
    {
        auto& Entry = Entries[Index];
        if (!Parts[Entry.FirstPart].IsValid()) continue;
        auto& Placement = Placements[Index];
        const std::span<const roomMarkers::Rect> Obstacles = Entry.Kind == SpaceKind::Station ?
            std::span<const roomMarkers::Rect>{} : Keepouts;
        const auto Next = RelocateForPile(Entry.Kind, Entry.Facts, Origin, Seed, Grid(Placement.Room),
            Entry.Choice, Renovations, Piles, Obstacles);
        if (!Next) continue;

        Entry.Choice = *Next;
        Placement = {Placement.Room, ToPoint(Next->cell), Next->tile, Next->relax,
            Offset + FVector(Next->local.z, Next->local.x, Next->local.y) * 100., Next->yaw};
        const FRotator Rotation(0.f, Next->yaw, 0.f);
        for (int32 Part = Entry.FirstPart; Part < Entry.EndPart; ++Part)
        {
            if (USceneComponent* Component = Parts[Part].Get())
                Component->SetRelativeLocationAndRotation(Placement.RelativeLocation, Rotation);
        }
        ++Moved;
    }
    return Moved;
}

void FChunkRoomMarkers::Destroy(AActor& Owner)
{
    for (const auto& Weak : Parts)
    {
        if (USceneComponent* Part = Weak.Get())
        {
            Owner.RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    }
    Parts.Reset();
    Entries.Reset();
    Placements.Reset();
    Keepouts.clear();
    Renovations.clear();
    Piles.clear();
}
