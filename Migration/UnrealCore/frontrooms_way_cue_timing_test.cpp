#include "FrontRoomsWayCueTiming.hpp"
#include "FrontRoomsPrintTiming.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

using namespace frontrooms::migration;
using namespace frontrooms::migration::way_cue;

static void FirstClickWaitsForK00()
{
    const GridCoord start{0, 0};
    const std::array room{start};
    WarningView view;
    view.player = start;
    view.room = room;
    view.route = [start](GridCoord cell) { return cell == start ? 1 : -1; };

    print_timing::Driver print;
    print.Bind(8);
    print.StartRun(true);
    print.CutTo(3);
    print.WarnStage(1);
    WarningState cue;
    cue.StartRun(view);
    cue.SetStage(1, view);
    const auto step = [&](float dt) {
        print.Tick(dt, false);
        view.wallOnK00 = print.State().frame == 0.0;
        cue.Step(dt, view);
    };
    for (int i = 0; i < 11; ++i) {
        step(.1f);
        assert(cue.WaitingForK00() && cue.Clock() == 0.f);
        const auto pixel = cue.TexelOf(start);
        assert(pixel.from == 0 && pixel.to == 0);
    }
    while (cue.WaitingForK00()) step(.1f);
    assert(print.State().frame == 0.0 && cue.Clock() <= .10f && cue.StateOf(start) == 0);
    step(.101f);
    assert(cue.StateOf(start) == 1);

    cue.StartRun(view);
    cue.SetStage(1, view);
    view.wallOnK00 = false;
    cue.Step(2.f, view);
    assert(cue.WaitingForK00() && !cue.ReachedK00Cap() && cue.Clock() == 0.f);
    cue.Step(.201f, view);
    assert(!cue.WaitingForK00() && cue.ReachedK00Cap() && cue.StateOf(start) == 1);
}

static void ChaseTrace()
{
    const GridCoord p0{0,0}, p1{1,0}, p2{2,0}, p3{3,0}, late{10,0};
    const std::array all{p0,p1,p2,p3,late};
    const std::array room{p0};
    using CellKey = std::pair<int,int>;
    using EdgeKey = std::pair<CellKey,CellKey>;
    const auto key = [](GridCoord p) { return CellKey{p.x,p.y}; };
    const auto edge = [&](GridCoord a, GridCoord b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y) ? EdgeKey{key(a),key(b)} : EdgeKey{key(b),key(a)};
    };
    const std::set<EdgeKey> open{edge(p0,p1),edge(p1,p2)};
    std::set<CellKey> blocked;
    bool pressureQualifies = true;
    bool pressureValid = false;
    bool pressureReaches = false;
    int pressureBuilds = 0;
    WarningView view;
    view.player = p0;
    view.room = room;
    view.relay = {GridCoord{40,40},{}};
    view.isBuilt = [&](GridCoord c) { return std::find(all.begin(),all.end(),c) != all.end(); };
    view.openWay = [&](GridCoord a, GridCoord b) { return open.contains(edge(a,b)); };
    view.route = [&](GridCoord c) { return view.isBuilt(c) ? 1 : -1; };
    view.chaseRoute = [&](GridCoord c) {
        if (pressureValid && pressureReaches) {
            if (c == p0) return 2;
            if (c == p2) return 3;
        }
        return view.route(c);
    };
    view.stepAllowed = [&](GridCoord c,int dir) {
        return pressureValid && pressureReaches && !blocked.contains(key(c)) && view.chaseRoute(c) == dir;
    };
    view.pressureValid = [&] { return pressureValid; };
    view.buildPressure = [&](GridCoord, GridCoord) {
        pressureValid = true;
        pressureReaches = pressureQualifies;
        ++pressureBuilds;
    };

    WarningState cue;
    cue.StartRun(view);
    const auto emit = [&](std::string_view label,float dt = 0.f) {
        cue.Step(dt,view);
        view.fieldRebuilt = false;
        std::cout << label << ' ' << std::hex << std::setfill('0') << std::setw(8) << std::bit_cast<uint32_t>(cue.Clock())
                  << std::dec << ' ' << cue.Stage() << ' ' << cue.ActiveCells() << ' ' << cue.Frozen() << ' ' << cue.HoldPrint()
                  << ' ' << cue.WaveActive() << ' ' << cue.WaveId() << ' ' << pressureBuilds;
        for (const auto c : all) {
            const auto t = cue.TexelOf(c);
            std::cout << ' ' << cue.StateOf(c) << ':' << cue.TurnedDir(c) << ':'
                      << static_cast<int>(t.from) << ',' << static_cast<int>(t.to) << ','
                      << static_cast<int>(t.blend) << ',' << static_cast<int>(t.alpha) << ':'
                      << cue.WaveStepsFor(c) << ':' << cue.Stepping(c) << ':'
                      << std::hex << std::setfill('0') << std::setw(8) << std::bit_cast<uint32_t>(cue.RetractAt(c)) << std::dec;
        }
        std::cout << '\n';
    };
    const auto invalidate = [&] { view.fieldRebuilt = true; ++view.revision; pressureValid = false; };

    cue.SetStage(1,view); emit("chaseCalmBefore",.81f);
    bool changed = cue.StartChase(view); emit("chaseBegins");
    assert(changed && cue.WaveId() == 1 && pressureBuilds == 1);
    assert(cue.WaveStepsFor(p0) == 0 && cue.WaveStepsFor(p1) == 1 && cue.WaveStepsFor(p2) == 2);
    assert(cue.WaveStepsFor(p3) == 4 && cue.WaveStepsFor(late) == 14);
    changed = cue.StartChase(view); emit("chaseDuplicate");
    assert(!changed);
    emit("chaseBreakDoor");
    view.relay.cell = GridCoord{41,40};
    emit("chasePressureEarly",.15f);
    assert(pressureBuilds == 1);
    emit("chasePressureRefresh",.15f);
    assert(pressureBuilds == 2);
    invalidate(); emit("chaseFieldRebuilt",.025f);
    assert(pressureBuilds == 3);
    emit("chaseFirstOpenNeighbour",.07f);
    assert(cue.StateOf(p1) == 1);
    emit("chaseNewFace",.09f);
    emit("chaseOpenTurned",.40f);
    assert(cue.Stepping(p1));
    blocked.insert(key(p1)); emit("chaseStepNoLongerSafe",.13f);
    assert(!cue.Stepping(p1) && cue.StateOf(p1) == 3);
    cue.SetStage(2,view); emit("chaseStage2",.13f);
    emit("chaseUnreachable",.40f);
    changed = cue.EndChase(view); emit("chaseRetractBegins");
    assert(changed && !cue.WaveActive() && cue.RetractAt(p0) > cue.RetractAt(p2));
    assert(cue.RetractAt(late) == Never && cue.StateOf(late) == 0);
    blocked.insert(key(p2)); emit("chaseRetractContinueLastLoop",.23f);
    assert(cue.Stepping(p2));
    emit("chaseRetractOuterPrint",.25f);
    emit("chaseRetractMidLoop",.5f);
    emit("chaseRetractCloseRoom",.6f);
    emit("chaseRetractRoomOldDirection",.65f);
    emit("chaseRetractRoomReturned",.8f);
    emit("chaseRetractHeldOnCalm",.6f);
    assert(cue.StateOf(p0) == 3 && cue.TurnedDir(p0) == 1 && !cue.Stepping(p0));
    assert(cue.StateOf(p1) == 0 && cue.StateOf(p2) == 0 && cue.StateOf(p3) == 0);

    cue.SetStage(0,view); emit("chaseHeldStageBack",.60f);
    cue.StartChase(view); emit("chaseSecondWave",.79f);
    view.turnOnly = true;
    emit("chaseReducedStopsFlow",.26f);
    assert(!cue.Stepping(p0));
    cue.EndChase(view); emit("chaseReducedRetract",.2f);
    cue.StartChase(view); emit("chaseInterruptsRetract",.40f);
    assert(cue.WaveId() == 3 && cue.RetractAt(p0) == Never);
    cue.Catch();
    changed = cue.EndChase(view); emit("chaseCaughtFreezesWave",1.4f);
    assert(!changed && cue.WaveActive() && cue.Frozen());
    cue.Park(view); emit("chaseCaughtParkDoesNothing",.4f);
    cue.ResetForFloor(view); invalidate(); emit("chaseResetFloor");
    view.turnOnly = false;
    pressureQualifies = false;
    cue.StartChase(view); emit("chaseNoDoorKeepsCalm",1.1f);
    assert(cue.TurnedDir(p0) == 1 && !cue.Stepping(p0) && !cue.Stepping(p1));
    cue.EndChase(view); emit("chaseNoDoorEnd",2.5f);
}

int main()
{
    const GridCoord a{1,1}, b{9,8}, c{12,8}, d{13,8}, nextWindow{65,1}, f{66,1};
    std::vector room{a,b,c,d};
    std::map<std::pair<int,int>, int> routes{{{1,1},1},{{9,8},2},{{12,8},3},{{13,8},0}};
    GridCoord origin;
    WarningView view;
    view.player = GridCoord{0,0};
    view.room = room;
    view.relay = {GridCoord{7,8}, CellRect{6,8,7,1}};
    view.cellAtSlot = [&](int at) { return GridCoord{origin.x + (at & 63), origin.y + (at >> 6)}; };
    view.route = [&](GridCoord cell) {
        if (view.cellAtSlot(wayfinding::CalmRoute::Slot(cell)) != cell) return -1;
        const auto found = routes.find({cell.x,cell.y});
        return found != routes.end() ? found->second : -1;
    };
    view.isBuilt = [&](GridCoord cell) { return routes.contains({cell.x,cell.y}) || (origin.x == 0 && cell == d); };
    WarningState cue;
    cue.StartRun(view);

    auto emit = [&](std::string_view name) {
        std::cout << name << ' ' << std::hex << std::setfill('0') << std::setw(8) << std::bit_cast<uint32_t>(cue.Clock())
                  << std::dec << ' ' << cue.Stage() << ' ' << cue.ActiveCells() << ' ' << cue.Frozen() << ' ' << cue.HoldPrint();
        for (const auto cell : {a,b,c,d,nextWindow,f}) {
            const auto t = cue.TexelOf(cell);
            std::cout << ' ' << cue.StateOf(cell) << ':' << cue.TurnedDir(cell) << ':'
                      << static_cast<int>(t.from) << ',' << static_cast<int>(t.to) << ','
                      << static_cast<int>(t.blend) << ',' << static_cast<int>(t.alpha);
        }
        std::cout << '\n';
    };
    auto step = [&](std::string_view name, float dt) {
        cue.Step(dt,view);
        view.fieldRebuilt = false;
        emit(name);
    };
    auto game = [&](std::string_view name, float dt) { cue.Tick(dt,view); emit(name); };
    auto move = [&](int playerX, std::initializer_list<GridCoord> cells) {
        view.player = GridCoord{playerX,0};
        room.assign(cells);
        view.room = room;
    };
    auto rebuild = [&] { ++view.revision; view.fieldRebuilt = true; };

    step("idle",0.f);
    cue.SetStage(1,view); step("enter",0.f);
    assert(cue.ActiveCells() == 2 && cue.HoldPrint());
    game("frameClamp",.9f);
    assert(cue.Clock() == .1f);
    step("preClick",.099f);
    assert(cue.StateOf(a) == 0);
    step("click1",.001f);
    assert(cue.StateOf(a) == 1);
    step("shade1",.035f);
    cue.SetStage(2,view); step("stage2",0.f);
    cue.SetStage(1,view); step("stage1Again",.265f);
    assert(cue.StateOf(a) == 2);
    step("click3",.31f);
    step("held",.071f);
    assert(cue.StateOf(a) == 3 && cue.StateOf(d) == 3);
    move(1,{a,b,c,d}); view.relay = {GridCoord{40,40},{}};
    step("relayLeft",.1f);
    assert(cue.StateOf(b) == 0 && cue.StateOf(c) == 0);
    move(2,{a,d}); step("roomLost",.1f);
    move(3,{a,b,c,d}); step("roomRegained",.1f);
    step("roomClicks",.81f);
    assert(cue.StateOf(b) == 3 && cue.StateOf(c) == 3);
    routes[{1,1}] = 2; rebuild();
    step("retarget",0.f);
    assert(cue.TurnedDir(a) == 1 && cue.StateOf(a) == 2);
    step("back2",.15f);
    step("back1",.15f);
    step("lastStageFade",.031f);
    assert(cue.TexelOf(a).alpha == 6 && cue.TexelOf(a).from == 1 && cue.TexelOf(a).to == 0);
    step("clearFace",.041f);
    step("newFace",.14f);
    assert(cue.StateOf(a) == 1 && cue.TurnedDir(a) == 2);
    routes.erase({13,8}); rebuild(); step("lostRoute",0.f);
    cue.SetStage(0,view); step("stageBack",0.f);
    cue.SetPaused(true); const float pausedAt = cue.Clock(); game("paused",.7f);
    assert(cue.Clock() == pausedAt);
    cue.SetPaused(false); step("stageBack2",.151f);
    cue.Catch(); const int frozen = cue.StateOf(b); step("caughtFade",.05f);
    cue.SetStage(2,view); step("caughtStage",.28f);
    assert(cue.Frozen() && cue.StateOf(b) == frozen && cue.TexelOf(b).blend == 255);
    cue.Park(view); step("caughtPark",.1f);
    origin = {64,0}; routes.clear(); routes[{65,1}] = 3;
    rebuild(); step("rewindowWhileCaught",0.f);
    assert(cue.StateOf(a) == 0 && cue.ActiveCells() == 0);
    cue.ResetForFloor(view); room = {nextWindow}; view.room = room;
    rebuild(); step("floorReset",0.f);
    cue.SetStage(2,view); step("direct2",.201f);
    view.buildRadius = 4; step("hiddenWindow",.3f);
    assert(!cue.HoldPrint() && cue.StateOf(nextWindow) == 2);
    view.buildRadius = 3; step("normalWindow",.3f);
    assert(cue.HoldPrint() && cue.StateOf(nextWindow) == 3);
    cue.Park(view); step("parked",0.f);
    assert(cue.StateOf(nextWindow) == 0 && cue.Stage() == 0 && !cue.HoldPrint());

    routes[{66,1}] = 2; move(65,{nextWindow,f});
    rebuild(); step("newRoom",0.f);
    cue.SetStage(1,view); step("turnBoth",.81f);
    move(66,{nextWindow}); step("turnedCellLeaves",0.f);
    assert(cue.StateOf(f) == 2);
    move(67,{nextWindow,f}); step("pendingRoomReturn",.1f);
    view.relay = {GridCoord{66,1},{}}; step("pendingRelayBlocks",.23f);
    assert(cue.StateOf(f) == 0 && cue.TurnedDir(f) == -1);
    view.relay = {GridCoord{40,40},{}}; move(68,{nextWindow,f});
    step("noRetryAfterRelayLeaves",.5f);
    assert(cue.StateOf(f) == 0 && cue.StateOf(nextWindow) == 3);
    ChaseTrace();
    FirstClickWaitsForK00();
}
