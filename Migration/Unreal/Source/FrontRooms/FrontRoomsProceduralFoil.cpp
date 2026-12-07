#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsEnvironmentAudio.h"

#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsRelayRuntime.h"
#include "../../../UnrealCore/FrontRoomsFoil.hpp"

namespace
{
    using namespace frontrooms::migration;

    GridCoord ToGrid(FIntPoint Cell) { return {Cell.X, Cell.Y}; }

    GridCoord OtherCell(const FFrontRoomsDoorEdgeKey& Key)
    {
        return {Key.Cell.X + (Key.bNorth ? 0 : 1), Key.Cell.Y + (Key.bNorth ? 1 : 0)};
    }

    bool InRing(CellRect Rect, GridCoord Cell)
    {
        return Rect.w > 0 && Rect.h > 0 && Cell.x >= Rect.x - 1 && Cell.y >= Rect.y - 1
            && Cell.x <= Rect.x + Rect.w && Cell.y <= Rect.y + Rect.h;
    }
}

struct AFrontRoomsProceduralWorld::FRuntimeFoil
{
    MapGenerator Generator;
    TSharedPtr<TriggerDeviceBudget> Budget;
    FoilAllocator Allocator;
    TMap<FIntPoint, int32> ZoneTiers;

    int32 Floor;
    bool bRunBudget;

    FRuntimeFoil(MapGenerator&& InGenerator, int32 InFloor, FoilQueries Queries, TSharedPtr<TriggerDeviceBudget> InBudget)
        : Generator(MoveTemp(InGenerator)), Budget(InBudget ? InBudget :
            TSharedPtr<TriggerDeviceBudget>(MakeShared<TriggerDeviceBudget>(Generator.Seed()))),
          Allocator(Generator, *Budget, {}, MoveTemp(Queries)), Floor(InFloor), bRunBudget(InBudget.IsValid())
    {
    }

    void Meet(GridCoord Zone, int32 Tier)
    {
        const FIntPoint Key(Zone.x, Zone.y);
        if (!ZoneTiers.Contains(Key)) ZoneTiers.Add(Key, FMath::Max(1, Tier));
    }
};

void AFrontRoomsProceduralWorld::PrepareFoil()
{
    if (!bUseFoiledWindows)
    {
        FoilRun.Reset();
        return;
    }

    const auto SharedBudget = RunRoomBudget();
    if (!FoilRun || FoilRun->Floor != LoadedFloor || FoilRun->Generator.Seed() != LoadedSeed ||
        FoilRun->bRunBudget != SharedBudget.IsValid() || (SharedBudget && FoilRun->Budget != SharedBudget))
    {
        FoilQueries Queries;
        Queries.walled = [this](GridCoord Cell) { return FoilWalled(Cell); };
        Queries.blocked = [this](GridCoord Cell) { return FoilBlocked(Cell); };
        Queries.zoneTier = [this](GridCoord Zone)
        {
            FoilRun->Meet(Zone, MeetRunZone(Zone, GetLiveTier()));
            return FoilRun->ZoneTiers.FindChecked(FIntPoint(Zone.x, Zone.y));
        };
        MapGenerator Generator = bLoadedAuthoredModules ? MapGenerator(ModuleCatalog->Settings(LoadedSeed), ModuleCatalog->Modules)
            : MapGenerator(LoadedSeed);
        if (SharedBudget) Queries.calmTouches = [this](GridCoord A, GridCoord B) { return RunRoomCalmTouches(A, B); };
        FoilRun = MakeShared<FRuntimeFoil>(MoveTemp(Generator), LoadedFloor, MoveTemp(Queries), SharedBudget);
        if (Opening) FoilRun->Allocator.SetStart(LoadedFloor == 1 ? Opening->Plan.layout.door : Opening->Reservation.startDoor);
        FoilRun->Allocator.SetReady(true);
    }

    if (const auto* Carve = Opening ? Opening->ActiveCarve() : nullptr)
        Carve->InstallBorders(FoilRun->Generator);
    else FoilRun->Generator.SetBorderOverrides({});
    InstallRunBorders(FoilRun->Generator);
}

void AFrontRoomsProceduralWorld::RecordFoilZones(const ChunkSnapshot& Chunk)
{
    if (!FoilRun) return;
    FoilRun->Meet(Chunk.ownZone.id, Chunk.tier);
    for (const GridCoord Zone : Chunk.zone) FoilRun->Meet(Zone, Chunk.tier);
}

bool AFrontRoomsProceduralWorld::FoilWalled(GridCoord Cell) const
{
    if (!Opening) return false;
    const auto& Reservation = Opening->Reservation;
    if (LoadedFloor == 1 && Opening->InFirstFloorStartStrip(Cell)) return true;
    return Reservation.startArea.Contains(Cell.x, Cell.y) || Reservation.IsExit(Cell);
}

bool AFrontRoomsProceduralWorld::FoilBlocked(GridCoord Cell) const
{
    if (!Opening) return false;
    for (int32 Y = -1; Y <= 1; ++Y)
        for (int32 X = -1; X <= 1; ++X)
            if (FoilWalled({Cell.x + X, Cell.y + Y})) return true;
    if (Opening->Reservation.exit && Cell == Opening->Reservation.exit->front) return true;
    if (LoadedFloor == 1)
    {
        const auto& Layout = Opening->Plan.layout;
        return Layout.Protected(Cell) || InRing(Layout.station, Cell) || Opening->InFirstFloorStartStrip(Cell);
    }
    if (!Opening->FloorStation) return false;
    const auto& Station = *Opening->FloorStation;
    return Station.layout.Protected(Cell) || InRing(Station.layout.station, Cell) ||
        Station.layout.InStrip(Cell) || std::find(Station.walk.begin(), Station.walk.end(), Cell) != Station.walk.end();
}

bool AFrontRoomsProceduralWorld::DecidedFoilTouches(GridCoord Zone) const
{
    return FoilRun && FoilRun->Budget == RunRoomBudget() && FoilRun->Allocator.Touches(Zone);
}

void AFrontRoomsProceduralWorld::PlanRunWindowFoil(const FFrontRoomsDoorEdgeKey& Key)
{
    if (!FoilRun) return;
    InstallRunBorders(FoilRun->Generator);
    const GridCoord A = ToGrid(Key.Cell);
    if (FoilRun->Allocator.IsActiveFoil(A, OtherCell(Key)))
    {
        // A west/south perimeter actor can predate the canonical edge's decision.
        // A window the player has already changed keeps its existing state.
        if (auto* Window = LoadedWindows.FindRef(Key).Get(); IsValid(Window) &&
            !Window->ActorHasTag(TEXT("FrontRooms.FoiledWindow")) && !Window->HasRestChange())
        {
            Window->Destroy();
            LoadedWindows.Remove(Key);
        }
    }
}

bool AFrontRoomsProceduralWorld::IsFoiledWindow(const FFrontRoomsDoorEdgeKey& Key)
{
    if (!FoilRun) return false;
    const GridCoord A = ToGrid(Key.Cell), B = OtherCell(Key);
    if (!FoilRun->bRunBudget) return FoilRun->Allocator.IsActiveFoil(A, B);
    return FoilRun->Allocator.FoiledZone(MapGenerator::EdgeId(A, !Key.bNorth)).has_value() && !RunRoomCalmTouches(A, B);
}

void AFrontRoomsProceduralWorld::ReportWindowEvents(const AFrontRoomsStreamedWindow& Window,
    const FFrontRoomsWindowAdvance& Work)
{
    UWorld* World = GetWorld();
    const FVector At = Window.OpeningCenterWorld();
    bool bTrip = false;
    using namespace frontrooms::migration;
    for (std::size_t Index = 0; Index < Work.eventCount; ++Index)
    {
        const auto Event = Work.events[Index];
        switch (Event)
        {
        case WindowEvent::FirstCrack:
        case WindowEvent::SecondCrack:
            FrontRoomsMobileHaptics::PlayNear(World, At, FrontRoomsMobileHaptics::FMoment::GlassCrack,
                Event == WindowEvent::FirstCrack ? 1.f : 2.f);
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Window/Crack"), At);
            break;
        case WindowEvent::FoilTripped:
        {
            bTrip = true;
            const auto Key = Window.GetEdgeKey();
            const auto Id = FoilAllocator::DeviceId(ToGrid(Key.Cell), OtherCell(Key));
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Alarm/FoilBell"), At);
            if (RelayLayer)
            {
                RelayLayer->ReportNoise(At, relay::NoiseKind::Device);
                RelayLayer->ReportDevice(At, UTF8_TO_TCHAR(Id.c_str()));
            }
            break;
        }
        case WindowEvent::Shattered:
            FrontRoomsMobileHaptics::PlayNear(World, At, FrontRoomsMobileHaptics::FMoment::GlassShatter);
            UFrontRoomsEnvironmentAudioSubsystem::StopSoundsAtWindow(Window);
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Window/Shatter"), At);
            if (RelayLayer)
            {
                RelayLayer->ReportNoise(At, relay::NoiseKind::Glass);
                if (!bTrip) RelayLayer->ReportDevice(At, TEXT("glass"));
            }
            break;
        case WindowEvent::Pried:
        {
            const auto Latch = UFrontRoomsEnvironmentAudioSubsystem::StopSoundsAtWindow(Window);
            FrontRoomsMobileHaptics::PlayNear(World, Latch.Get(At), FrontRoomsMobileHaptics::FMoment::SashPry);
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Window/SashGive"), Latch.Get(At));
            if (RelayLayer)
            {
                RelayLayer->ReportNoise(At, relay::NoiseKind::Pry);
                RelayLayer->ReportDisturbance(relay::Disturbance::Pry, At);
            }
            break;
        }
        default:
            break;
        }
    }
}
