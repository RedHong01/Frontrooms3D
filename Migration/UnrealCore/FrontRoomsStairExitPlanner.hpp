#pragma once

#include "FrontRoomsWalkableStair.hpp"

namespace frontrooms::migration {

struct StairExitBand final {
    std::int32_t min = 14, max = 22;

    static constexpr StairExitBand ForFloor(std::int32_t floor) {
        return {14, floor <= 1 ? 18 : 22};
    }
};

struct StairExitPlan final {
    WalkableStairExit stair;
    std::int32_t distance = 0;
    StairExitBand band;
    bool widened = false, throughGlass = false, corridor = false;
    std::int32_t candidates = 0, deadEnds = 0;
    std::int32_t nearestGap = 0, nearest = 0, nearestDeadEnds = 0;
    std::int32_t beforeFrontRules = 0, rejectedHeight = 0, rejectedSightline = 0, rejectedShiftOnly = 0;
    std::int32_t lostToFrontRules = 0;
    bool walkable = true;
};

// Geometry uses EffectiveEdge. AI route checks use PassageEdge so neither
// shell serves as a shortcut through the maze. Generated chunk data is untouched.
struct StairFloorReservation final {
    CellRect startArea;
    GridCoord startDoor;
    std::optional<WalkableStairExit> exit;
    bool startAreaCleared = false;

    bool IsStart(GridCoord cell) const { return !startAreaCleared && startArea.Contains(cell.x, cell.y); }
    bool IsExit(GridCoord cell) const { return exit && exit->area.Contains(cell.x, cell.y); }
    bool IsReserved(GridCoord cell) const { return IsStart(cell) || IsExit(cell); }
    bool IsExitChunk(GridCoord coord) const { return exit && MapGenerator::ChunkOf(exit->exit) == coord; }
    void ClearStartArea() { startAreaCleared = true; }

    // a and b must be adjacent. N-prime's opening belongs to the retained
    // shell's far leaf. N's outgoing opening is a map-operated EXIT door.
    EdgeKind EffectiveEdge(GridCoord a, GridCoord b, EdgeKind generated) const {
        const auto startA = IsStart(a), startB = IsStart(b);
        if (startA || startB) {
            if (startA && startB) return EdgeKind::Open;
            const auto walkableStart = startArea.w == 1 && startArea.h == 2
                && startDoor.x == startArea.x && startDoor.y == startArea.y - 1;
            if (!walkableStart) {
                return a.x == b.x && (a.y < b.y ? startA : startB) ? EdgeKind::Open : EdgeKind::Wall;
            }
            return (a == startDoor && b == GridCoord{startArea.x, startArea.y})
                    || (b == startDoor && a == GridCoord{startArea.x, startArea.y})
                ? EdgeKind::Open : EdgeKind::Wall;
        }
        const auto exitA = IsExit(a), exitB = IsExit(b);
        if (!exitA && !exitB) return generated;
        if (exitA && exitB) return EdgeKind::Open;
        return a == exit->front || b == exit->front ? EdgeKind::Door : EdgeKind::Wall;
    }

    EdgeKind PassageEdge(GridCoord a, GridCoord b, EdgeKind generated) const {
        return IsReserved(a) || IsReserved(b) ? EdgeKind::Wall : generated;
    }
};

namespace stair_exit_detail {

using stair_floor_detail::Add;
using stair_floor_detail::Chunks;
using stair_floor_detail::CoordLess;
using stair_floor_detail::Steps;
using stair_floor_detail::Walkable;

using Distances = std::map<GridCoord, std::int32_t, CoordLess>;

inline Distances WalkDistances(Chunks& chunks, CellRect startArea, GridCoord door, std::int32_t maxSteps, bool glass,
                               CellRect avoid = {}, std::optional<GridCoord> target = {},
                               std::vector<GridCoord>* discovery = nullptr) {
    Distances distances;
    if (startArea.Contains(door.x, door.y) || avoid.Contains(door.x, door.y)) return distances;
    distances.emplace(door, 0);
    if (discovery) discovery->push_back(door);
    std::queue<GridCoord> queue;
    queue.push(door);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        if (target && cell == *target) break;
        const auto d = distances.at(cell);
        if (d >= maxSteps) continue;
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (distances.count(next) || startArea.Contains(next.x, next.y) || avoid.Contains(next.x, next.y)) continue;
            const auto edge = chunks.Edge(cell, next);
            if (edge == EdgeKind::Wall || (!glass && edge == EdgeKind::Window)) continue;
            distances.emplace(next, d + 1);
            if (discovery) discovery->push_back(next);
            queue.push(next);
        }
    }
    return distances;
}

enum class SightlineView : std::uint8_t { Clear, Window, MayGetWindow };

inline SightlineView Sightline(Chunks& chunks, const WalkableStairExit& stair) {
    auto view = SightlineView::Clear;
    const auto exitChunk = MapGenerator::ChunkOf(stair.exit);
    for (auto k = 0; k < 3; ++k) {
        const auto cell = Add(stair.front, {0, -k});
        const auto coord = MapGenerator::ChunkOf(cell);
        for (const auto step : Steps) {
            const auto other = Add(cell, step);
            if (other == stair.exit) continue;
            if (chunks.Edge(cell, other) == EdgeKind::Window) return SightlineView::Window;
            if (view != SightlineView::Clear) continue;
            const auto canShift = [&] {
                return coord != exitChunk && coord == MapGenerator::ChunkOf(other)
                    && (!chunks.carve || !chunks.carve->IsPinned(coord));
            };
            if (!chunks.visits && !canShift()) continue;
            const auto cellTall = chunks.ZoneOf(cell).height == ZoneHeight::Tall;
            const auto otherTall = chunks.ZoneOf(other).height == ZoneHeight::Tall;
            if (cellTall != otherTall && canShift()) view = SightlineView::MayGetWindow;
        }
    }
    return view;
}

inline bool CorridorPastDoor(Chunks& chunks, CellRect area, GridCoord front) {
    const auto west = Add(front, {-1, 0}), east = Add(front, {1, 0});
    return !area.Contains(west.x, west.y) && !area.Contains(east.x, east.y)
        && Walkable(chunks.Edge(front, west)) && Walkable(chunks.Edge(front, east));
}

inline std::int32_t NearestGap(std::int32_t distance, StairExitBand asked) {
    if (distance < asked.min) return asked.min - distance;
    return distance > asked.max ? distance - asked.max : 0;
}

struct Candidate final {
    WalkableStairExit geometry;
    std::int32_t distance;
    std::int32_t gap, sectorDistance;
};

inline void PickCandidate(std::vector<Candidate>& candidates, std::int32_t floorSeed, StairExitPlan& plan,
                          const ReplanAsk* ask) {
    if (ask) {
        auto least = candidates.front().sectorDistance;
        for (const auto& c : candidates) least = std::min(least, c.sectorDistance);
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
            [&](const Candidate& c) { return c.sectorDistance != least; }), candidates.end());
    }
    plan.candidates = static_cast<std::int32_t>(candidates.size());
    plan.nearestGap = candidates.front().gap;
    for (const auto& c : candidates) {
        if (c.geometry.deadEnd) ++plan.deadEnds;
        plan.nearestGap = std::min(plan.nearestGap, c.gap);
    }

    std::vector<const Candidate*> nearest;
    for (const auto& c : candidates) {
        if (c.gap != plan.nearestGap) continue;
        nearest.push_back(&c);
        if (c.geometry.deadEnd) ++plan.nearestDeadEnds;
    }

    // The hash addresses a list sorted by X, then Y, after the dead-end
    // preference. Search iteration order has no effect on that list.
    plan.nearest = static_cast<std::int32_t>(nearest.size());
    if (plan.nearestDeadEnds > 0) {
        nearest.erase(std::remove_if(nearest.begin(), nearest.end(),
            [](const Candidate* c) { return !c->geometry.deadEnd; }), nearest.end());
    }
    std::sort(nearest.begin(), nearest.end(), [](const Candidate* a, const Candidate* b) {
        const auto x = a->geometry.exit, y = b->geometry.exit;
        return x.x != y.x ? x.x < y.x : x.y < y.y;
    });
    const Candidate* pick = nullptr;
    if (!ask) pick = nearest[MapHash::Hash(floorSeed, 0, 0, 83) % nearest.size()];
    else pick = *std::min_element(nearest.begin(), nearest.end(),
        [&](const Candidate* a, const Candidate* b) { return ask->Pick(a->geometry.exit, 0) < ask->Pick(b->geometry.exit, 0); });
    plan.stair = pick->geometry;
    plan.distance = pick->distance;
}

inline std::optional<StairExitPlan> TryBand(Chunks& chunks, CellRect area, GridCoord door, std::int32_t floorSeed,
                                           StairExitBand band, StairExitBand asked, bool glass, std::int32_t& lost,
                                           const ReplanAsk* ask, bool walkable) {
    const auto maxSteps = band.max - 1;
    std::vector<GridCoord> discovery;
    const auto distances = WalkDistances(chunks, area, door, maxSteps, glass, {}, {}, chunks.visits ? &discovery : nullptr);
    std::vector<Candidate> candidates;
    StairExitPlan plan;
    plan.band = band;
    plan.walkable = walkable;
    const auto consider = [&](GridCoord front, std::int32_t rawSteps) {
        const auto x = Add(front, {0, 1}), turn = Add(front, {0, 2});
        WalkableStairExit stair{front, x, turn, {x.x, x.y, 1, walkable ? 2 : 1}, false};
        if (!stair_floor_detail::ExitCellsFit(chunks, area, x, stair.area.h) || (ask && !ask->ExitFits(x, walkable))) return;

        auto steps = rawSteps;
        const auto nearer = [&](GridCoord cell) {
            const auto found = distances.find(cell);
            return found != distances.end() && found->second < steps;
        };
        if (nearer(x) || (walkable && nearer(turn))) {
            // An otherwise shortest path crossing the stair footprint will
            // disappear when the shell owns it. Measure around both cells.
            const auto target = chunks.visits ? std::nullopt : std::optional<GridCoord>{front};
            const auto avoiding = WalkDistances(chunks, area, door, maxSteps, glass, stair.area, target);
            const auto found = avoiding.find(front);
            if (found == avoiding.end()) return;
            steps = found->second;
        }
        const auto distance = steps + 1;
        if (distance < band.min || distance > band.max || !stair_floor_detail::KeepsChunkWhole(chunks, area, stair)) return;

        ++plan.beforeFrontRules;
        const auto standard = chunks.ZoneOf(front).height == ZoneHeight::Standard;
        const auto sightline = Sightline(chunks, stair);
        if (!standard) ++plan.rejectedHeight;
        if (sightline != SightlineView::Clear) {
            ++plan.rejectedSightline;
            if (sightline == SightlineView::MayGetWindow) ++plan.rejectedShiftOnly;
        }
        if (!standard || sightline != SightlineView::Clear) return;
        stair.deadEnd = stair_floor_detail::ExitDeadEnd(chunks, stair);
        candidates.push_back({stair, distance, NearestGap(distance, asked), ask ? ask->SectorDistance(x) : 0});
    };
    if (chunks.visits) {
        for (const auto front : discovery) consider(front, distances.at(front));
    } else {
        for (const auto& [front, rawSteps] : distances) consider(front, rawSteps);
    }

    if (candidates.empty()) {
        lost += plan.beforeFrontRules;
        return {};
    }
    PickCandidate(candidates, floorSeed, plan, ask);
    return plan;
}

// A later floor's start may lead on and still have no EXIT the player can walk
// to. The seed search asks this last, of a seed that passed everything else.
inline bool ExitOnFoot(Chunks& chunks, CellRect area, GridCoord door, std::int32_t seed, bool walkable) {
    const StairExitBand later{};
    for (const auto band : {later, StairExitBand{10, 30}, StairExitBand{6, 40}}) {
        std::int32_t lost = 0;
        if (TryBand(chunks, area, door, seed, band, later, false, lost, nullptr, walkable)) return true;
    }
    return false;
}

inline std::optional<StairExitPlan> ChooseExit(const MapGenerator& generator, CellRect startArea, GridCoord startDoor,
                                              std::int32_t tier, StairExitBand band, const MapCarve* pinnedCarve,
                                              const ReplanAsk* ask, const PlanningChunkRecords* records, bool walkable,
                                              PlanningZoneVisits* visits) {
    if (startArea.Contains(startDoor.x, startDoor.y)) return {};
    band.min = std::max(1, band.min);
    band.max = std::max(band.min, band.max);
    const std::array<StairExitBand, 4> bands{{
        band, {std::min(band.min, 10), std::max(band.max, 30)}, {std::min(band.min, 6), std::max(band.max, 40)},
        {std::min(band.min, 6), std::max({band.max, 40, ask ? ask->bandTop : 40})},
    }};
    auto probe = generator;
    if (pinnedCarve) pinnedCarve->InstallBorders(probe);
    Chunks chunks{probe, pinnedCarve, std::max(1, tier), {}, records, visits};

    std::int32_t lost = 0;
    for (const auto glass : {false, true}) {
        if (ask && glass) break;
        const std::size_t count = ask ? bands.size() : bands.size() - 1;
        for (std::size_t i = 0; i < count; ++i) {
            if (i > 0 && bands[i].min == bands[i - 1].min && bands[i].max == bands[i - 1].max) continue;
            auto plan = TryBand(chunks, startArea, startDoor, probe.Seed(), bands[i], band, glass, lost, ask, walkable);
            if (!plan) continue;
            plan->widened = i > 0;
            plan->throughGlass = glass;
            plan->lostToFrontRules = lost;
            plan->corridor = CorridorPastDoor(chunks, startArea, plan->stair.front);
            return plan;
        }
    }
    return {};
}

}  // namespace stair_exit_detail

// Choose the EXIT before reserving it in streamed geometry.
inline std::optional<StairExitPlan> ChooseStairExit(const MapGenerator& generator, CellRect startArea, GridCoord startDoor,
                                                   std::int32_t tier = 1, StairExitBand band = {},
                                                   const MapCarve* pinnedCarve = nullptr, const ReplanAsk* ask = nullptr,
                                                   const PlanningChunkRecords* records = nullptr,
                                                   PlanningZoneVisits* visits = nullptr) {
    return stair_exit_detail::ChooseExit(generator, startArea, startDoor, tier, band, pinnedCarve, ask, records, true, visits);
}

inline std::optional<StairExitPlan> ChooseVestibuleExit(const MapGenerator& generator, CellRect startArea, GridCoord startDoor,
                                                       std::int32_t tier = 1, StairExitBand band = {},
                                                       const MapCarve* pinnedCarve = nullptr, const ReplanAsk* ask = nullptr,
                                                       const PlanningChunkRecords* records = nullptr,
                                                       PlanningZoneVisits* visits = nullptr) {
    return stair_exit_detail::ChooseExit(generator, startArea, startDoor, tier, band, pinnedCarve, ask, records, false, visits);
}

// FrontRoomsExitPlanner.SeedForStair. exitOnFoot is the test c6fbf18f added.
inline StairFloorSeedPlan PlanStairFloorSeed(MapSettings settings, const std::vector<RoomModuleData>& modules,
                                            std::int32_t runSeed, std::int32_t floor, GridCoord exit, std::int32_t tier,
                                            bool exitOnFoot = false) {
    using namespace stair_floor_detail;
    constexpr auto SeedTries = 256;
    const auto door = Add(exit, {0, -1});
    const CellRect area{exit.x, exit.y, 1, 2};
    std::optional<StairFloorSeedPlan> standardOnly, nonStandard;
    for (auto k = 0; k < SeedTries; ++k) {
        const auto seed = StairFloorSeed(runSeed, floor, k);
        settings.seed = seed;
        MapGenerator probe(settings, modules);
        const auto zone = probe.ZoneOf(door);
        const auto standard = zone.height == ZoneHeight::Standard && zone.theme == ZoneTheme::Level0;
        if (!standard && (nonStandard || standardOnly)) continue;
        Chunks chunks{probe, nullptr, std::max(tier, 1), {}};
        if (!LeadsIntoMaze(chunks, door, area) || chunks.KeyCell(exit) || chunks.KeyCell(Add(exit, {0, 1}))) continue;
        const auto east = Add(door, {1, 0});
        const auto placard = standard && chunks.Edge(door, east) == EdgeKind::Open
            && chunks.Edge(east, Add(east, {0, 1})) == EdgeKind::Wall;
        const StairFloorSeedPlan result{seed, k + 1, standard, true, placard};
        if (placard && (!exitOnFoot || stair_exit_detail::ExitOnFoot(chunks, area, door, seed, true))) return result;
        if (!standard) nonStandard = result;
        else if (!standardOnly) standardOnly = result;
    }
    if (standardOnly) return *standardOnly;
    if (nonStandard) return *nonStandard;
    return {StairFloorSeed(runSeed, floor, 0), SeedTries, false, false, false};
}

}  // namespace frontrooms::migration
