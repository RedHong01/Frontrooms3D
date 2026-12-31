#include "FrontRoomsProceduralRun.h"

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralWorld.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "../../../UnrealCore/FrontRoomsRunRecords.hpp"

using namespace frontrooms::migration;
namespace RunRooms = frontrooms::migration::run_rooms;
namespace GoalC42 = frontrooms::migration::run_goal_light;

namespace
{
    constexpr float CentimetresPerMetre = 100.f;

    FVector RunAlarmWorld(const FTransform& Transform, RunRooms::AlarmPoint Point)
    {
        return Transform.TransformPosition(FVector(Point.z, Point.x, Point.y) * CentimetresPerMetre);
    }

    void EmitRunAlarm(AFrontRoomsProceduralWorld& Runtime, const RunRooms::PlainRoomFrame& Frame,
        const RunRooms::AlarmSound& Sound)
    {
        using enum RunRooms::AlarmCue;
        if (Runtime.IsRelayCaught()) return;
        const TCHAR* Event = TEXT("event:/Mechanism/Run/MainsDrop");
        switch (Sound.cue)
        {
        case MainsDrop: break;
        case TransferRelay: Event = TEXT("event:/Mechanism/Run/TransferRelay"); break;
        case Reset: Event = TEXT("event:/Mechanism/Run/Reset"); break;
        }
        FrontRoomsAudioBridge::EmitAt(Runtime.GetWorld(), Event,
            RunAlarmWorld(Runtime.GetActorTransform(), Frame.ToMap(Sound.local)));
    }
}

void FFrontRoomsProceduralRun::FFloor::RefreshBorders()
{
    if (Borders.empty())
        if (const auto* Room = Planner.Room()) RunRooms::AddPlainBorders(*Room, Borders);
}

bool AFrontRoomsProceduralWorld::WantsRunRooms() const
{
    return Rules.bRunRooms || bUseRunRooms || FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsRunRooms"));
}

void AFrontRoomsProceduralWorld::PrepareRunRooms(bool bReady)
{
    if (!WantsRunRooms())
    {
        RuntimeRunRooms.Reset();
        return;
    }
    if (!RuntimeRunRooms || RuntimeRunRooms->Seed != Seed || RuntimeRunRooms->bByFloor != Rules.bRunRooms)
        RuntimeRunRooms = MakeShared<FFrontRoomsProceduralRun>(Seed, Rules.bRunRooms);

    auto& Run = *RuntimeRunRooms;
    const int32 Number = GetOpeningFloor();
    const int32 FloorSeed = GetOpeningFloorSeed();
    if (!Run.Floor || Run.Floor->Number != Number || Run.Floor->Generator.Seed() != FloorSeed)
    {
        RunRooms::PlainSiteRules Sites;
        Sites.optIn = true;
        if (Run.bByFloor) Sites.minFloor = RunRooms::PlainSiteRules::ByFloorFrom;
        Sites.blocked = [this](GridCoord Cell) { return RunRoomBlocked(Cell); };
        Sites.movedKey = [this](GridCoord Zone) -> std::optional<GridCoord>
        {
            const auto* Carve = Opening ? Opening->ActiveCarve() : nullptr;
            MapCarveKeyMove Move;
            if (Carve && Carve->TryKeyMove(Zone, Move)) return Move.to;
            return {};
        };
        MapGenerator Generator = bUseAuthoredModules && ModuleCatalog
            ? MapGenerator(ModuleCatalog->Settings(FloorSeed), ModuleCatalog->Modules) : MapGenerator(FloorSeed);
        Run.Floor = MakeUnique<FFrontRoomsProceduralRun::FFloor>(Number, MoveTemp(Generator), Run.Deck,
            MoveTemp(Sites), [this](GridCoord Zone) { return DecidedFoilTouches(Zone); });
        Run.Floor->Planner.SetFirstSend(Run.bFirstSend);
    }
    if (Opening && bReady)
        Run.Floor->Planner.SetStart(Number == 1 ? Opening->Plan.layout.door : Opening->Reservation.startDoor);
    Run.Floor->Planner.SetReady(bReady);
    if (Opening && bReady && !Run.Floor->bWayBegun)
    {
        Run.Floor->bWayBegun = true;
        std::optional<GridCoord> Station, Front;
        if (Opening->FloorStation) Station = Opening->StationBeacon.Get(Opening->FloorStation->layout.e1In);
        if (const auto& Exit = Opening->Reservation.exit) Front = Exit->front;
        if (Run.Floor->Planner.BeginWay(RunRooms::FloorWay(Opening->Reservation.startDoor, Station, Front)))
            Run.Floor->RefreshBorders();
    }
}

bool AFrontRoomsProceduralWorld::RunRoomBlocked(GridCoord Cell) const
{
    if (!Opening) return false;
    for (int32 Y = -1; Y <= 1; ++Y)
        for (int32 X = -1; X <= 1; ++X)
            if (Opening->Reservation.IsReserved({Cell.x + X, Cell.y + Y})) return true;
    const auto Layout = Opening->StreamingStationLayout();
    if (!Layout) return false;
    const auto Station = Layout->station;
    return Layout->Protected(Cell) ||
        (Cell.x >= Station.x - 1 && Cell.x <= Station.x + Station.w &&
            Cell.y >= Station.y - 1 && Cell.y <= Station.y + Station.h);
}

TSharedPtr<TriggerDeviceBudget> AFrontRoomsProceduralWorld::RunRoomBudget() const
{
    return RuntimeRunRooms && RuntimeRunRooms->Floor ? RuntimeRunRooms->Floor->Budget : nullptr;
}

void AFrontRoomsProceduralWorld::MeetRunChunk(GridCoord Coord, int32 TierValue)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    auto& State = *RuntimeRunRooms->Floor;
    State.Planner.MeetChunk(Coord, TierValue);
    State.RefreshBorders();
}

int32 AFrontRoomsProceduralWorld::MeetRunZone(GridCoord Zone, int32 TierValue)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return TierValue;
    auto& State = *RuntimeRunRooms->Floor;
    const auto* Visit = State.Planner.MeetZone(Zone, TierValue);
    State.RefreshBorders();
    return Visit ? Visit->tier : TierValue;
}

void AFrontRoomsProceduralWorld::InstallRunBorders(MapGenerator& Generator) const
{
    if (RuntimeRunRooms && RuntimeRunRooms->Floor)
        Generator.SetRunBorderOverrides(RuntimeRunRooms->Floor->Borders);
}

void AFrontRoomsProceduralWorld::ApplyRunChunk(MapGenerator& Generator, ChunkSnapshot& Chunk) const
{
    if (RuntimeRunRooms && RuntimeRunRooms->Floor)
        if (const auto* Room = RuntimeRunRooms->Floor->Planner.Room())
            RunRooms::ApplyPlainCorridors(Generator, Chunk, std::span<const RunRooms::PlainCorridor>(Room, 1));
}

bool AFrontRoomsProceduralWorld::RunRoomArch(GridCoord A, GridCoord B, MapCarveArch& Span) const
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return false;
    const auto* Room = RuntimeRunRooms->Floor->Planner.Room();
    if (!Room || !((A == Room->outside && B == Room->cells.front()) ||
        (B == Room->outside && A == Room->cells.front()))) return false;
    Span.width = RunRooms::EntranceArchWidthMetres;
    Span.center = MapConstants::CellSizeMeters * .5f;
    return true;
}

bool AFrontRoomsProceduralWorld::RunRoomCalmTouches(GridCoord A, GridCoord B) const
{
    return RuntimeRunRooms && RuntimeRunRooms->Floor && RuntimeRunRooms->Floor->Planner.CalmTouches(A, B);
}

bool AFrontRoomsProceduralWorld::RunRoomExcludesRelayEntry(GridCoord Cell) const
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return false;
    const auto* Room = RuntimeRunRooms->Floor->Planner.Room();
    return Room && Room->ExcludesRelayEntry(Cell);
}

relay::RunGuard AFrontRoomsProceduralWorld::RelayRunGuard(GridCoord Target) const
{
    if (!Rules.bRunRooms || !RuntimeRunRooms || !RuntimeRunRooms->Floor) return {};
    return {RuntimeRunRooms->Floor->Planner.Room(), Target};
}

void AFrontRoomsProceduralWorld::LatchRunRoomFirstSend(bool bSent)
{
    if (!RuntimeRunRooms || !bSent) return;
    RuntimeRunRooms->bFirstSend = true;
    if (RuntimeRunRooms->Floor) RuntimeRunRooms->Floor->Planner.SetFirstSend(true);
}

void AFrontRoomsProceduralWorld::MarkRunRoomMet(GridCoord Cell)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    auto& Planner = RuntimeRunRooms->Floor->Planner;
    const auto* Room = Planner.Room();
    if (!Room) return;
    if (Planner.MarkPlayerMet(Cell, IsRunRoomBuilt()))
        UE_LOG(LogTemp, Display, TEXT("FrontRooms Run!: met %d-cell room on floor %d at %d,%d."),
            int32(Room->cells.size()), GetOpeningFloor(), Cell.x, Cell.y);
}

bool AFrontRoomsProceduralWorld::IsRunRoomBuilt() const
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return false;
    const auto* Room = RuntimeRunRooms->Floor->Planner.Room();
    return Room && Chunks.Contains(FIntPoint(Room->chunkA.x, Room->chunkA.y)) &&
        Chunks.Contains(FIntPoint(Room->chunkB.x, Room->chunkB.y));
}

bool AFrontRoomsProceduralWorld::IsRunRoomCell(GridCoord Cell) const
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return false;
    const auto* Room = RuntimeRunRooms->Floor->Planner.Room();
    return Room && Room->Contains(Cell);
}

bool AFrontRoomsProceduralWorld::IsRunGoalEdge(const FFrontRoomsDoorEdgeKey& Edge) const
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return false;
    const auto* Room = RuntimeRunRooms->Floor->Planner.Room();
    if (!Room) return false;
    const auto A = Room->Goal(), B = Room->beyond;
    return Edge == FFrontRoomsDoorEdgeKey{{FMath::Min(A.x,B.x),FMath::Min(A.y,B.y)}, A.x == B.x};
}

void AFrontRoomsProceduralWorld::SyncRunRoomRig()
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    const bool bBuilt = IsRunRoomBuilt();
    Floor.AlarmRig.SetBuilt(bBuilt, Floor.Alarm.tripped, FrontRoomsProceduralLighting::GetReduceFlashing());
    if (!bBuilt)
    {
        if (Floor.Art.IsBuilt()) Floor.Art.Clear();
        Floor.GoalLight.Clear();
        FrontRoomsRunPost::Remove(Floor.Grade);
        WallRows.SetRunAmbient(FLinearColor::Transparent);
    }
}

void AFrontRoomsProceduralWorld::SyncRunRoomArt()
{
    if (!IsRunRoomBuilt()) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    const auto* Room = Floor.Planner.Room();
    if (Floor.Art.IsBuilt()) return;
    const auto A = Room->Goal(), B = Room->beyond;
    const FFrontRoomsDoorEdgeKey Key{{FMath::Min(A.x, B.x), FMath::Min(A.y, B.y)}, A.x == B.x};
    const auto* Door = FindLoadedDoor(Key);
    if (!Door) return;
    const RunRooms::PlainRoomFrame Frame(*Room);
    const FTransform Transform = GetActorTransform();
    const FVector Hinge = Transform.InverseTransformPosition(Door->GetVisualPivotWorldLocation()) / CentimetresPerMetre;
    const int32 LatchSide = Frame.ToLocal({float(Hinge.Y), float(Hinge.Z), float(Hinge.X)}).x > 0.f ? -1 : 1;
    if (!Floor.Art.Build(*this, *SceneRoot, Frame, LatchSide))
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms Run!: could not load the authored strip and alarm tell kits."));
        return;
    }
    const FTransform MapUnits = FTransform::Identity;
    const FVector RunStart = RunAlarmWorld(MapUnits, Frame.ToMap({0.f, 0.f, 0.f}));
    const FVector RunForward = RunAlarmWorld(MapUnits, Frame.ToMap({0.f, 0.f, 1.f})) - RunStart;
    const FTransform RunPose(FRotationMatrix::MakeFromXZ(RunForward, FVector::UpVector).ToQuat(), RunStart);
    Floor.Grade = FrontRoomsRunPost::Attach(*this, *SceneRoot, RunPose, Frame.Length() * CentimetresPerMetre,
        RunRooms::EntranceArchWidthMetres * CentimetresPerMetre * .5f);
    const auto Emitter = GoalC42::Plan(Frame,Floor.Generator.ZoneOf(Room->beyond).theme,Room->beyondHeight);
    Floor.GoalLight.Mount(*this,*SceneRoot,Emitter);
    Floor.GoalLight.Update(GoalC42::Weight(Frame,Floor.Player,std::nullopt));
    Floor.Art.Update(Transform, Frame, Floor.AlarmRig, Floor.Player, GetWorld()->GetTimeSeconds(), 0.f,
        FrontRoomsProceduralLighting::GetReduceFlashing());
}

bool AFrontRoomsProceduralWorld::IsRunSideDoorHit(const UPrimitiveComponent* Hit) const
{
    return RuntimeRunRooms && RuntimeRunRooms->Floor &&
        RuntimeRunRooms->Floor->Art.SideLocks.ContainsByPredicate([Hit](const FFrontRoomsRunSideLock& Door) { return Door.Matches(Hit); });
}

bool AFrontRoomsProceduralWorld::TryRunSideDoorUse(const UPrimitiveComponent* Hit)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor || !Hit) return false;
    auto* Door = RuntimeRunRooms->Floor->Art.SideLocks.FindByPredicate(
        [Hit](const FFrontRoomsRunSideLock& Lock) { return Lock.Matches(Hit); });
    if (!Door) return false;
    RattleRunSideDoor(*Door);
    return true;
}

void AFrontRoomsProceduralWorld::RattleRunSideDoor(FFrontRoomsRunSideLock& Door)
{
    if (!Door.Try(GetWorld()->GetTimeSeconds())) return;
    const FVector Point = Door.LockWorld();
    RecordPhoneLockedDoor(Point);
    FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Mechanism/Door/Locked"), Point);
    RelayLayer->ReportNoise(Point, relay::NoiseKind::Rattle);
    RelayLayer->ReportDisturbance(relay::Disturbance::Rattle, Point);
    NotifyPlayerDoorLocked(Point, true);
}

void AFrontRoomsProceduralWorld::TickRunSideDoorContact(FVector Feet, FVector Step, bool bDeliberate, bool bSlow)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    const double Now = GetWorld()->GetTimeSeconds();
    for (auto& Door : RuntimeRunRooms->Floor->Art.SideLocks)
    {
        if (!Door.StepContact(Now, Feet, Step, bDeliberate)) continue;
        if (bSlow) NotifyPlayerDoorLocked(Door.LockWorld(), false);
        else RattleRunSideDoor(Door);
        bDeliberate = false;
    }
}

void AFrontRoomsProceduralWorld::WarnRunRoom(GridCoord Player, int32 Stage, bool bReduceFlashing)
{
    if (!IsRunRoomCell(Player) || !IsRunRoomBuilt()) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    if (Floor.AlarmRig.State() == RunRooms::AlarmRigState::Armed)
        Floor.Art.Warn(Stage, bReduceFlashing);
}

void AFrontRoomsProceduralWorld::TickRunRoomAlarm(FVector PlayerFeet)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor || IsRelayCaught()) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    const auto* Room = Floor.Planner.Room();
    if (!Room) return;

    const FVector Local = GetActorTransform().InverseTransformPosition(PlayerFeet) / CentimetresPerMetre;
    if (Local.ContainsNaN()) return;
    Floor.Player = RunRooms::AlarmPoint{float(Local.Y), float(Local.Z), float(Local.X)};
    MarkRunRoomMet(RunRooms::PlainRoomFrame::CellAt(*Floor.Player));
    const RunRooms::PlainRoomFrame Frame(*Room);
    if (!Floor.Alarm.Observe(*Room, Frame, *Floor.Player, Floor.AlarmRig.IsBuilt(), GetWorld()->GetTimeSeconds())) return;

    const FVector Device = RunAlarmWorld(GetActorTransform(), Frame.Device());
    RelayLayer->ReportNoise(Device, relay::NoiseKind::Device);
    RelayLayer->ReportDevice(Device, TEXT("run"));
    Floor.AlarmRig.Trip({Frame.cells}, FrontRoomsProceduralLighting::GetReduceFlashing(),
        [this, &Frame](const RunRooms::AlarmSound& Sound) { EmitRunAlarm(*this, Frame, Sound); });
    UE_LOG(LogTemp, Display, TEXT("FrontRooms Run!: alarm %d on floor %d from the %s at %s."),
        Floor.Alarm.trips, GetOpeningFloor(), Floor.Alarm.fromGoal ? TEXT("goal") : TEXT("entrance"), *Device.ToString());
    LearnRule(run_records::Rule::RunRoomRingsAlarm);
}

void AFrontRoomsProceduralWorld::AdvanceRunRoomAlarm(float DeltaSeconds)
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    const auto* Room = Floor.Planner.Room();
    if (!Room || !Floor.AlarmRig.IsBuilt()) return;
    const RunRooms::PlainRoomFrame Frame(*Room);
    const bool bReduced = FrontRoomsProceduralLighting::GetReduceFlashing();
    const bool bWasArmed = Floor.AlarmRig.State() == RunRooms::AlarmRigState::Armed;
    for (auto& Door : Floor.Art.SideLocks) Door.Advance(DeltaSeconds);
    Floor.AlarmRig.Advance({Frame.cells}, DeltaSeconds,
        [this, &Frame](const RunRooms::AlarmSound& Sound) { EmitRunAlarm(*this, Frame, Sound); });
    Floor.Art.Update(GetActorTransform(), Frame, Floor.AlarmRig, Floor.Player, GetWorld()->GetTimeSeconds(),
        bWasArmed ? DeltaSeconds : 0.f, bReduced);
    if (FrontRoomsRunD9::PrototypeEnabled())
    {
        namespace D9 = frontrooms::migration::run_d9;
        const RunRooms::PlainAlarmLayout Layout{Frame.cells};
        const auto Weights = D9::Levels(Layout,Floor.AlarmRig.State(),Floor.AlarmRig.DisplayTime(Layout),
            Floor.AlarmRig.Reduced(),D9::Look::Pulse);
        WallRows.SetRunAmbient(FLinearColor(Weights.white,Weights.heads,Weights.red ? 1.f : 0.f,1.f));
    }
    if (Floor.GoalLight.GetLight())
    {
        float FarLevel = GoalC42::NoLamp;
        if (Floor.Player)
        {
            const auto Cells = GoalC42::FarCells(*Room);
            const auto LampAt = [this](GridCoord At)
            {
                const auto Chunk = MapGenerator::ChunkOf(At);
                const FIntPoint Cell(At.x,At.y);
                const auto* Loaded = Chunks.Find(FIntPoint(Chunk.x,Chunk.y));
                if (!Loaded) return GoalC42::NoLamp;
                const auto* Fixture = Loaded->Lighting.Fixtures.FindByPredicate([Cell](const auto& Item)
                {
                    return Item.Cell == Cell;
                });
                return Fixture ? Fixture->Level() : GoalC42::NoLamp;
            };
            FarLevel = GoalC42::FarLampLevel(*Room,*Floor.Player,{LampAt(Cells[0]),LampAt(Cells[1])});
        }
        Floor.GoalLight.Update(GoalC42::Weight(Frame,Floor.Player,FarLevel));
    }
}

void AFrontRoomsProceduralWorld::ResetRunRoomAlarm()
{
    if (!RuntimeRunRooms || !RuntimeRunRooms->Floor) return;
    auto& Floor = *RuntimeRunRooms->Floor;
    const auto* Room = Floor.Planner.Room();
    if (!Room) return;
    const std::optional<GridCoord> PlayerCell = Floor.Player
        ? std::optional<GridCoord>(RunRooms::PlainRoomFrame::CellAt(*Floor.Player)) : std::nullopt;
    if (!Floor.Alarm.Rearm(*Room, PlayerCell)) return;
    const RunRooms::PlainRoomFrame Frame(*Room);
    const RunRooms::PlainAlarmLayout Layout{Frame.cells};
    Floor.AlarmRig.Rearm(Layout, Floor.Player && Layout.AnimatesReset(Frame, *Floor.Player),
        [this, &Frame](const RunRooms::AlarmSound& Sound) { EmitRunAlarm(*this, Frame, Sound); },
        FrontRoomsProceduralLighting::GetReduceFlashing());
    UE_LOG(LogTemp, Display, TEXT("FrontRooms Run!: rearmed after Relay Away on floor %d."), GetOpeningFloor());
}
