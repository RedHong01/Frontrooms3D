#include "FrontRoomsProceduralWorld.h"

#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsRelayRuntime.h"

#include "../../../UnrealCore/FrontRoomsRelayTraces.hpp"

namespace
{
    using namespace frontrooms::migration;
    constexpr double CentimetresPerMetre = 100.;

    FIntPoint CellPoint(GridCoord Cell) { return {Cell.x, Cell.y}; }
    relay::Point MapPlace(FVector Local)
    {
        return {float(Local.Y / CentimetresPerMetre), float(Local.Z / CentimetresPerMetre), float(Local.X / CentimetresPerMetre)};
    }
}

/** A floor's traces, the map they stand on, and what of it may change under them. */
struct FFrontRoomsRelayTraces
{
    relay::Traces Rules;
    relay::TraceMap Map;
    int32 Floor = 0;
    uint64 Plan = 0;
    GridCoord Exit;
    std::vector<GridCoord> Carved;
    TMap<FIntPoint, int32> Revisions;
};

const relay::Traces* AFrontRoomsProceduralWorld::GetRelayTraces() const
{
    return RelayTraces ? &RelayTraces->Rules : nullptr;
}

void AFrontRoomsProceduralWorld::TickRelayTraces(FVector PlayerFeet, float DeltaSeconds)
{
    if (!Rules.bRelayTraces || !Opening || !RelayLayer || IsRelayCaught()) return;
    if (!RelayTraces)
    {
        RelayTraces = MakeShared<FFrontRoomsRelayTraces>();
        auto& Map = RelayTraces->Map;
        Map.chunk = [this](GridCoord Coord) -> const ChunkSnapshot*
        {
            const auto* Shell = Chunks.Find(CellPoint(Coord));
            return Shell ? Shell->Snapshot.Get() : nullptr;
        };
        Map.built = [this](GridCoord Cell) { return RelayCellLoaded(CellPoint(Cell)) && !RelaySanctuary(CellPoint(Cell)); };
        Map.never = [this](GridCoord Cell)
        {
            const GridCoord Exit = RelayTraces->Exit;
            return RelaySanctuary(CellPoint(Cell)) || IsRunRoomCell(Cell) ||
                (FMath::Abs(Cell.x - Exit.x) <= 2 && FMath::Abs(Cell.y - Exit.y) <= 2);
        };
        Map.edge = [this](GridCoord A, GridCoord B) { return TryRuntimeEdge(CellPoint(A), CellPoint(B)).Get(EdgeKind::Wall); };
        Map.passageOpen = [](GridCoord, GridCoord) { return true; };
    }

    auto& State = *RelayTraces;
    std::vector<relay::TraceEvent> Events;
    const auto Layout = Opening->StreamingStationLayout();
    const auto Station = Layout ? std::optional(Layout->station) : std::nullopt;
    const auto* Carve = Opening->ActiveCarve();
    const auto Carved = Carve ? Carve->Touched() : std::vector<GridCoord>{};
    const GridCoord Exit = Opening->Reservation.exit ? Opening->Reservation.exit->front : Opening->Plan.layout.front;
    const uint64 Plan = GetOpeningPlanHash();
    const bool bNewFloor = State.Floor != LoadedFloor || State.Map.seed != LoadedSeed;
    if (bNewFloor) State.Rules.Reset(Events);
    const bool bMoved = !bNewFloor && (State.Plan != Plan || State.Exit != Exit);
    State.Map.seed = LoadedSeed;
    State.Map.station = Station;
    State.Floor = LoadedFloor;
    State.Exit = Exit;
    if (bMoved)
    {
        auto Touched = State.Carved;
        Touched.insert(Touched.end(), Carved.begin(), Carved.end());
        State.Rules.Replan(State.Map, State.Plan != Plan, Touched, Events);
    }
    State.Plan = Plan;
    State.Carved = Carved;

    // A chunk that comes back after a while may be another one.
    TMap<FIntPoint, int32> Revisions;
    TArray<GridCoord, TInlineAllocator<4>> Shifted;
    for (const auto& [Area, Kept] : State.Rules.Areas())
    {
        if (Area == relay::Traces::Key::Station()) continue;
        const FIntPoint Chunk = CellPoint(Area.chunk);
        const auto* Snapshot = State.Map.chunk(Area.chunk);
        const int32* Was = State.Revisions.Find(Chunk);
        if (Snapshot && Was && *Was != Snapshot->revision) Shifted.AddUnique(Area.chunk);
        if (Snapshot || Was) Revisions.Add(Chunk, Snapshot ? Snapshot->revision : *Was);
    }
    State.Revisions = MoveTemp(Revisions);
    for (const GridCoord Chunk : Shifted) State.Rules.ShiftChunk(State.Map, Chunk, Events);

    const FTransform& Transform = GetActorTransform();
    std::optional<relay::Point> Relay;
    if (RelayLayer->IsReleased()) Relay = MapPlace(Transform.InverseTransformPosition(RelayLayer->ReadRigFrame().Feet));
    State.Rules.Tick(State.Map, FMath::Min(DeltaSeconds, .1f), Relay, MapPlace(Transform.InverseTransformPosition(PlayerFeet)), Events);
    for (const auto& Event : Events)
    {
        if (Event.kind == relay::TraceEvent::Kind::Left)
            UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: left a trace on floor %d round (%.0f, %.0f) m, %d cells"),
                State.Floor, Event.at.x, Event.at.z, Event.cells);
        OnRelayTrace.Broadcast(Event);
    }
}
