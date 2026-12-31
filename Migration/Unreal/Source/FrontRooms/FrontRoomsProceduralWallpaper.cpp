#include "FrontRoomsProceduralWorld.h"

#include "FrontRoomsPrintMaterialState.h"
#include "FrontRoomsProceduralWayfinding.h"
#include "FrontRoomsRelayRuntime.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "../../../UnrealCore/FrontRoomsPrintTiming.hpp"
#include "../../../UnrealCore/FrontRoomsWarnLook.hpp"
#include "../../../UnrealCore/FrontRoomsWayCueTiming.hpp"
#include "../../../UnrealCore/FrontRoomsWayCueToward.hpp"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsWallpaper, Log, All);

namespace Way = frontrooms::migration::wayfinding;
namespace Cue = frontrooms::migration::way_cue;
namespace Print = frontrooms::migration::print_timing;
using frontrooms::migration::CellRect;
using frontrooms::migration::EdgeKind;
using frontrooms::migration::GridCoord;
using frontrooms::migration::MapGenerator;

namespace
{
    bool ReduceWallpaperMotion()
    {
        static const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        return Motion && Motion->GetFloat() <= 0.f;
    }
}

struct FFrontRoomsCampaignWallpaper
{
    FFrontRoomsPrintMaterialState Materials;
    Cue::WarningState Cues;
    Print::Driver Ink;
    TArray<FColor> Pixels;
    bool bStarted = false;
    EFrontRoomsRelayRigState LastRelayState = EFrontRoomsRelayRigState::Dormant;

    // Round the Relay the arrows point at it, over whatever the cue shows there.
    Cue::WarnSquares Squares;
    Cue::TowardLayer Toward;
    std::array<Cue::Texel, Cue::Slots> Shown;
    uint64 SquaresTopology = 0;
    float TowardClock = 0.f, ChooseAt = 0.f;

    bool HoldsPrint() const { return Cues.HoldPrint() || (Cues.Enabled() && Toward.Active()); }

    void Publish(FVector Origin)
    {
        const auto& Clock = Ink.Output().printClock;
        Materials.Update(Origin, Pixels, FLinearColor(Clock[0], Clock[1], Clock[2], Clock[3]));
    }
};

UMaterialInterface* AFrontRoomsProceduralWorld::ResolveWallpaper(UMaterialInterface* Surface, bool bWallPlate)
{
    if (!Surface || !FApp::CanEverRender()) return Surface;
    if (!Wallpaper) Wallpaper = MakeShared<FFrontRoomsCampaignWallpaper>();
    return Wallpaper->Materials.ForSurface(Surface, bWallPlate);
}

void AFrontRoomsProceduralWorld::TickWallpaper(FVector PlayerFeet, float DeltaSeconds)
{
    const auto Transitions = TakeWallpaperRelayStates();
    const auto* Frame = RefreshWayfinding(PlayerFeet);
    if (Frame) TickWarnLook(*Frame, PlayerFeet, DeltaSeconds, ReduceWallpaperMotion());
    if (!Wallpaper) return;
    if (!Frame)
    {
        Wallpaper->Materials.Update(GetActorLocation(), {}, FLinearColor::Transparent);
        return;
    }

    auto& State = *Wallpaper;
    const auto Room = Way::RoomSet(Frame->Map, Frame->Player);
    Cue::RelaySample Relay;
    Relay.cell = Frame->Relay;
    if (Relay.cell && Frame->Map.chunk)
    {
        const auto Chunk = MapGenerator::ChunkOf(*Relay.cell);
        const auto Origin = MapGenerator::Cell(Chunk, 0, 0);
        if (const auto* Snapshot = Frame->Map.chunk(Chunk))
            for (auto It = Snapshot->rooms.rbegin(); It != Snapshot->rooms.rend(); ++It)
                if (It->Contains(Relay.cell->x - Origin.x, Relay.cell->y - Origin.y))
                {
                    Relay.room = CellRect{Origin.x + It->x, Origin.y + It->y, It->w, It->h};
                    break;
                }
    }

    Cue::WarningView View;
    View.player = Frame->Player;
    View.room = Room;
    View.relay = Relay;
    View.revision = static_cast<int32>(Frame->Calm.BuildNumber());
    View.buildRadius = LoadedRadius;
    View.fieldRebuilt = Frame->bRebuilt;
    View.route = [Frame](GridCoord Cell) { return Frame->Calm.At(Cell).direction; };
    View.cellAtSlot = [Frame](int32 Slot) { return Frame->Calm.CellAtSlot(Slot); };
    View.isBuilt = Frame->Map.isBuilt;
    View.chaseRoute = Frame->ChaseDirection;
    View.stepAllowed = Frame->StepAllowed;
    View.openWay = Frame->PassageOpen;
    View.pressureValid = Frame->PressureValid;
    View.buildPressure = Frame->BuildPressure;
    View.turnOnly = ReduceWallpaperMotion();

    if (!State.bStarted)
    {
        State.Cues.StartRun(View);
        State.Ink.Bind(8);
        State.Ink.StartRun(RelayLayer != nullptr);
        State.bStarted = true;
    }
    else if (Frame->bFloorChanged)
    {
        State.Cues.ResetForFloor(View);
        State.LastRelayState = EFrontRoomsRelayRigState::Dormant;
        State.Squares.Clear();
        State.Toward.Drop();
    }

    if (Frame->bCaught)
    {
        State.Cues.Catch();
        State.Ink.Catch();
    }
    State.Ink.WarnStage(Frame->WarningStage);
    if (State.Cues.Stage() != Frame->WarningStage) State.Cues.SetStage(Frame->WarningStage, View);
    const auto ApplyRelayState = [&](EFrontRoomsRelayRigState Next)
    {
        if (State.LastRelayState == Next) return;
        switch (Next)
        {
        case EFrontRoomsRelayRigState::Dormant:
            State.Cues.Park(View);
            State.Ink.SetHunterState(Print::HunterState::Other);
            break;
        case EFrontRoomsRelayRigState::Chase:
            State.Ink.SetHunterState(Print::HunterState::Chase);
            if (State.Cues.StartChase(View))
                UE_LOG(LogFrontRoomsWallpaper, Verbose, TEXT("Wallpaper chase wave %d began on floor %d at (%d, %d)."),
                    State.Cues.WaveId(), Frame->Floor, Frame->Player.x, Frame->Player.y);
            break;
        case EFrontRoomsRelayRigState::BreakDoor:
            State.Ink.SetHunterState(Print::HunterState::BreakDoor);
            break;
        default:
            State.Cues.EndChase(View);
            State.Ink.SetHunterState(Print::HunterState::Other);
            break;
        }
        State.LastRelayState = Next;
    };
    if (!State.Cues.Frozen())
    {
        for (const auto Next : Transitions) ApplyRelayState(Next);
        ApplyRelayState(Frame->RelayState);
    }
    State.Ink.SetPaused(false);
    State.Ink.SetHold(Print::HoldReason::Cue, State.HoldsPrint());
    State.Ink.Tick(DeltaSeconds, View.turnOnly);
    View.wallOnK00 = State.Ink.State().frame == 0.0;
    const bool bCapWasReached = State.Cues.ReachedK00Cap();
    State.Cues.Tick(DeltaSeconds, View);
    if (!bCapWasReached && State.Cues.ReachedK00Cap())
        UE_LOG(LogFrontRoomsWallpaper, Warning, TEXT("The waypoint cue reached its 2-second wait for wallpaper K00."));

    if (Rules.bArrowsToRelay)
    {
        State.TowardClock += DeltaSeconds;
        // The look has squares of its own and says itself which arrows turn: those of the squares that are black and white by now.
        const auto* Look = ReadWarnLook();
        const auto* RelayWay = ReadRelayWay();
        if (Look || !RelayWay || !Frame->Relay) State.Squares.Clear();
        else
        {
            const FVector Feet = GetActorTransform().InverseTransformPosition(RelayLayer->ReadRigFrame().Feet) / 100.;
            State.Squares.Refresh({float(Feet.Y), 0.f, float(Feet.X)}, RelayWay->AheadCell(), State.SquaresTopology != Frame->TopologyRevision,
                State.TowardClock, Frame->Map.isBuilt,
                [this](GridCoord A, GridCoord B) { return RelayPassage({A.x, A.y}, {B.x, B.y}); });
        }
        State.SquaresTopology = Frame->TopologyRevision;
        if (Look || State.TowardClock >= State.ChooseAt)
        {
            State.ChooseAt = State.TowardClock + Cue::TowardLayer::EverySeconds;
            std::vector<Cue::TowardArrow> Arrows;
            if (Look) Arrows = Look->Now().arrows;
            else if (RelayWay && Frame->Relay)
                Arrows = Cue::ChooseTowardArrows(*Frame->Relay, Frame->Player, State.Squares,
                    [RelayWay](GridCoord Cell) { return RelayWay->Body(Cell); }, [RelayWay](GridCoord Cell) { return RelayWay->Ahead(Cell); },
                    [Frame](GridCoord From, GridCoord To)
                    {
                        const auto Edge = Frame->Map.isBuilt(To) ? Frame->Map.edge(From, To) : EdgeKind::Wall;
                        return Edge != EdgeKind::Wall && Edge != EdgeKind::Window;
                    },
                    [&State](GridCoord Cell) { return State.Toward.DirectionOf(Cell); });
            std::erase_if(Arrows, [Frame](const Cue::TowardArrow& Arrow) { return !Frame->Map.isBuilt(Arrow.cell); });
            State.Toward.Tell(Arrows, State.Cues.Texels());
        }
        State.Toward.Tick(DeltaSeconds, State.Cues.Frozen(), View.turnOnly, View.wallOnK00, Frame->Map.isBuilt, State.Cues.Texels());
    }

    State.Pixels.Reset();
    if (State.HoldsPrint())
    {
        const auto Own = State.Cues.Texels();
        std::copy(Own.begin(), Own.end(), State.Shown.begin());
        State.Toward.Paint(State.Shown);
        State.Pixels.Reserve(static_cast<int32>(State.Shown.size()));
        for (const auto& Pixel : State.Shown)
            State.Pixels.Emplace(Pixel.from, Pixel.to, Pixel.blend, Pixel.alpha);
    }
    State.Ink.SetHold(Print::HoldReason::Cue, State.HoldsPrint());
    State.Publish(GetActorLocation());
}

const Cue::WarnSquares* AFrontRoomsProceduralWorld::GetWarnSquares() const
{
    if (const auto* Look = ReadWarnLook()) return &Look->Set();
    return Wallpaper ? &Wallpaper->Squares : nullptr;
}

// What the walls show at this moment: 64 x 64 squares, or none while no arrow is turned.
TConstArrayView<FColor> AFrontRoomsProceduralWorld::GetWallArrows() const
{
    if (!Wallpaper) return {};
    return Wallpaper->Pixels;
}

void AFrontRoomsProceduralWorld::UpdatePausedWallpaper()
{
    if (Wallpaper && Wallpaper->bStarted)
    {
        Wallpaper->Ink.SetPaused(true);
        Wallpaper->Ink.Tick(static_cast<float>(FApp::GetDeltaTime()), ReduceWallpaperMotion());
        Wallpaper->Publish(GetActorLocation());
    }
}
