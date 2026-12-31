#include "FrontRoomsProceduralWayfinding.h"

#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStreamedDoor.h"
#include "../../../UnrealCore/FrontRoomsRelayAcoustics.hpp"
#include "../../../UnrealCore/FrontRoomsStationBeaconRoute.hpp"
#include "../../../UnrealCore/FrontRoomsWayfindingPressure.hpp"

using namespace frontrooms::migration;
namespace Way = frontrooms::migration::wayfinding;

namespace
{
    FIntPoint Point(GridCoord Cell) { return {Cell.x, Cell.y}; }

    GridCoord MapCell(FVector Local)
    {
        constexpr double Tile = MapConstants::CellSizeMeters * 100.;
        return {FMath::FloorToInt32(Local.Y / Tile), FMath::FloorToInt32(Local.X / Tile)};
    }

    FFrontRoomsDoorEdgeKey DoorKey(GridCoord A, GridCoord B)
    {
        return {{FMath::Min(A.x, B.x), FMath::Min(A.y, B.y)}, A.x == B.x};
    }

    uint8 DoorCost(const AFrontRoomsStreamedDoor* Door, const FFrontRoomsStreamedDoorRest* Rest)
    {
        if (Door && (Door->IsBroken() || Door->IsPassable())) return 0;
        if (!Door && Rest && Rest->bBroken) return 0;
        const bool bAjar = Door ? Door->IsRelayAjar() || Door->GetDoorOpenAngle() > 0.f :
            Rest && (Rest->bRelayAjar || Rest->Angle > 0.f);
        return static_cast<uint8>(bAjar ? Way::AjarOpening : Way::ShutOpening);
    }

    struct FStationWall
    {
        GridCoord Cell;
        int32 Direction = INDEX_NONE;
    };

    FStationWall StationWall(const RoomModuleData* Module, const StartGroupLayout& Layout)
    {
        if (!Module) return {Layout.e1In, INDEX_NONE};
        for (const ModuleMarker& Marker : Module->markers)
        {
            if (Marker.kind != ModuleMarkerKind::StationBeacon) continue;
            const float Size = MapConstants::CellSizeMeters;
            const GridCoord Cell{FMath::FloorToInt32((Layout.station.x * Size + Marker.x) / Size),
                FMath::FloorToInt32((Layout.station.y * Size + Marker.z) / Size)};
            const int32 X = FMath::Clamp(FMath::FloorToInt32(Marker.x / Size), 0, Module->width - 1);
            const int32 Y = FMath::Clamp(FMath::FloorToInt32(Marker.z / Size), 0, Module->depth - 1);
            const double Radians = FMath::DegreesToRadians(static_cast<double>(Marker.yaw));
            const double BackX = -FMath::Sin(Radians);
            const double BackY = -FMath::Cos(Radians);
            const double Square = FMath::Cos(FMath::DegreesToRadians(10.));
            const double Gap[] = {(X + 1) * Size - Marker.x, (Y + 1) * Size - Marker.z,
                Marker.x - X * Size, Marker.z - Y * Size};
            for (int32 Side = 0; Side < 4; ++Side)
            {
                const GridCoord Dir = Way::Directions[Side];
                if (BackX * Dir.x + BackY * Dir.y >= Square)
                    return {Cell, Gap[Side] <= 1. ? Side : INDEX_NONE};
            }
            return {Cell, INDEX_NONE};
        }
        return {Layout.e1In, INDEX_NONE};
    }

    template<class Key, class Value>
    bool SameMap(const TMap<Key, Value>& A, const TMap<Key, Value>& B)
    {
        if (A.Num() != B.Num()) return false;
        for (const auto& Item : A)
        {
            const Value* Match = B.Find(Item.Key);
            if (!Match || *Match != Item.Value) return false;
        }
        return true;
    }
}

struct FFrontRoomsProceduralWayfinding
{
    FFrontRoomsWayfindingFrame Frame;
    TWeakPtr<FFrontRoomsOpeningState> Run;
    TUniquePtr<MapGenerator> Frontier;
    Way::PressureRoute Pressure;
    relay::PathField RelayDistances{relay::PlayerFieldCap};
    std::optional<GridCoord> RelayDistanceRoot;
    uint64 RelayDistanceRevision = 0;
    TMap<FIntPoint, TSharedPtr<const ChunkSnapshot>> Snapshots, NextSnapshots;
    TMap<FFrontRoomsDoorEdgeKey, uint8> Doors, NextDoors;
    TMap<FFrontRoomsDoorEdgeKey, bool> Windows, NextWindows;
    std::optional<RoomModuleData> FirstStation;
    std::optional<GridCoord> Exit;
    std::optional<GridCoord> BeaconListener;
    std::optional<Way::BeaconPath> BeaconPath;
    uint64 BeaconBuild = 0;
    uint64 CarveIdentity = 0;
    int32 GenerationRevision = INDEX_NONE;
    int32 Tier = INDEX_NONE;
    bool bReadFirstStation = false;
    bool bStartCleared = false;
    bool bReceptionKey = false;
    bool bStairKey = false;
};

const FFrontRoomsWayfindingFrame* AFrontRoomsProceduralWorld::RefreshWayfinding(FVector PlayerFeet)
{
    if (!Opening || !bUseReceptionOpening || !bHasActiveChunk || !bLoadedAuthoredModules || !ModuleCatalog) return nullptr;

    const bool bNewRun = !WayfindingState || WayfindingState->Run.Pin() != Opening;
    if (bNewRun)
    {
        WayfindingState = MakeShared<FFrontRoomsProceduralWayfinding>();
        WayfindingState->Run = Opening;
        auto* State = WayfindingState.Get();
        auto& Map = State->Frame.Map;
        Map.isReserved = [this](GridCoord Cell)
        {
            if (!Opening) return false;
            if (Opening->Reservation.IsReserved(Cell)) return true;
            if (Opening->Floor != 1) return false;
            const auto& Layout = Opening->Plan.layout;
            return Opening->InFirstFloorStartStrip(Cell) || (ExitInteraction->IsActive() && Cell == Layout.exit);
        };
        Map.isBuilt = [this, State](GridCoord Cell)
        {
            return !State->Frame.Map.isReserved(Cell) && LoadedChunkSnapshot(Point(Cell)) != nullptr;
        };
        Map.chunk = [this](GridCoord Coord) -> const ChunkSnapshot*
        {
            const auto* Shell = Chunks.Find(Point(Coord));
            return Shell ? Shell->Snapshot.Get() : nullptr;
        };
        Map.edge = [this](GridCoord A, GridCoord B)
        {
            if (FMath::Abs(B.x - A.x) + FMath::Abs(B.y - A.y) != 1) return EdgeKind::Wall;
            const auto Key = DoorKey(A, B);
            if (const auto* Snapshot = LoadedChunkSnapshot(Key.Cell))
            {
                const auto Origin = MapGenerator::Cell(Snapshot->coord, 0, 0);
                const int32 Index = LocalIndex(Key.Cell.X - Origin.x, Key.Cell.Y - Origin.y);
                return Key.bNorth ? Snapshot->north[Index] : Snapshot->east[Index];
            }
            const FIntPoint Other = Key.Cell + (Key.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0));
            if (const auto* Snapshot = LoadedChunkSnapshot(Other))
            {
                const auto Origin = MapGenerator::Cell(Snapshot->coord, 0, 0);
                return Key.bNorth ? Snapshot->south[Other.X - Origin.x] : Snapshot->west[Other.Y - Origin.y];
            }
            return EdgeKind::Wall;
        };
        Map.frontierEdge = [State](GridCoord Built, GridCoord Unbuilt)
        {
            return Way::FrontierEdgeOf(*State->Frontier, State->Frame.Map, Built, Unbuilt);
        };
        Map.crossing = [this, State](GridCoord A, GridCoord B)
        {
            const auto& Topology = State->Frame.Map;
            const auto Kind = Topology.edge(A, B);
            if (Topology.isReserved(A) || Topology.isReserved(B)) return Way::Crossing{Kind, Way::Infinity};
            if (Kind != EdgeKind::Door) return Way::WalkingCost(Kind, 0.f, false);
            const auto Key = DoorKey(A, B);
            const auto* Door = FindLoadedDoor(Key);
            const bool bKeyHeld = (Reception->IsReceptionDoor(Key) && Reception->HasKey()) ||
                (ExitInteraction->IsExitDoor(Key) && ExitInteraction->HasStairKey());
            const bool bLockedAgainst = Door && Door->IsOpeningLocked() && !bKeyHeld;
            return Way::WalkingCost(Kind, DoorCost(Door, DoorRest.Find(Key)), bLockedAgainst);
        };
        State->Frame.PassageOpen = [this, State](GridCoord A, GridCoord B)
        {
            const auto& Topology = State->Frame.Map;
            if (!Topology.isBuilt(A) || !Topology.isBuilt(B)) return false;
            const auto Kind = Topology.edge(A, B);
            if (Kind == EdgeKind::Open || Kind == EdgeKind::Arch) return true;
            const auto Key = DoorKey(A, B);
            if (Kind == EdgeKind::Window) return IsWindowOpen(Key);
            if (Kind != EdgeKind::Door) return false;
            if (const auto* Door = FindLoadedDoor(Key)) return Door->IsPassable();
            if (const auto* Rest = DoorRest.Find(Key))
                return Rest->bBroken || Rest->Angle >= AFrontRoomsStreamedDoor::PassableDegrees;
            return false;
        };
        State->Frame.BuildPressure = [this, State](GridCoord RelayCell, GridCoord Player)
        {
            const auto& Frame = State->Frame;
            if (State->RelayDistanceRoot != RelayCell || State->RelayDistanceRevision != Frame.TopologyRevision)
            {
                State->RelayDistanceRoot = RelayCell;
                State->RelayDistanceRevision = Frame.TopologyRevision;
                State->RelayDistances.Build(RelayCell, {}, Frame.Map.isBuilt,
                    [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); });
            }
            const auto* BreakingDoor = GetRelayBreakingDoor();
            State->Pressure.Build(Frame.Calm, Frame.Map, RelayCell, Player,
                [State](GridCoord Cell) { return State->RelayDistances.At(Cell).metres; },
                [this, BreakingDoor](GridCoord A, GridCoord B)
                {
                    const auto Key = DoorKey(A, B);
                    const auto* Door = FindLoadedDoor(Key);
                    return Door && Door != BreakingDoor && !Door->IsBroken() && !ExitInteraction->IsExitDoor(Key);
                });
        };
        State->Frame.PressureValid = [State]
        {
            return State->Pressure.Valid(State->Frame.Calm);
        };
        State->Frame.ChaseDirection = [State](GridCoord Cell)
        {
            return State->Pressure.ChaseDirection(State->Frame.Calm, Cell);
        };
        State->Frame.StepAllowed = [State](GridCoord Cell, int Direction)
        {
            return State->Pressure.StepAllowed(State->Frame.Calm, Cell, Direction);
        };
    }

    auto& State = *WayfindingState;
    auto& Frame = State.Frame;
    const bool bNewFloor = bNewRun || Frame.Floor != LoadedFloor || Frame.Seed != LoadedSeed;
    Frame.bFloorChanged = bNewFloor;
    Frame.Floor = LoadedFloor;
    Frame.Seed = LoadedSeed;
    if (bNewFloor)
    {
        Frame.Calm.ClearStation();
        Frame.Calm.ResetHysteresis();
    }

    const auto* Carve = Opening->ActiveCarve();
    const uint64 Identity = Opening->Floor == 1 ? Opening->Plan.hash :
        Opening->FloorStation ? Opening->FloorStation->hash : 0;
    const bool bNewCarve = bNewFloor || State.CarveIdentity != Identity;
    if (bNewCarve || !State.Frontier)
    {
        State.CarveIdentity = Identity;
        State.Frontier = MakeUnique<MapGenerator>(ModuleCatalog->Settings(LoadedSeed), ModuleCatalog->Modules);
        if (Carve) Carve->InstallBorders(*State.Frontier);
    }

    State.NextSnapshots.Reset();
    for (const auto& Item : Chunks)
        if (Item.Value.Snapshot) State.NextSnapshots.Add(Item.Key, Item.Value.Snapshot);
    State.NextDoors.Reset();
    for (const auto& Item : LoadedDoors)
        if (const auto* Door = Item.Value.Get())
            State.NextDoors.Add(Item.Key, DoorCost(Door, nullptr) | (Door->IsOpeningLocked() ? 16 : 0) |
                (Door->IsBroken() ? 32 : 0) | (Door->IsPassable() ? 64 : 0));

    State.NextWindows.Reset();
    for (const auto& Item : LoadedWindows)
        State.NextWindows.Add(Item.Key, IsWindowOpen(Item.Key));

    const bool bReceptionKey = Reception->HasKey();
    const bool bStairKey = ExitInteraction->IsStairKeyTaken();
    const bool bStartCleared = Opening->Reservation.startAreaCleared;
    const bool bRevision = bNewCarve || State.GenerationRevision != LoadedRevision || State.Tier != LoadedTier ||
        !SameMap(State.NextSnapshots, State.Snapshots) || !SameMap(State.NextDoors, State.Doors) ||
        !SameMap(State.NextWindows, State.Windows) ||
        State.bStartCleared != bStartCleared || State.bReceptionKey != bReceptionKey || State.bStairKey != bStairKey;
    if (bRevision)
    {
        ++Frame.TopologyRevision;
        Swap(State.Snapshots, State.NextSnapshots);
        Swap(State.Doors, State.NextDoors);
        Swap(State.Windows, State.NextWindows);
        State.GenerationRevision = LoadedRevision;
        State.Tier = LoadedTier;
        State.bStartCleared = bStartCleared;
        State.bReceptionKey = bReceptionKey;
        State.bStairKey = bStairKey;
    }

    std::optional<GridCoord> Exit;
    if (ExitInteraction->IsActive())
    {
        if (Opening->Floor == 1) Exit = Opening->Plan.layout.exit;
        else if (Opening->PlannedExit) Exit = Opening->PlannedExit->stair.exit;
    }
    if (!bNewFloor && (State.Exit != Exit || bNewCarve)) Frame.Calm.ResetHysteresis();
    State.Exit = Exit;
    Frame.Calm.SetExit(Exit);

    const bool bFirst = Opening->Floor == 1;
    if (bFirst && !State.bReadFirstStation)
    {
        State.bReadFirstStation = true;
        FFrontRoomsStationEnvironmentData Source;
        FString Error;
        if (FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Source, Error) &&
            !Source.Catalog.Modules.empty())
            State.FirstStation = MoveTemp(Source.Catalog.Modules.front());
        else
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms wayfinding could not load the authored station marker: %s"), *Error);
    }
    std::optional<GridCoord> StationTarget;
    int32 StationSide = INDEX_NONE;
    if (bFirst || Opening->FloorStation)
    {
        const auto* Module = bFirst ? State.FirstStation ? &*State.FirstStation : nullptr : &Opening->FloorStation->module;
        const auto& Layout = bFirst ? Opening->Plan.layout : Opening->FloorStation->layout;
        const auto Station = StationWall(Module, Layout);
        StationTarget = Station.Cell;
        if (Station.Direction != INDEX_NONE)
        {
            const auto Next = Way::Next(Station.Cell, Station.Direction);
            if ((LoadedChunkSnapshot(Point(Station.Cell)) || LoadedChunkSnapshot(Point(Next))) &&
                Frame.Map.edge(Station.Cell, Next) == EdgeKind::Wall)
                StationSide = Station.Direction;
        }
    }
    Frame.Calm.SetStation(StationTarget, StationSide);
    Frame.Calm.SetStationKeyTaken(StationTarget.has_value() && bStairKey);

    const FTransform& Transform = GetActorTransform();
    Frame.Player = MapCell(Transform.InverseTransformPosition(PlayerFeet));
    Frame.Focus = MapCell(Transform.InverseTransformPosition(LastFocus));
    Frame.bWide = LoadedRadius > Way::MaxBuildRadius;
    Frame.bRebuilt = Frame.Calm.Refresh(Frame.Map, Frame.Focus, Frame.TopologyRevision);
    Frame.bCaught = IsRelayCaught();
    Frame.Relay.reset();
    Frame.RelayState = EFrontRoomsRelayRigState::Dormant;
    Frame.WarningStage = 0;
    Frame.bLockingOn = false;
    Frame.bLockedOn = false;
    if (RelayLayer && RelayLayer->ReadDirector().armed)
    {
        const auto& Rig = RelayLayer->ReadRigFrame();
        Frame.RelayState = RelayLayer->ReadDirector().onMap ? Rig.State : EFrontRoomsRelayRigState::Away;
        if (RelayLayer->IsReleased())
        {
            Frame.Relay = MapCell(Transform.InverseTransformPosition(Rig.Feet));
            Frame.WarningStage = Rig.WarnStage;
            Frame.bLockingOn = Rig.bLockingOn;
            Frame.bLockedOn = Rig.bLockedOn;
        }
    }
    return &Frame;
}

const FFrontRoomsWayfindingFrame* AFrontRoomsProceduralWorld::ReadWayfinding() const
{
    return WayfindingState && WayfindingState->Run.Pin() == Opening && WayfindingState->Frame.Floor == LoadedFloor &&
        WayfindingState->Frame.Seed == LoadedSeed ? &WayfindingState->Frame : nullptr;
}

bool AFrontRoomsProceduralWorld::ReadStationBeacon(FVector Listener, FFrontRoomsStationBeaconPath& Result) const
{
    if (!WayfindingState || WayfindingState->Run.Pin() != Opening ||
        WayfindingState->Frame.Floor != LoadedFloor || ExitInteraction->IsStairKeyTaken()) return false;

    auto& State = *WayfindingState;
    const auto Cell = MapCell(GetActorTransform().InverseTransformPosition(Listener));
    const auto Build = State.Frame.Calm.BuildNumber();
    if (State.BeaconListener != Cell || State.BeaconBuild != Build)
    {
        State.BeaconListener = Cell;
        State.BeaconBuild = Build;
        State.BeaconPath = Way::ReadBeaconPath(State.Frame.Calm, State.Frame.Map, Cell);
    }
    const auto& Path = State.BeaconPath;
    if (!Path) return false;
    Result = {Path->metres, Path->shutOpenings, FVector::ZeroVector};
    if (const auto& Portal = Path->portal)
    {
        if (Portal->across)
            Result.FirstPortal = RelayCrossingPoint(Point(Portal->cell), Point(*Portal->across));
        else
        {
            constexpr double Size = MapConstants::CellSizeMeters * 100.;
            Result.FirstPortal = GetActorTransform().TransformPosition(
                FVector((Portal->cell.y + .5) * Size, (Portal->cell.x + .5) * Size, 0.));
        }
    }
    return true;
}

void AFrontRoomsProceduralWorld::ResetWayfinding()
{
    WayfindingState.Reset();
}
