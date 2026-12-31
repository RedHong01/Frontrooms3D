#include "FrontRoomsRelayTraces.hpp"

#include <cassert>
#include <iostream>
#include <map>
#include <set>
#include <utility>
#include <vector>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;
using lamp_circuits::Key;
using lamp_circuits::Kind;
using Raised = TraceEvent::Kind;

namespace {

ChunkSnapshot Plain(GridCoord coord = {}) {
    ChunkSnapshot chunk;
    chunk.coord = coord;
    chunk.height.fill(ZoneHeight::Standard);
    chunk.zone.fill({0, 0});
    return chunk;
}

// Open floor everywhere, one zone, with walls, glass and forbidden cells set by hand.
struct Floor final {
    std::map<std::pair<int, int>, ChunkSnapshot> chunks;
    std::map<std::pair<std::pair<int, int>, std::pair<int, int>>, EdgeKind> edges;
    std::set<std::pair<int, int>> never;
    TraceMap map;

    Floor() {
        for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) chunks[{x, y}] = Plain({x, y});
        map.seed = 77;
        map.chunk = [this](GridCoord c) {
            const auto found = chunks.find({c.x, c.y});
            return found == chunks.end() ? nullptr : &found->second;
        };
        map.built = [this](GridCoord c) {
            const auto at = MapGenerator::ChunkOf(c);
            return chunks.count({at.x, at.y}) != 0;
        };
        map.never = [this](GridCoord c) { return never.count({c.x, c.y}) != 0; };
        map.edge = [this](GridCoord a, GridCoord b) {
            const auto found = edges.find(Side(a, b));
            return found == edges.end() ? EdgeKind::Open : found->second;
        };
        map.passageOpen = [](GridCoord, GridCoord) { return true; };
    }

    static std::pair<std::pair<int, int>, std::pair<int, int>> Side(GridCoord a, GridCoord b) {
        return std::minmax(std::pair{a.x, a.y}, std::pair{b.x, b.y});
    }
    void Set(GridCoord a, GridCoord b, EdgeKind kind) { edges[Side(a, b)] = kind; }
};

Point Middle(GridCoord cell) { return {(cell.x + .5f) * 3.f, 0.f, (cell.y + .5f) * 3.f}; }

int Count(const Traces::Events& events, Raised kind) {
    int count = 0;
    for (const auto& event : events) count += event.kind == kind;
    return count;
}

const TraceEvent& Only(const Traces::Events& events, Raised kind) {
    assert(Count(events, kind) == 1);
    for (const auto& event : events) if (event.kind == kind) return event;
    return events.front();
}

} // namespace

static void Areas() {
    auto chunk = Plain();
    auto part = lamp_circuits::Divide(chunk, {});
    assert(part.circuits == 4);
    assert(part.KeyOf({0, 0}).Code() == 0 && part.KeyOf({4, 0}).Code() == 1 && part.KeyOf({3, 4}).Code() == 2 && part.KeyOf({7, 7}).Code() == 3);

    // A room of 16 cells is one place, a larger one stays in its blocks, a Tall hall is one however large.
    chunk.rooms = {{1, 1, 4, 4}};
    part = lamp_circuits::Divide(chunk, {});
    assert(part.KeyOf({1, 1}) == (Key{{0, 0}, Kind::Room, 0}) && part.KeyOf({4, 4}).Code() == 4 && part.Cells({{0, 0}, Kind::Room, 0}).size() == 16);
    chunk.rooms = {{0, 0, 5, 5}};
    assert(lamp_circuits::Divide(chunk, {}).KeyOf({1, 1}).kind == Kind::Block);
    chunk.height[LocalIndex(2, 2)] = ZoneHeight::Tall;
    part = lamp_circuits::Divide(chunk, {});
    assert(part.KeyOf({1, 1}).kind == Kind::Room && part.Cells({{0, 0}, Kind::Room, 0}).size() == 25);

    // What a later room leaves of an earlier one joins its neighbour when it is three cells or less, in its own zone only.
    chunk = Plain();
    chunk.rooms = {{0, 0, 4, 1}, {1, 0, 4, 4}};
    part = lamp_circuits::Divide(chunk, {});
    assert(part.KeyOf({0, 0}).Code() == 5); // First joined the later room to its east.
    chunk.zone.fill({5, 5});
    chunk.zone[LocalIndex(0, 0)] = {0, 0};
    assert(lamp_circuits::Divide(chunk, {}).KeyOf({0, 0}).Code() == 4);

    // The station is one place over every chunk it lies in, and is not counted.
    chunk = Plain();
    part = lamp_circuits::Divide(chunk, CellRect{-1, -1, 5, 5});
    assert(part.KeyOf({0, 0}) == Key::Station() && part.KeyOf({3, 3}) == Key::Station() && part.circuits == 3);
}

static void Dwell() {
    Floor floor;
    Traces traces;
    Traces::Events events;
    constexpr float dt = 1.f / 16.f;
    const auto at = Middle({1, 1});
    int steps = 0;
    while (events.empty() && steps < 1000) traces.Tick(floor.map, dt, at, {}, events), ++steps;
    // Three seconds in one place.
    assert(steps == 48);
    const auto& left = Only(events, Raised::Left);
    assert(left.area == (Key{{0, 0}, Kind::Block, 0}) && left.cells == 16 && left.at.x == 6.f && left.at.z == 6.f);
    assert(traces.IsTraceCell({3, 3}) && !traces.IsTraceCell({4, 3}) && traces.Fresh().size() == 1);

    // It stays fresh while the Relay is there and for 45 to 90 s after.
    events.clear();
    for (int i = 0; i < 16 * 200; ++i) traces.Tick(floor.map, dt, at, {}, events);
    assert(events.empty());
    const auto away = Middle({60, 60}); // Not built: no area of its own.
    float gone = 0.f;
    while (events.empty()) traces.Tick(floor.map, dt, away, {}, events), gone += dt;
    assert(Only(events, Raised::Aged).cells == 16 && gone >= 45.f && gone <= 90.f + dt && traces.Fresh().empty() && traces.IsTraceCell({0, 0}));

    // Walking slowly it takes five seconds, running past never.
    Traces slow;
    events.clear();
    for (steps = 0; events.empty() && steps < 1000; ++steps) {
        const float along = .5f * std::abs(static_cast<float>(steps % 16) - 8.f) / 8.f; // 1 m/s to and fro.
        slow.Tick(floor.map, dt, Point{5.f + along, 0.f, 5.f}, {}, events);
    }
    assert(steps * dt > 4.f && steps * dt < 5.5f);
    Traces fast;
    events.clear();
    for (int i = 0; i < 400; ++i) fast.Tick(floor.map, dt, Point{4.f + 3.f * (i % 2), 0.f, 5.f}, {}, events);
    assert(events.empty() || Only(events, Raised::Left).clock < 1.f);
}

static void Cap() {
    Floor floor;
    Traces traces;
    Traces::Events events;
    constexpr float dt = 1.f / 16.f;
    const auto stay = [&](GridCoord cell, int steps) { for (int i = 0; i < steps; ++i) traces.Tick(floor.map, dt, Middle(cell), {}, events); };
    for (int i = 0; i < 6; ++i) stay({i * 4 - 8, 1}, 80);
    assert(Count(events, Raised::Left) == 6 && traces.Fresh().size() == 6);
    // The seventh ages the first one, left alone for 25 s.
    stay({1, 9}, 80);
    assert(Count(events, Raised::Left) == 7 && Count(events, Raised::Aged) == 1 && traces.Fresh().size() == 6);
    assert(Only(events, Raised::Aged).area == (Key{{-1, 0}, Kind::Block, 0}));

    // With every other one too young it waits.
    Traces young;
    events.clear();
    for (int i = 0; i < 6; ++i) assert(young.LeaveAt(floor.map, {i * 4 - 8, 1}, events));
    assert(!young.LeaveAt(floor.map, {1, 9}, events) && young.Areas().size() == 6);
    assert(!young.LeaveAt(floor.map, {-8, 1}, events)); // Fresh already.
}

static void LeavingTheMap() {
    Floor floor;
    Traces traces;
    Traces::Events events;
    const auto at = Middle({1, 1});
    assert(traces.LeaveAt(floor.map, {1, 1}, events));
    traces.Tick(floor.map, .01f, Middle({9, 9}), {}, events);
    const float hold = traces.Areas().begin()->second.hold;
    assert(hold >= 45.f && hold <= 90.f);
    traces.Tick(floor.map, hold - 1.f, Middle({9, 9}), {}, events);
    events.clear();
    // It goes a second before the trace would age: the ageing comes three to five seconds after it went.
    traces.Tick(floor.map, 0.f, {}, {}, events);
    float gone = 0.f;
    while (Count(events, Raised::Aged) == 0) traces.Tick(floor.map, 1.f / 64.f, {}, {}, events), gone += 1.f / 64.f;
    assert(gone >= 3.f && gone <= 5.1f);
    (void)at;
}

static void WhereNone() {
    Floor floor;
    Traces traces;
    Traces::Events events;
    // A block does without the cells that take none, and has none at all with three left.
    floor.never = {{0, 0}, {1, 0}};
    assert(traces.LeaveAt(floor.map, {2, 2}, events) && events.back().cells == 14 && !traces.IsTraceCell({1, 0}));
    for (int y = 0; y < 4; ++y) for (int x = 4; x < 8; ++x) if (x + y > 5) floor.never.insert({x, y});
    assert(!traces.LeaveAt(floor.map, {4, 0}, events));
    // A room takes one whole or not.
    floor.chunks[{1, 0}].rooms = {{0, 0, 3, 3}};
    floor.never.insert({8, 0});
    assert(!traces.LeaveAt(floor.map, {10, 2}, events));
    // Not built.
    assert(!traces.LeaveAt(floor.map, {99, 99}, events));

    // The goal moves: a trace that holds one of its cells goes, and so does a rearranged chunk's.
    assert(traces.LeaveAt(floor.map, {1, 9}, events) && traces.LeaveAt(floor.map, {-3, 1}, events));
    events.clear();
    floor.never.insert({2, 2});
    traces.Replan(floor.map, false, {}, events);
    assert(events.size() == 1 && Only(events, Raised::Removed).area == (Key{{0, 0}, Kind::Block, 0}));
    traces.ShiftChunk(floor.map, {0, 1}, events);
    assert(events.size() == 2 && events.back().area == (Key{{0, 1}, Kind::Block, 0}));
    traces.Reset(events);
    assert(events.size() == 3 && traces.Areas().empty() && traces.Fresh().empty());
}

static void Live() {
    Floor floor;
    Traces traces;
    Traces::Events events;
    const auto player = Middle({0, 0});
    const auto near = [&](float metres) { traces.Tick(floor.map, 1.f / 16.f, Point{player.x + metres, 0.f, player.z}, player, events); };
    near(12.2f);
    assert(!traces.Live());
    near(11.9f);
    assert(traces.Live() && traces.LiveNear() > 0.f && traces.LiveNear() < .02f && Count(events, Raised::LiveOn) == 1);
    near(12.4f);
    assert(traces.Live());
    near(12.6f);
    assert(!traces.Live() && Count(events, Raised::LiveOff) == 1);

    // A wall or a door between them ends it, glass does not.
    for (const auto kind : {EdgeKind::Wall, EdgeKind::Door, EdgeKind::Window, EdgeKind::Arch}) {
        floor.Set({1, 0}, {2, 0}, kind);
        near(9.f);
        assert(traces.Live() == (kind == EdgeKind::Window || kind == EdgeKind::Arch));
    }
    // A wall near it begins to change: its face, half way between the two cells.
    floor.Set({3, 0}, {3, 1}, EdgeKind::Wall);
    events.clear();
    near(13.f);
    near(9.f);
    const auto& wall = Only(events, Raised::WallLive);
    assert(wall.at.x == 10.5f && wall.at.z == 3.f);

    // Straight through a corner either way round has to be open.
    floor.edges.clear();
    assert(Traces::OpenBetween(floor.map, Middle({0, 0}), Middle({1, 1})));
    floor.Set({0, 0}, {1, 0}, EdgeKind::Wall);
    assert(Traces::OpenBetween(floor.map, Middle({0, 0}), Middle({1, 1})));
    floor.Set({0, 1}, {1, 1}, EdgeKind::Wall);
    assert(!Traces::OpenBetween(floor.map, Middle({0, 0}), Middle({1, 1})));
}

int main() {
    Areas();
    Dwell();
    Cap();
    LeavingTheMap();
    WhereNone();
    Live();
    std::cout << "Relay traces: areas, dwell, cap, leaving, exclusions and nearness passed\n";
}
