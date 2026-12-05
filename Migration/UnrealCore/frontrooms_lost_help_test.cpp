#include "FrontRoomsLostSheet.hpp"
#include "FrontRoomsReplan.hpp"

#include <iostream>

namespace {

using namespace frontrooms::migration;

int failures = 0;

void expect(bool holds, const char* label) {
    if (!holds) {
        std::cerr << "FAIL: " << label << '\n';
        ++failures;
    }
}

void check_watch_and_scheduler() {
    LostWatch watch;
    LostWatchFrame frame;
    frame.goal = LostGoal{{60, 0}, true};
    frame.routeMetres = 180;
    frame.dt = 0.02f;
    frame.goalBuilt = true;
    watch.Update(frame);
    for (int i = 1; i <= 600; ++i) {
        frame.feetX = static_cast<float>(i % 2);
        const auto event = watch.Update(frame);
        if (i == 180 || i == 360 || i == 600) {
            expect(event.stageChanged, "the watch advances at each published walking threshold");
        }
        expect(!event.replanWanted, "the watch never asks while the old goal is built");
    }
    expect(watch.Stage() == 3 && watch.WalkedSinceProgress() == 600, "600m without a 6m improvement is stage three");
    frame.goalBuilt = false;
    expect(watch.Update(frame).replanWanted && !watch.Update(frame).replanWanted, "D asks once per leg, only out of sight");
    frame.routeMetres = 174;
    watch.Update(frame);
    expect(watch.Stage() == 3 && watch.Best() == 174 && watch.WalkedSinceProgress() == 0,
           "a six-metre improvement resets the walking count but retains the stage");
    frame.feetX += 2;
    watch.Update(frame);
    expect(watch.WalkedSinceProgress() == 0, "teleports are excluded from the walking count");
    frame.routeMetres = 12;
    expect(watch.Update(frame).stageChanged && watch.Stage() == 0, "a goal twelve metres away ends the loss stage");

    ReplanEligibility eligibility;
    eligibility.enabled = true;
    eligibility.hasExit = true;
    ReplanScheduler scheduler;
    expect(scheduler.Request(eligibility, frame.goal) == ReplanRefusal::FirstFloor, "Level 0 keeps the opening and its EXIT");
    eligibility.floor = 2;
    eligibility.pool = true;
    expect(scheduler.Request(eligibility, frame.goal) == ReplanRefusal::Devices, "room-changing devices disallow replanning");
    eligibility.pool = false;
    expect(scheduler.Request(eligibility, frame.goal) == ReplanRefusal::None, "an eligible lower-floor request starts waiting");

    ReplanFrame tick;
    tick.goal = frame.goal;
    tick.stage = 3;
    tick.playerBuilt = false;
    expect(scheduler.Update(tick) == ReplanTick::Waiting, "only a built current player cell may start frame A");
    tick.playerBuilt = true;
    tick.dt = .5f;
    expect(scheduler.Update(tick) == ReplanTick::FrameA, "frame A retries after half a second");
    scheduler.ProposalReady();
    tick.inspecting = true;
    expect(scheduler.Update(tick) == ReplanTick::Waiting, "an inspection beginning before frame B holds the proposal");
    tick.inspecting = false;
    expect(scheduler.Update(tick) == ReplanTick::FrameA, "a held frame B needs a new frame A");
    scheduler.Failed(1);
    tick.now = 10.9f;
    expect(scheduler.Update(tick) == ReplanTick::None, "a failed try backs off ten seconds");
    tick.now = 11;
    expect(scheduler.Update(tick) == ReplanTick::FrameA, "the next attempt runs once the backoff elapses");
    scheduler.ProposalReady();
    expect(scheduler.Update(tick) == ReplanTick::FrameB, "a successful draft advances to a distinct frame B");
    scheduler.Committed();
    expect(scheduler.Count() == 1 && !scheduler.Pending(), "committing counts once and releases the pending goal");
    expect(LostHelpSwitch(true, false, false, false, false, false)
               && !LostHelpSwitch(true, true, true, false, false, true)
               && !LostHelpSwitch(true, true, true, true, true, true),
           "mobile reads profile, tools are opt-in, and the desktop off switch wins");
}

void check_pieces() {
    MapGenerator generator(-1444133316);
    const CellRect start{149, 74, 1, 2};
    const GridCoord arrival{149, 73};
    const GridCoord player{99, 75};
    const auto original = ChooseStairExit(generator, start, arrival);
    expect(original.has_value(), "the production second floor has an EXIT");
    if (!original) return;
    ReplanFloor floor;
    floor.exit = *original;
    floor.exitLocked = true;
    const auto oldExitChunk = MapGenerator::ChunkOf(floor.exit.stair.exit);

    PlanningChunkRecords records;
    records[oldExitChunk].built = true;
    auto draft = ReplanExitStep(generator, floor, 1, player, start, 1000, records, 60);
    expect(draft.miss == ReplanMiss::ExitPieceNotGone && draft.scope == ReplanScope::Wait,
           "a built old EXIT waits even if a candidate could otherwise be planned");
    records[oldExitChunk].built = false;
    records[oldExitChunk].droppedAt = 31.0f;
    draft = ReplanExitStep(generator, floor, 1, player, start, 1000, records, 60);
    expect(draft.miss == ReplanMiss::ExitPieceNotGone, "a recently dropped EXIT is remembered for thirty seconds");

    FloorStationPlan station;
    station.carve.Pin({19, 8});
    floor.station = &station;
    draft = ReplanExitStep(generator, floor, 1, player, start, 1000, records, 60);
    expect(draft.moveStation && !draft.moveExit && draft.scope == ReplanScope::Station,
           "before the key an unavailable EXIT lets the station move alone");
    records[{19, 8}].built = true;
    draft = ReplanExitStep(generator, floor, 1, player, start, 1000, records, 60);
    expect(draft.miss == ReplanMiss::StationPieceNotGone, "a visible station blocks the whole pre-key replan");
    floor.station = nullptr;

    records.clear();
    records[{11, 9}] = {2, 3, false, false, 10.0f};
    draft = ReplanExitStep(generator, floor, 1, player, start, 1000, records, 60);
    expect(records.at({11, 9}).revision == 3 && records.at({11, 9}).tier == 3 && !records.at({11, 9}).droppedAt,
           "frame A pre-shifts due unbuilt records without changing their original tier");
    expect(draft.moveExit && draft.exit && draft.wasLocked && draft.scope == ReplanScope::Exit && !draft.exit->throughGlass,
           "an exit-only replan inherits the lock and chooses a usable walk without glass");
    if (!draft.exit) return;
    expect(draft.ask.AllFree(draft.newChunks), "the entire new exit piece is outside the ring kept round the player");

    auto becameVisible = records;
    becameVisible[*draft.newChunks.begin()].built = true;
    auto refused = draft;
    expect(!ReplanStationStep(generator, floor, refused, player, start, nullptr, nullptr, becameVisible, 60)
               && refused.miss == ReplanMiss::NewExitReached,
           "frame B verifies the new exit is still free");
    refused = draft;
    refused.oldMetres = 0;
    expect(!ReplanStationStep(generator, floor, refused, player, start, nullptr, nullptr, records, 60)
               && refused.miss == ReplanMiss::NoGain,
           "a valid site is turned down if it gains under thirty route metres");
    expect(ReplanStationStep(generator, floor, draft, player, start, nullptr, nullptr, records, 60)
               && draft.newMetres == draft.goalWalkCells * MapConstants::CellSizeMeters,
           "the accepted proposal measures the same path in walking cells and metres");

    records[{0, 0}].built = true;
    const auto retired = RetireReplannedBands({{0, 0}, {8, 0}, {100, 100}}, {100, 100}, records, 60);
    expect(retired.resetNow == std::vector<GridCoord>{{8, 0}} && retired.held.at({0, 0}) == std::vector<GridCoord>{{0, 0}},
           "retired bands preserve nearby lamps and the new EXIT hold");
}


class SheetFixture final : public LostSheetMap {
public:
    std::int32_t variant = 0;
    bool IsBuilt(GridCoord c) const override { return c == GridCoord{1, 1} || (c.y == 2 && c.x >= 0 && c.x <= 2); }
    EdgeKind Edge(GridCoord a, GridCoord b) const override {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        if (a == GridCoord{1, 1} && b == GridCoord{1, 2}) return EdgeKind::Door;
        if (variant == 3 && a == GridCoord{2, 2} && b == GridCoord{2, 3}) return EdgeKind::Arch;
        if (variant == 4 && a == GridCoord{1, 2} && b == GridCoord{1, 3}) return EdgeKind::Window;
        if ((variant == 1 || variant == 2) && a == GridCoord{1, 2} && b == GridCoord{2, 2}) return EdgeKind::Door;
        if (a.y == 2 && b.y == 2 && IsBuilt(a) && IsBuilt(b)) return EdgeKind::Open;
        return EdgeKind::Wall;
    }
    bool Passable(GridCoord a, GridCoord b) const override { return stair_floor_detail::Walkable(Edge(a, b)); }
    bool RoomExcluded(GridCoord) const override { return false; }
    std::vector<GridCoord> Room(GridCoord c) const override {
        if (!IsBuilt(c)) return {};
        if (c.y == 1) return {c};
        return {{0, 2}, {1, 2}, {2, 2}};
    }
    std::optional<SheetPoint> Crossing(GridCoord a, GridCoord b) const override {
        const auto line = lost_sheet_detail::EdgeFrame::For(a, b);
        const auto opening = Opening(a, b);
        return line.start + line.axis * (opening ? (opening->from + opening->to) * .5f : 1.5f);
    }
    std::optional<SheetSpan> Opening(GridCoord a, GridCoord b) const override {
        if (Edge(a, b) == EdgeKind::Arch) return SheetSpan{.1f, 1.2f};
        if (Edge(a, b) == EdgeKind::Door) return SheetSpan{1, 2};
        if (Edge(a, b) == EdgeKind::Window) return SheetSpan{1.5f - .7f, 1.5f + .7f};
        return {};
    }
    bool HingeHigh(GridCoord a, GridCoord b) const override {
        return variant == 1 && a.y == 2 && b.y == 2 && std::min(a.x, b.x) == 1;
    }
    bool Routed(GridCoord) const override { return true; }
    std::int32_t Seed() const override { return 20261112; }
};

void check_sheet_placement() {
    // Ordered hashes from the compiled Unity SheetWallPure fixture.
    const std::vector<std::uint32_t> order[] = {
        {3451523507U, 3451523504U, 3451523506U, 1105529882U, 1832681078U},
        {3451523506U, 1832681078U}, {3451523507U, 3451523506U, 1832681078U},
        {3451523507U, 3451523506U, 1832681078U}, {1105529882U, 1832681078U},
    };
    SheetFixture map;
    for (auto variant = 0; variant < 5; ++variant) {
        map.variant = variant;
        const auto openings = LostSheetPlacement::Openings(map, {1, 1}, {4.5f, 4.5f}, {0, 1}, {});
        auto spots = LostSheetPlacement::Candidates(map, openings, 0);
        std::vector<std::uint32_t> hashes;
        for (const auto& spot : spots) hashes.push_back(spot.hash);
        expect(openings.size() == 1 && hashes == order[variant],
               "Unity wall ranking is preserved for bare wall, both door hinges, adjacent arch and window");
    }

    const auto samples = LostSheetPlacement::Samples({1, 2}, SheetWall::North, 0);
    expect(std::abs(samples[4].z - 8.9095f) < .0001f && samples[4].y == 1.56f,
           "visibility samples sit just in front of the authored frame");
    expect(LostSheetPlacement::OutOfSight(samples, [](SheetPosition) { return true; })
               && !LostSheetPlacement::OutOfSight(samples, [](SheetPosition p) { return p.y < 1.7f; }),
           "every sample must be hidden by architecture before hanging");
    expect(LostSheetPlacement::InView({.5f, .5f, 1}, samples, [](SheetPosition) { return false; })
               && !LostSheetPlacement::InView({1, .5f, 1}, samples, [](SheetPosition) { return false; }),
           "seeing a sheet requires its center well inside the viewport and multiple visible points");

    LostSheetPredictor predictor;
    const SheetOpening north{{1, 1}, {1, 2}, SheetWall::North, {}, .1f, 2, true};
    const SheetOpening east{{1, 1}, {2, 1}, SheetWall::East, {}, .8f, 2, true};
    expect(predictor.Update({north, east}, 0) == 0 && predictor.Update({east, north}, .1f) == 1
               && predictor.Update({east, north}, .59f) == 1 && predictor.Update({east, north}, .61f) == 0,
           "opening prediction waits for a persistent half-second challenger");
}

void check_sheet_and_phone() {
    LostSheetCadence cadence;
    expect(!cadence.Due(1, false) && cadence.Due(2, false) && !cadence.Due(2, true), "the first sheet waits for stage two");
    cadence.Walk(360);
    cadence.Seen();
    cadence.Walk(400);
    cadence.Walk(319);
    expect(!cadence.Due(3, false), "another sheet needs 360 more lost metres across resets");
    cadence.Walk(320);
    expect(cadence.Due(3, false), "a new best does not erase already walked lost metres");

    LostSheetLatch latch;
    expect(!latch.Step(true, true, 7) && latch.Glimpsed() && !latch.MayRemove(false, false),
           "visible but distant sheets are glimpsed and can only disappear behind architecture");
    expect(!latch.Step(true, true, 6) && !latch.Step(true, true, 6) && latch.Step(true, true, 6),
           "a ready sheet is kept after three consecutive close frames");

    LostSheetPhoneReader reader;
    const LostSheetDocument paper{2, 7, 42};
    expect(reader.Tick(true, true, false, paper, 1.0f).store == std::nullopt, "a one-second look does not store a map");
    const auto filed = reader.Tick(true, true, false, {}, 0);
    expect(filed.file && filed.file->Id() == "plan:2:sheet:7" && filed.file->NoteUse(true) == "key:stair:2",
           "the closed read files its floor-and-sheet document and locked stair note");
    const auto stored = reader.Tick(true, true, false, paper, 4.0f);
    expect(stored.store && stored.offerPhone && LostSheetPhoneReader::MayRaiseMap(stored.offerPhone, 1, 1),
           "five cumulative seconds store the map and offer the phone shortcut");
    const auto dead = reader.Tick(true, true, true, paper, .2f);
    expect(!dead.store && !dead.offerPhone, "the map is stored once and a dead phone cannot be raised from its paper");
}

}  // namespace

int main() {
    check_watch_and_scheduler();
    check_pieces();
    check_sheet_and_phone();
    check_sheet_placement();
    if (failures) return 1;
    std::cout << "FrontRooms lost help and replan: all checks passed\n";
    return 0;
}
