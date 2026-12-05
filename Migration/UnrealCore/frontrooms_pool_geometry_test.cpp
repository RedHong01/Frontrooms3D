#include "FrontRoomsPoolWalk.hpp"

#include <cassert>
#include <cmath>

namespace
{
    bool Near(float left, float right)
    {
        return std::abs(left - right) < .0001f;
    }
}

int main()
{
    using namespace frontrooms::migration;
    using namespace frontrooms::migration::pool;

    const CellTerrain slope{.floorY = -.15f, .slopeX = .1f, .slopeZ = -.05f};
    assert(Near(slope.FloorAt(1.5f, 1.5f), -.15f));
    assert(Near(slope.EdgeFloor(1, 0), 0.f));
    assert(Near(slope.EdgeFloor(0, 1), -.225f));
    assert(Near(slope.LowestFloor(), -.375f));
    assert(Near(slope.HighestFloor(), .075f));
    assert(StairTreads(slope).empty());

    // PC_Hall in the Scene 4 route, A at (2, 26), exported by Unity 6000.6.3f1.
    CellTerrain hall{
        .water = Water::Wade, .connector = Connector::Stair,
        .floorY = -.15f, .waterY = -.12f, .stairDir = 0, .stairRisers = 6,
        .stairRise = .17f, .stairRun = .28f
    };
    assert(hall.HasWater());
    assert(Near(hall.FloorAt(1.5f, .84f), -.66f));
    assert(Near(hall.StepAt(1.5f, .14f), -.32f));
    assert(Near(hall.StepAt(1.5f, .84f), -.83f));
    const auto treads = StairTreads(hall);
    assert(treads.size() == 7);
    assert(Near(treads.front().start, 0.f) && Near(treads.front().end, .28f));
    assert(treads.front().nosing && !treads.front().collides);
    assert(treads.back().collides && !treads.back().nosing);
    assert(Near(treads.back().start, 1.68f) && Near(treads.back().end, 3.f));
    const auto ramp = StairRamp(hall);
    assert(Near(ramp.top, -.15f) && Near(ramp.bottom, -1.17f));
    assert(Near(ramp.start, 0.f) && Near(ramp.end, 1.68f));
    assert(Near(hall.EdgeFloor(0, 1), -1.17f));
    assert(Near(hall.EdgeFloor(0, -1), -.15f));

    hall.stairDir = 1;
    assert(Near(hall.FloorAt(.84f, 1.5f), -.66f));
    assert(Near(hall.EdgeFloor(1, 0), -1.17f));
    hall.stairDir = 2;
    assert(Near(hall.FloorAt(1.5f, 2.16f), -.66f));
    assert(Near(hall.EdgeFloor(0, -1), -1.17f));
    hall.stairDir = 3;
    assert(Near(hall.FloorAt(2.16f, 1.5f), -.66f));
    assert(Near(hall.EdgeFloor(-1, 0), -1.17f));

    hall.stairFrom = .4f;
    const auto landing = StairTreads(hall);
    assert(landing.size() == 8);
    assert(landing.front().collides && landing.front().nosing);
    assert(Near(landing.front().start, 0.f) && Near(landing.front().end, .4f));
    assert(Near(landing.front().top, -.15f));
    assert(Near(hall.StepAt(2.8f, 1.5f), -.15f));
    assert(!Walkable(EdgeKind::Wall) && !Walkable(EdgeKind::Window));
    assert(Walkable(EdgeKind::Open) && Walkable(EdgeKind::Arch) && Walkable(EdgeKind::Door));
    const CellTerrain flat{};
    const CellTerrain drop{.floorY = -.31f};
    const CellTerrain step{.floorY = .30f};
    assert(CanStep(flat, drop, EdgeKind::Door, {0, 1}));
    assert(!CanStep(drop, flat, EdgeKind::Door, {0, -1}));
    assert(CanStep(flat, step, EdgeKind::Arch, {1, 0}));
    assert(!CanStep(flat, flat, EdgeKind::Window, {1, 0}));
    assert(!CanStep(flat, flat, EdgeKind::Open, {1, 1}));

    const CellRect room{-2, -1, 2, 2};
    const GridCoord start{-2, -1};
    const GridCoord corner{-1, 0};
    const GridCoord east{-1, -1};
    const auto tree = WalkTree::Search(start, [&](GridCoord, GridCoord next) {
        return room.Contains(next.x, next.y);
    });
    const auto path = tree.PathTo(corner);
    assert(tree.Order().size() == 4 && tree.Order()[1] == east);
    assert(path && *path == (std::vector<GridCoord>{start, east, corner}));
    assert(!tree.PathTo({0, 0}));
}
