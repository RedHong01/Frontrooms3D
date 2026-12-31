#include "FrontRoomsRelaySteering.hpp"

#include <cassert>
#include <iostream>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

namespace {

constexpr float Radius = .3f;

struct Box final {
    float minX, minZ, maxX, maxZ;
    bool furniture;
};

float DistanceTo(const Box& box, float x, float z) {
    const float dx = std::max({box.minX - x, 0.f, x - box.maxX}), dz = std::max({box.minZ - z, 0.f, z - box.maxZ});
    return std::sqrt(dx * dx + dz * dz);
}

struct Room final {
    std::vector<Box> boxes;
    int tests = 0;

    bool Fits(Point feet, bool furniture) const {
        for (const Box& box : boxes)
            if ((furniture || !box.furniture) && DistanceTo(box, feet.x, feet.z) < Radius) return false;
        return true;
    }

    // Like a physics sweep, it does not see what the body already stands in.
    bool Clear(Point from, Point to, bool furniture) const {
        const float length = std::hypot(to.x - from.x, to.z - from.z);
        const int steps = std::max(1, static_cast<int>(length / .005f));
        for (const Box& box : boxes) {
            if ((!furniture && box.furniture) || DistanceTo(box, from.x, from.z) < Radius) continue;
            for (int i = 1; i <= steps; ++i) {
                const float share = static_cast<float>(i) / steps;
                if (DistanceTo(box, from.x + (to.x - from.x) * share, from.z + (to.z - from.z) * share) < Radius - .001f) return false;
            }
        }
        return true;
    }

    SteeringProbe Probe() const {
        return {[this](Point feet, bool furniture) { return Fits(feet, furniture); },
            [this](Point from, Point to, bool furniture) { return Clear(from, to, furniture); },
            [](GridCoord cell) { return cell.x >= -4 && cell.x <= 4 && cell.y >= -4 && cell.y <= 4; }};
    }
};

struct Walk final {
    bool arrived = false;
    float seconds = 0.f, length = 0.f;
    bool touched = false;
    Point feet;
};

Walk Go(RelaySteering& steering, const Room& room, Point feet, Point target, bool last, std::optional<GridCoord> enter,
    float speed = 5.2f, float limit = 8.f) {
    constexpr float dt = 1.f / 60.f;
    const auto probe = room.Probe();
    Walk walk;
    walk.feet = feet;
    while (walk.seconds < limit) {
        const Point before = walk.feet;
        walk.arrived = steering.Move(walk.feet, target, speed * dt, dt, last, enter, probe);
        walk.seconds += dt;
        const float moved = std::hypot(walk.feet.x - before.x, walk.feet.z - before.z);
        assert(moved <= speed * dt + 1e-4f);
        walk.length += moved;
        // It never enters a wall, and furniture only when it says so.
        assert(room.Fits({walk.feet.x, 0.f, walk.feet.z}, false));
        if (!room.Fits(walk.feet, true)) walk.touched = true;
        if (walk.arrived) break;
        if (enter && static_cast<int>(std::floor(walk.feet.x / 3.f)) == enter->x && static_cast<int>(std::floor(walk.feet.z / 3.f)) == enter->y) {
            walk.arrived = true;
            break;
        }
    }
    return walk;
}

} // namespace

int main() {
    // An empty room: straight.
    {
        Room room;
        RelaySteering steering;
        const Walk walk = Go(steering, room, {.5f, 0.f, 1.5f}, {5.5f, 0.f, 1.5f}, true, {});
        assert(walk.arrived && walk.length < 5.001f && steering.Detours() == 0 && steering.Ghosts() == 0);
    }

    // A desk across the straight line between two doorways: round it, without a touch.
    {
        Room room;
        room.boxes.push_back({2.2f, .9f, 2.9f, 2.4f, true});
        RelaySteering steering;
        const Walk walk = Go(steering, room, {.5f, 0.f, 1.5f}, {5.5f, 0.f, 1.5f}, true, {});
        assert(walk.arrived && !walk.touched && steering.Detours() >= 1 && steering.Ghosts() == 0);
        assert(walk.length > 5.f && walk.length < 6.2f);
    }

    // Crossing into the next cell past a desk that stands at the opening: anywhere inside that cell will do.
    {
        Room room;
        room.boxes = {{2.92f, -9.f, 3.08f, 1.f, false}, {2.92f, 2.f, 3.08f, 9.f, false}, {3.6f, .7f, 4.3f, 1.8f, true}};
        RelaySteering steering;
        const Walk walk = Go(steering, room, {.6f, 0.f, 1.5f}, {3.35f, 0.f, 1.5f}, false, GridCoord{1, 0});
        assert(walk.arrived && !walk.touched);
    }

    // Shelves from wall to wall: no way round, so it passes through them and is itself again behind them.
    {
        Room room;
        room.boxes = {{-9.f, -.08f, 9.f, .08f, false}, {-9.f, 2.92f, 9.f, 3.08f, false}, {2.f, .08f, 2.6f, 2.92f, true}};
        RelaySteering steering;
        const Walk walk = Go(steering, room, {.6f, 0.f, 1.5f}, {4.4f, 0.f, 1.5f}, false, GridCoord{1, 0});
        assert(walk.arrived && walk.touched && steering.Ghosts() >= 1);
        // The next leg starts clear of them.
        RelaySteering fresh;
        const Walk on = Go(fresh, room, {3.4f, 0.f, 1.5f}, {5.5f, 0.f, 1.5f}, true, {});
        assert(on.arrived && !on.touched && !fresh.Ghosting());
    }

    // A last point inside a desk: it searches beside the desk.
    {
        Room room;
        room.boxes.push_back({3.8f, .8f, 5.2f, 2.2f, true});
        RelaySteering steering;
        const Walk walk = Go(steering, room, {.5f, 0.f, 1.5f}, {4.5f, 0.f, 1.5f}, true, {});
        assert(walk.arrived && !walk.touched && walk.feet.x < 3.6f && walk.feet.x > 3.f);
    }

    // A leg keeps its first cell while a detour leads through the cell beside it.
    {
        Room room;
        room.boxes.push_back({2.2f, .9f, 2.9f, 2.4f, true});
        RelaySteering steering;
        const auto probe = room.Probe();
        Point feet{.5f, 0.f, 1.5f};
        assert((steering.LegFrom({0, 0}, {1, 0}) == GridCoord{0, 0}));
        steering.Move(feet, {3.35f, 0.f, 1.5f}, .05f, 1.f / 60.f, false, GridCoord{1, 0}, probe);
        assert(steering.OnDetour());
        assert((steering.LegFrom({0, -1}, {1, 0}) == GridCoord{0, 0}));
        steering.Reset();
        assert((steering.LegFrom({0, -1}, {1, 0}) == GridCoord{0, -1}));
    }

    std::cout << "relay steering ok\n";
    return 0;
}
