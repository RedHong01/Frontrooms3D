#include "FrontRoomsWayCueToward.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <utility>
#include <vector>

using namespace frontrooms::migration;
using namespace frontrooms::migration::way_cue;

namespace {

constexpr GridCoord Sides[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

// A piece of map: the cells there are, walled round, with single sides changed by hand.
struct Plan final {
    std::set<std::pair<int, int>> cells;
    std::map<std::pair<std::pair<int, int>, std::pair<int, int>>, relay::AcousticPassage> sides;

    void Room(int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) cells.insert({x, y});
    }
    void Side(GridCoord a, GridCoord b, relay::AcousticPassage passage) { sides[std::minmax(std::pair{a.x, a.y}, std::pair{b.x, b.y})] = passage; }
    bool Built(GridCoord c) const { return cells.count({c.x, c.y}) != 0; }
    relay::AcousticPassage Passage(GridCoord a, GridCoord b) const {
        if (!Built(a) || !Built(b)) return {EdgeKind::Wall, relay::Unreachable};
        const auto found = sides.find(std::minmax(std::pair{a.x, a.y}, std::pair{b.x, b.y}));
        return found == sides.end() ? relay::AcousticPassage{EdgeKind::Open, 0.f} : found->second;
    }
};

relay::Point Middle(GridCoord cell) { return {(cell.x + .5f) * 3.f, 0.f, (cell.y + .5f) * 3.f}; }

struct Scene final {
    Plan plan;
    relay::RelayWay way;
    WarnSquares squares;

    void Put(relay::Point at, bool moving = false, relay::Point heading = {}, float clock = 0.f, bool changed = false) {
        const auto built = [&](GridCoord c) { return plan.Built(c); };
        const auto passage = [&](GridCoord a, GridCoord b) { return plan.Passage(a, b); };
        way.Build(at, moving, heading, built, passage);
        squares.Refresh(at, way.AheadCell(), changed, clock, built, passage);
    }

    template <class Last> std::vector<TowardArrow> Arrows(GridCoord relay, GridCoord player, Last&& last) const {
        return ChooseTowardArrows(relay, player, squares, [&](GridCoord c) { return way.Body(c); }, [&](GridCoord c) { return way.Ahead(c); },
            [&](GridCoord a, GridCoord b) {
                const auto kind = plan.Passage(a, b).kind;
                return kind != EdgeKind::Wall && kind != EdgeKind::Window;
            }, last);
    }
};

const TowardArrow* Find(const std::vector<TowardArrow>& arrows, GridCoord cell) {
    for (const auto& arrow : arrows) if (arrow.cell == cell) return &arrow;
    return nullptr;
}

} // namespace

static void Squares() {
    // A long corridor: whole cells up to the reach, five on either side of the Relay in the middle one's middle.
    Scene scene;
    scene.plan.Room(-20, 0, 20, 0);
    scene.Put(Middle({0, 0}));
    assert(scene.squares.Size() == 11 && scene.squares.Contains({5, 0}) && !scene.squares.Contains({6, 0}));
    // It keeps still until the Relay has gone three metres.
    scene.Put({1.5f + 2.9f, 0.f, 1.5f}, false, {}, 1.f);
    assert(scene.squares.Size() == 11);
    // What it has left stays for four seconds after.
    scene.Put(Middle({2, 0}), false, {}, 2.f);
    assert(scene.squares.Contains({7, 0}) && scene.squares.Contains({-5, 0}));
    scene.Put(Middle({4, 0}), false, {}, 7.f);
    assert(scene.squares.Contains({9, 0}) && !scene.squares.Contains({-5, 0}));

    // A row of squares runs on to a wall within two of its edge.
    Scene shorter;
    shorter.plan.Room(-20, 0, 7, 0);
    shorter.Put(Middle({0, 0}));
    assert(shorter.squares.Contains({7, 0}) && !shorter.squares.Contains({-6, 0}));
    shorter.squares.Clear();
    assert(shorter.squares.Size() == 0);

    // In an open hall no square stands alone.
    Scene hall;
    hall.plan.Room(-20, -20, 20, 20);
    hall.Put(Middle({0, 0}));
    hall.squares.ForEach([&](GridCoord cell) {
        int beside = 0;
        for (const auto side : Sides) beside += hall.squares.Contains({cell.x + side.x, cell.y + side.y});
        assert(beside >= 2);
    });
}

static void Directions() {
    Scene scene;
    scene.plan.Room(-3, 0, 6, 0);
    scene.plan.Room(3, 0, 3, 6);
    scene.Put(Middle({0, 0}));
    const auto none = [](GridCoord) { return -1; };
    auto arrows = scene.Arrows({0, 0}, {0, 0}, none);
    assert(!Find(arrows, {0, 0}));
    assert(Find(arrows, {-1, 0})->direction == 0 && Find(arrows, {2, 0})->direction == 2);
    assert(Find(arrows, {3, 1})->direction == 3); // Round the corner, not straight at it.
    // Far from the player no slot of the cue can hold it.
    assert(scene.Arrows({0, 0}, {40, 0}, none).empty());

    // Two ways of one length: the one it already points holds while it still leads there.
    Scene ring;
    ring.plan.Room(0, 0, 2, 2);
    ring.plan.cells.erase({1, 1});
    ring.Put(Middle({0, 0}));
    arrows = ring.Arrows({0, 0}, {0, 0}, none);
    const int first = Find(arrows, {2, 2})->direction;
    assert(first == 2 && ring.way.Body({1, 2}) == ring.way.Body({2, 1}));
    arrows = ring.Arrows({0, 0}, {0, 0}, [](GridCoord cell) { return cell == GridCoord{2, 2} ? 3 : -1; });
    assert(Find(arrows, {2, 2})->direction == 3);
    ring.plan.Side({2, 1}, {2, 2}, {EdgeKind::Wall, relay::Unreachable});
    ring.Put(Middle({0, 0}));
    arrows = ring.Arrows({0, 0}, {0, 0}, [](GridCoord cell) { return cell == GridCoord{2, 2} ? 3 : -1; });
    assert(Find(arrows, {2, 2})->direction == 2);

    // Ahead of a walking Relay the arrows are out before it comes, and point back at it.
    Scene walk;
    walk.plan.Room(-20, 0, 20, 0);
    walk.Put(Middle({0, 0}));
    assert(!Find(walk.Arrows({0, 0}, {0, 0}, none), {7, 0}));
    walk.squares.Clear();
    walk.Put(Middle({0, 0}), true, {1.f, 0.f, 0.f});
    assert(Find(walk.Arrows({0, 0}, {0, 0}, none), {7, 0})->direction == 2);
}

static void Turning() {
    constexpr float dt = 1.f / 60.f;
    const GridCoord cell{4, 5};
    const int slot = wayfinding::CalmRoute::Slot(cell);
    const auto built = [](GridCoord) { return true; };
    std::vector<Texel> own(Slots), drawn(Slots);
    const std::span<const Texel, Slots> under(own.data(), Slots);
    const std::span<Texel, Slots> pixels(drawn.data(), Slots);
    const std::array east{TowardArrow{cell, 0}}, north{TowardArrow{cell, 1}};
    const auto paint = [&] { drawn = own; };

    // It waits for the print's first picture, then turns out and holds.
    TowardLayer layer;
    layer.Tell(east, under);
    for (int i = 0; i < 30; ++i) layer.Tick(dt, false, false, false, built, under);
    assert(layer.Active() && layer.Find(cell)->turn == 0.f && layer.DirectionOf(cell) == 0 && layer.DirectionOf({9, 9}) == -1);
    float most = 0.f;
    for (int i = 0; i < 120; ++i) layer.Tick(dt, false, false, true, built, under), most = std::max(most, layer.Find(cell)->turn);
    assert(most > 1.05f && std::abs(layer.Find(cell)->turn - 1.f) < .02f);
    paint();
    layer.Paint(pixels);
    assert(drawn[slot].from == TurnStates && drawn[slot].to == TurnStates && drawn[slot].alpha == 0 + 4 * TowardLayer::Message);

    // Another direction: back to the print first, and only there it says the new one.
    layer.Tell(north, under);
    bool changed = false;
    for (int i = 0; i < 240; ++i) {
        const float before = layer.Find(cell)->turn;
        layer.Tick(dt, false, false, true, built, under);
        const bool now = layer.Find(cell)->code == 1 + 4 * TowardLayer::Message;
        if (now && !changed) assert(before < .1f);
        changed |= now;
    }
    assert(changed && layer.Find(cell)->turn > .95f);
    // Frozen it holds what it shows.
    const float held = layer.Find(cell)->turn;
    layer.Tell({}, under);
    layer.Tick(dt, true, false, true, built, under);
    assert(layer.Find(cell)->turn == held);
    // Told no more it goes back and the cell is the machine's again.
    for (int i = 0; i < 240; ++i) layer.Tick(dt, false, false, true, built, under);
    assert(!layer.Active());

    // Reduce Motion: no overshoot. A wall that never shows its first picture is not waited for beyond two seconds.
    layer.Tell(east, under);
    most = 0.f;
    for (int i = 0; i < 360; ++i) layer.Tick(dt, false, true, false, built, under), most = std::max(most, layer.Find(cell)->turn);
    assert(most <= 1.001f && most > .95f);
    layer.Drop();
    assert(!layer.Active());

    // Over an arrow that already points the way out it starts from that turn, and gives it back at the end.
    own[slot] = {TurnStates, TurnStates, 255, 1 + 4 * 1};
    layer.Tell(east, under);
    assert(layer.Find(cell)->turn == 1.f && layer.Find(cell)->code == 5);
    for (int i = 0; i < 240; ++i) layer.Tick(dt, false, false, true, built, under);
    assert(layer.Find(cell)->code == 0 + 4 * TowardLayer::Message);
    layer.Tell({}, under);
    for (int i = 0; i < 300; ++i) layer.Tick(dt, false, false, true, built, under);
    assert(!layer.Active());
}

// A corridor along +x from cell 0, with a turn up at its end; the built map ends at x = 20.
static void ArrowsAhead() {
    const auto inside = [](GridCoord c) { return (c.y == 0 && c.x >= 0 && c.x < 20) || (c.x == 9 && c.y >= 0 && c.y <= 4); };
    wayfinding::Topology map;
    map.isReserved = [](GridCoord) { return false; };
    map.isBuilt = [](GridCoord c) { return c.x < 20; };
    map.edge = [&](GridCoord a, GridCoord b) {
        const bool open = (inside(a) || a.x == 20) && (inside(b) || b.x == 20) && a.y == b.y;
        return open || (a.x == 9 && b.x == 9 && inside(a) && inside(b)) ? EdgeKind::Open : EdgeKind::Wall;
    };
    map.crossing = [&](GridCoord a, GridCoord b) { return wayfinding::WalkingCost(map.edge(a, b), 0.f, false); };
    map.frontierEdge = [](GridCoord built, GridCoord) { return built.y == 0 ? EdgeKind::Open : EdgeKind::Wall; };

    wayfinding::CalmRoute calm;
    assert(ArrowsWay(calm, {0, 0}, map.isBuilt).empty());
    // The EXIT's front is the cell under it.
    calm.SetExit(GridCoord{9, 5});
    calm.Refresh(map, {4, 0}, 1);
    const auto way = ArrowsWay(calm, {5, 0}, map.isBuilt);
    assert(way.size() == 9 && way.front() == (GridCoord{5, 0}) && way[4] == (GridCoord{9, 0}) && way.back() == (GridCoord{9, 4}));
    assert(ArrowsWay(calm, {5, 2}, map.isBuilt).empty());
    // A part of the way that is no longer built is no way.
    assert(ArrowsWay(calm, {5, 0}, [&](GridCoord c) { return map.isBuilt(c) && c.y < 3; }).empty());
    // Towards a place that is not built yet: as far as the built map goes.
    calm.SetExit(GridCoord{40, 1});
    calm.Refresh(map, {4, 0}, 2);
    const auto edge = ArrowsWay(calm, {15, 0}, map.isBuilt);
    assert(edge.size() == 5 && edge.back() == (GridCoord{19, 0}));
}

int main() {
    Squares();
    Directions();
    Turning();
    ArrowsAhead();
    std::cout << "Toward arrows: squares, directions, turning and the way ahead passed\n";
}
