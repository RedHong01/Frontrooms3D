#pragma once

#include "FrontRoomsStairExitPlanner.hpp"

namespace frontrooms::migration {

struct VestibuleFloorSeedPlan final {
    std::int32_t seed = 0, tries = 0;
    bool standard = false, leadsOn = false, placardWest = false;
};

namespace vestibule_seed_detail {

inline constexpr int MaxSeedTries = 256;
struct Candidate { bool standard = false, leadsOn = false, placardWest = false, exitOnFoot = true; };

template<class Edges>
bool LeadsPastNorthDoor(Edges& edges, GridCoord door, GridCoord vestibule) {
    using namespace stair_floor_detail;
    const auto ahead = Add(door, {0, 1});
    if (!Walkable(edges.Edge(door, ahead))) return false;

    std::set<GridCoord, CoordLess> seen{ahead, door};
    std::queue<GridCoord> queue;
    queue.push(ahead);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || next == vestibule || !Walkable(edges.Edge(cell, next))) continue;
            seen.insert(next);
            if (seen.size() >= LeadsOnCells) return true;
            queue.push(next);
        }
    }
    return false;
}

template<class Probe>
VestibuleFloorSeedPlan Choose(std::int32_t runSeed, std::int32_t floor, Probe&& probe) {
    std::optional<VestibuleFloorSeedPlan> standardOnly, leadsOnly;
    for (int attempt = 0; attempt < MaxSeedTries; ++attempt) {
        const auto seed = StairFloorSeed(runSeed, floor, attempt);
        const bool acceptNonstandard = !standardOnly && !leadsOnly;
        const Candidate candidate = probe(seed, acceptNonstandard);
        if (!candidate.leadsOn) continue;

        const VestibuleFloorSeedPlan result{seed, attempt + 1, candidate.standard, true, candidate.placardWest};
        if (candidate.standard && candidate.placardWest && candidate.exitOnFoot) return result;
        if (!candidate.standard && acceptNonstandard) leadsOnly = result;
        else if (candidate.standard && !standardOnly) standardOnly = result;
    }
    if (standardOnly) return *standardOnly;
    if (leadsOnly) return *leadsOnly;
    return {StairFloorSeed(runSeed, floor, 0), MaxSeedTries, false, false, false};
}

} // namespace vestibule_seed_detail

// FrontRoomsExitPlanner.SeedFor for a one-cell C22 vestibule. exitOnFoot is
// the test c6fbf18f added: the floor has an EXIT reached without glass.
inline VestibuleFloorSeedPlan PlanVestibuleFloorSeed(MapSettings settings, const std::vector<RoomModuleData>& modules,
    std::int32_t runSeed, std::int32_t floor, GridCoord exitCell, std::int32_t tier, bool exitOnFoot = false) {
    using namespace stair_floor_detail;
    using namespace vestibule_seed_detail;
    const auto door = Add(exitCell, {0, 1});
    return Choose(runSeed, floor, [&](std::int32_t seed, bool acceptNonstandard) {
        settings.seed = seed;
        MapGenerator generator(settings, modules);
        const auto zone = generator.ZoneOf(door);
        const bool standard = zone.height == ZoneHeight::Standard && zone.theme == ZoneTheme::Level0;
        if (!standard && !acceptNonstandard) return Candidate{};
        Chunks chunks{generator, nullptr, std::max(tier, 1), {}};
        if (!LeadsPastNorthDoor(chunks, door, exitCell)) return Candidate{standard, false, false};

        const auto west = Add(door, {-1, 0});
        const bool placard = standard && chunks.Edge(door, west) == EdgeKind::Open &&
            chunks.Edge(west, Add(west, {0, -1})) == EdgeKind::Wall;
        return Candidate{standard, true, placard, !exitOnFoot || !placard
            || stair_exit_detail::ExitOnFoot(chunks, {exitCell.x, exitCell.y, 1, 1}, door, seed, false)};
    });
}

} // namespace frontrooms::migration
