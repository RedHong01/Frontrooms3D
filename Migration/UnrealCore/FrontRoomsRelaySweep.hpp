#pragma once

#include "FrontRoomsRelayPlacement.hpp"

#include <array>
#include <vector>

namespace frontrooms::migration::relay {

class RecentHeading final {
public:
    void Sample(float seconds, Point feet) {
        current_ = feet;
        clock_ -= seconds;
        if (count_ && clock_ > 0.f) return;
        clock_ = 1.f;
        feet_[next_] = feet;
        next_ = (next_ + 1) % feet_.size();
        count_ = std::min(count_ + 1, feet_.size());
    }

    Point Direction(Point forward) const {
        using namespace placement_detail;
        if (count_) {
            const Point walk = Subtract(current_,
                feet_[count_ < feet_.size() ? 0 : next_]);
            const float lengthSquared = FlatDot(walk, walk);
            if (lengthSquared >= 4.f)
                return {walk.x / std::sqrt(lengthSquared), 0.f, walk.z / std::sqrt(lengthSquared)};
        }
        const float lengthSquared = FlatDot(forward, forward);
        if (lengthSquared <= 1e-6f) return {0.f, 0.f, 1.f};
        return {forward.x / std::sqrt(lengthSquared), 0.f, forward.z / std::sqrt(lengthSquared)};
    }

private:
    std::array<Point, 8> feet_{};
    Point current_{};
    std::size_t count_ = 0, next_ = 0;
    float clock_ = 0.f;
};

struct SweepPoint final {
    GridCoord cell;
    float warningMetres = 0;
    float order = 0;
};

struct SweepPlan final {
    Arrival placement;
    std::vector<GridCoord> waypoints;
    int tried = 0;
    bool ruleB = false;
};

enum class SweepDoors { None, Licensed, Openable, All };

struct SweepMap final {
    const PlacementQueries& map;
    std::function<GridCoord(GridCoord)> zone;
    std::function<bool(GridCoord, GridCoord)> openableDoor;
    std::function<bool(GridCoord, GridCoord)> licensedDoor;
};

inline constexpr float SweepMinWarning = 21.f;
inline constexpr float SweepMaxFirstWarning = 30.f;
inline constexpr int SweepMaxWaypoints = 4;
inline constexpr int SweepFirstTries = 12;
inline constexpr float SweepSeconds[] = {40, 45, 50, 55, 60};

inline placement_detail::Walk WalkSweep(const SweepMap& world, GridCoord start, int reach, SweepDoors doors,
    const PathField& player, Point feet, float minimumWarning = 0.f) {
    using namespace placement_detail;
    PlacementQueries query;
    query.built = [&](GridCoord cell) {
        return world.map.built(cell) &&
            (minimumWarning <= 0.f || WarningAt(player, cell, world.map.center(cell), feet) >= minimumWarning);
    };
    query.sanctuary = world.map.sanctuary;
    query.passage = [&](GridCoord a, GridCoord b) -> AcousticPassage {
        const AcousticPassage passage = world.map.passage(a, b);
        if (passage.kind != EdgeKind::Door || passage.cost < ShutOpening || doors == SweepDoors::All)
            return passage;
        if (doors == SweepDoors::Openable && world.openableDoor(a, b)) return passage;
        if (doors == SweepDoors::Licensed && world.licensedDoor(a, b)) return passage;
        return {};
    };
    return Walk(query, start, reach);
}

inline bool SweepCandidate(const SweepMap& world, GridCoord cell) {
    return world.map.built(cell) && !world.map.sanctuary(cell) && !world.map.nearStation(cell);
}

inline std::vector<SweepPoint> SweepFirstCandidates(const SweepMap& world, GridCoord playerCell, Point feet,
    Point heading, Point forward, const PathField& player) {
    using namespace placement_detail;
    if (FlatDot(heading, heading) < 1e-6f) heading = forward;
    const float lengthSquared = FlatDot(heading, heading);
    if (lengthSquared <= 1e-6f) heading = {0.f, 0.f, 1.f};
    else {
        const float length = std::sqrt(lengthSquared);
        heading = {heading.x / length, 0.f, heading.z / length};
    }

    const auto playerZone = world.zone(playerCell);
    const auto walk = WalkSweep(world, playerCell, 24, SweepDoors::All, player, feet);
    std::vector<SweepPoint> candidates;
    for (const auto& visit : walk.Visits()) {
        const GridCoord cell = visit.cell;
        if (!SweepCandidate(world, cell)) continue;
        const Point centre = world.map.center(cell);
        const float warning = WarningAt(player, cell, centre, feet);
        if (warning < SweepMinWarning || warning > SweepMaxFirstWarning) continue;
        const Point direction = Subtract(centre, feet);
        const float square = FlatDot(direction, direction);
        if (square < 1e-4f) continue;
        const float length = std::sqrt(square);
        const float dot = FlatDot({direction.x / length, 0.f, direction.z / length}, heading);
        if (dot < 0.f) continue;
        const bool other = world.zone(cell) != playerZone;
        const int priority = other && dot >= .5f ? 0 : other ? 1 : 2;
        candidates.push_back({cell, warning, priority * 4.f - dot});
    }
    std::stable_sort(candidates.begin(), candidates.end(),
        [](const SweepPoint& a, const SweepPoint& b) { return a.order < b.order; });
    return candidates;
}

inline bool NearSweepPoint(GridCoord cell, const std::vector<GridCoord>& used) {
    return std::any_of(used.begin(), used.end(), [cell](GridCoord other) {
        return std::max(std::abs(cell.x - other.x), std::abs(cell.y - other.y)) <= 2;
    });
}

inline std::vector<GridCoord> SweepRemaining(const SweepMap& world, GridCoord first, Point feet,
    const PathField& player, std::uint32_t& rng) {
    using namespace placement_detail;
    std::vector<GridCoord> points{first};
    const auto zone = world.zone(first);
    while (points.size() < SweepMaxWaypoints) {
        // Source picks on the shortest open paths, then checks that whole path's warning clearance.
        const auto walk = WalkSweep(world, points.back(), 12, SweepDoors::None, player, feet);
        std::vector<GridCoord> sameZone, other;
        const auto& visits = walk.Visits();
        for (std::size_t i = 1; i < visits.size(); ++i) {
            const auto& visit = visits[i];
            if (visit.steps < 3 || !SweepCandidate(world, visit.cell) || NearSweepPoint(visit.cell, points)) continue;
            bool keepsOff = true;
            for (std::size_t index = i; index > 0; index = visits[index].parent) {
                const GridCoord cell = visits[index].cell;
                if (WarningAt(player, cell, world.map.center(cell), feet) >= SweepMinWarning) continue;
                keepsOff = false;
                break;
            }
            if (!keepsOff) continue;
            (world.zone(visit.cell) == zone ? sameZone : other).push_back(visit.cell);
        }
        const auto& pool = sameZone.empty() ? other : sameZone;
        if (pool.empty()) break;
        points.push_back(pool[PickIndex(rng, pool.size())]);
    }
    return points;
}

// Request placement through the same Arrive rule ladder and real geometry probes as every dispatch.
// A non-null safe region applies the W>=21 rule to all candidate paths; fallback uses exact rule B.
template<typename Place>
std::optional<SweepPlan> SelectSweep(const SweepMap& world, const PlacementRequest& request, Point heading,
    std::uint32_t& rng, Place place) {
    using namespace placement_detail;
    PathField player(PlayerFieldCap);
    BuildField(player, world.map, request.playerCell);
    const auto first = SweepFirstCandidates(world, request.playerCell, request.playerFeet, heading, request.playerForward, player);
    if (first.empty()) return {};

    std::vector<GridCoord> tried;
    for (const auto& candidate : first) {
        if (NearSweepPoint(candidate.cell, tried)) continue;
        tried.push_back(candidate.cell);
        const auto safe = WalkSweep(world, candidate.cell, 20, SweepDoors::Openable, player, request.playerFeet, SweepMinWarning);
        const float minWarning = request.relaxed ? 36.f : 42.f;
        const bool mayPlace = std::any_of(safe.Visits().begin(), safe.Visits().end(), [&](const auto& visit) {
            return WarningAt(player, visit.cell, world.map.center(visit.cell), request.playerFeet) >= minWarning;
        });
        if (mayPlace) {
            if (const auto arrival = place(candidate.cell, &safe, false))
                return SweepPlan{*arrival, SweepRemaining(world, candidate.cell, request.playerFeet, player, rng),
                    static_cast<int>(tried.size()), false};
        }
        if (tried.size() >= SweepFirstTries) break;
    }
    const GridCoord best = first.front().cell;
    if (const auto arrival = place(best, nullptr, true))
        return SweepPlan{*arrival, SweepRemaining(world, best, request.playerFeet, player, rng),
            static_cast<int>(tried.size()), true};
    return {};
}

} // namespace frontrooms::migration::relay
