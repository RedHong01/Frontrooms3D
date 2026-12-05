#include "FrontRoomsStairExitPlanner.hpp"

#include <iostream>

namespace {

using namespace frontrooms::migration;
using Geometry = WalkableStairGeometry;

int failures = 0;

void expect(bool holds, const char* label) {
    if (!holds) {
        std::cerr << "FAIL: " << label << '\n';
        ++failures;
    }
}

bool near(float a, float b) { return std::abs(a - b) < .0001f; }

bool near(StairPoint a, StairPoint b) {
    return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
}

void check_geometry() {
    const auto colliders = Geometry::Colliders();
    expect(colliders.size() == 26, "fixed Unity shell collision pieces");
    const auto exitRamp = Geometry::Ramp(Geometry::Flights[0]);
    const auto turnRamp = Geometry::Ramp(Geometry::Flights[1]);
    const auto top = [](const StairBox& ramp) {
        return ramp.center + ramp.up * (ramp.size.y * .5f) - ramp.forward * (ramp.size.z * .5f);
    };
    const auto bottom = [&](const StairBox& ramp) { return top(ramp) + ramp.forward * ramp.size.z; };
    expect(near(top(exitRamp), {.77f, 0, 1.74f}) && near(bottom(exitRamp), {.77f, -1.75f, 4.54f}),
           "upper flight reaches the turn landing");
    expect(near(top(turnRamp), {-.77f, -1.75f, 4.26f}) && near(bottom(turnRamp), {-.77f, -3.5f, 1.46f}),
           "lower flight returns under the original EXIT");
    for (const auto& ramp : {exitRamp, turnRamp}) {
        expect(near(ramp.forward.Dot(ramp.up), 0) && near(ramp.forward.Length(), 1)
                   && near(ramp.up.Length(), 1) && near(ramp.size.x, 1.12f)
                   && near(ramp.size.y, .2f),
               "ramp rotation uses orthonormal axes and full collision sizes");
    }
    expect(Geometry::Treads == 9 && near(Geometry::VisualTread(Geometry::Flights[0], 1).center, {.77f, -.195f, 1.88f}),
           "visible tread does not replace the smooth collision ramp");
    expect(near(Geometry::FarDoorPoint + Geometry::RebaseDelta, Geometry::ExitDoorPoint),
           "translation aligns the far doorway to the next floor plane");
    expect(near(Geometry::SealedExitLeaf().center, {0, 1.04f, .14f})
               && near(Geometry::FarLeaf().center, {0, -2.46f, .14f})
               && near(Geometry::FarLeaf().size.z, .98f)
               && Geometry::FarLeaf(Geometry::FarOpenDegrees).center.z > Geometry::DoorWallZ,
           "the far door swings from its positive-x hinge into the lower landing");
    expect(near(Geometry::FarWallTopFor(2.9f), 3.06f) && near(Geometry::FarWallTopFor(2.0f), 2.22f),
           "far opening headroom follows the next maze ceiling");
    expect(near(Geometry::PathProgress(Geometry::ExitDoorPoint), 0)
               && near(Geometry::PathProgress(Geometry::FarDoorPoint), 1)
               && Geometry::PathProgress(Geometry::Waypoints[1]) < Geometry::PathProgress(Geometry::Waypoints[3]),
           "progress distinguishes two entrances on the same horizontal line");
    expect(!Geometry::OnFarLanding(Geometry::Waypoints[0]) && Geometry::OnFarLanding(Geometry::Waypoints[4]),
           "arrival requires feet on the lower landing");
}

void check_topology() {
    MapSettings settings;
    settings.seed = 20656951;
    MapGenerator generator(settings);
    const StartGroupTemplate station;
    const auto opening = PlanStartGroup(generator, station, {85, 2});
    expect(opening.has_value(), "floor one can plan its opening");
    if (!opening) return;

    StairExitFailure reason;
    const auto exit = PlanWalkableStairExit(generator, *opening, &reason);
    expect(exit && reason == StairExitFailure::None, "the opening's even-row EXIT can reserve the full stair");
    if (!exit) return;
    expect(exit->front == GridCoord{149, 73} && exit->exit == GridCoord{149, 74} && exit->turn == GridCoord{149, 75},
           "the stair is in the true carved map behind N");
    expect(exit->area.w == 1 && exit->area.h == 2 && exit->NextDoor() == exit->front
               && exit->NextOnwardCell() == GridCoord{149, 72}
               && near(exit->EntranceAnchor(), {448.5f, 0, 222}),
           "both floors share one portal line and the far door faces south");

    const auto next = PlanStairFloorSeed(settings, {}, settings.seed, 2, exit->exit, 1);
    expect(next.seed == -1444133316 && next.tries == 4 && next.standard && next.leadsOn && next.placardEast,
           "floor two probes deterministic signed seeds and prefers a usable east placard wall");

    const auto odd = PlanStartGroup(generator, station, {85, 6});
    expect(odd && !PlanWalkableStairExit(generator, *odd, &reason) && reason == StairExitFailure::CellsFit,
           "an odd-row EXIT falls back to the one-cell vestibule if X2 would reach a chunk border");
}


void check_later_exit() {
    MapGenerator generator(-1444133316);
    const CellRect start{149, 74, 1, 2};
    const GridCoord startDoor{149, 73};
    const auto plan = ChooseStairExit(generator, start, startDoor);
    expect(plan && plan->stair.exit == GridCoord{150, 84} && plan->stair.turn == GridCoord{150, 85}
               && plan->stair.front == GridCoord{150, 83} && plan->distance == 22 && plan->corridor,
           "floor two picks Unity's usable stair with an end-on corridor sign");
    if (!plan) return;
    expect(!plan->widened && !plan->throughGlass && plan->candidates == 22 && plan->beforeFrontRules == 57
               && plan->deadEnds == 1 && plan->nearestDeadEnds == 1 && plan->stair.deadEnd,
           "the floor-two candidate pool filters an authored dead end on foot");
    const auto wide = ChooseStairExit(generator, start, startDoor, 1, {1, 1});
    expect(wide && wide->widened && wide->band.min == 1 && wide->band.max == 30 && wide->nearestGap == wide->distance - 1,
           "a restrictive band widens and keeps the closest legal walking distance");
    expect(!ChooseStairExit(generator, start, {149, 74}), "a start inside the reserved area cannot supply an EXIT");

    StairFloorReservation spaces{start, startDoor, plan->stair};
    const GridCoord oldX{149, 74}, oldTurn{149, 75}, oldNorth{149, 76};
    expect(spaces.IsReserved(oldX) && spaces.IsReserved(oldTurn) && spaces.IsReserved(plan->stair.turn)
               && spaces.IsExitChunk({18, 10}) && !spaces.IsExitChunk({18, 9}),
           "both stair shells reserve their two cells and the EXIT chunk stays stable");
    expect(spaces.EffectiveEdge(oldX, startDoor, EdgeKind::Wall) == EdgeKind::Open
               && spaces.EffectiveEdge(oldX, oldTurn, EdgeKind::Wall) == EdgeKind::Open
               && spaces.EffectiveEdge(oldTurn, oldNorth, EdgeKind::Open) == EdgeKind::Wall,
           "the incoming shell owns N-prime's open portal and shuts its other outer edges");
    expect(spaces.EffectiveEdge(plan->stair.front, plan->stair.exit, EdgeKind::Wall) == EdgeKind::Door
               && spaces.EffectiveEdge(plan->stair.exit, plan->stair.turn, EdgeKind::Wall) == EdgeKind::Open
               && spaces.PassageEdge(plan->stair.front, plan->stair.exit, EdgeKind::Open) == EdgeKind::Wall,
           "the outgoing map draws its EXIT door while routing keeps the stair out of the maze");
    spaces.ClearStartArea();
    expect(!spaces.IsReserved(oldX) && spaces.EffectiveEdge(oldTurn, oldNorth, EdgeKind::Open) == EdgeKind::Open
               && spaces.IsReserved(plan->stair.exit),
           "taking the old shell back restores its generated cells and keeps the new exit reserved");
}

void check_transition() {
    WalkableStairTransition stair;
    expect(!stair.CanSeal(true, true, 1.39f, 1.0f) && !stair.CanSeal(true, false, 2, 1)
               && !stair.CanSeal(false, true, 2, 1) && !stair.CanSeal(true, true, 1.5f, 1.6f)
               && stair.CanSeal(true, true, 1.75f, 1.6f),
           "seal requires the active gameplay gate, two-cell area and safe depth");
    stair.OnSealRequested(true);
    expect(stair.TickExit(1, true) == StairEvent::None, "closing without a latch holds the same floor");
    stair.OnExitLatched();
    expect(stair.TickExit(.25f, true) == StairEvent::None && stair.TickExit(.1f, false) == StairEvent::None
               && stair.TickExit(.1f, true) == StairEvent::ChangeFloor,
           "handoff waits at least 0.3 seconds and retains the player inside the EXIT area");
    expect(stair.TickExit(1, true) == StairEvent::None, "floor changes only once");
    stair.OnFloorStarted();
    expect(stair.TickStart(1, Geometry::Waypoints[0], true, false, true) == StairEvent::None,
           "the stacked upper landing cannot release the far door");
    expect(stair.TickStart(.1f, Geometry::Waypoints[4], true, false, true) == StairEvent::HoldFarDoor
               && stair.TickStart(2, Geometry::Waypoints[4], true, false, true) == StairEvent::None
               && stair.TickStart(.1f, Geometry::Waypoints[4], true, true, true) == StairEvent::OpenFarDoor,
           "on the lower landing, hold for streaming and open when ready");
    expect(stair.TickStart(.1f, {0, -3.5f, -3.9f}, false, true, true) == StairEvent::None
               && stair.TickStart(.1f, {0, -3.5f, -4.1f}, false, true, true) == StairEvent::CloseFarDoor
               && stair.LeftStartArea(),
           "far door closes once the player leaves and steps four metres away");
    stair.OnFarDoorLatched();
    expect(stair.TickStart(.1f, {0, -3.5f, -4.1f}, false, true, true) == StairEvent::FarDoorShut
               && stair.TickStart(.1f, {0, -3.5f, -4.1f}, false, true, true) == StairEvent::None
               && stair.TickStart(.1f, {0, -3.5f, -4.1f}, false, true, false) == StairEvent::ReleaseStartArea,
           "the latched shell is removed after its start chunks are gone");
}

}  // namespace

int main() {
    check_geometry();
    check_topology();
    check_later_exit();
    check_transition();
    if (failures > 0) return 1;
    std::cout << "FrontRooms walkable stair: all checks passed\n";
    return 0;
}
