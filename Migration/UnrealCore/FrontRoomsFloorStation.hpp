#pragma once

#include "FrontRoomsStairExitPlanner.hpp"

#include <tuple>

namespace frontrooms::migration {

enum class FloorStationMiss : std::uint8_t {
    None, NoModule, NoExit, NoWalk, Zone, StartArea, NearExit, ExitChunk, OnRoute,
    SecondOpening, TallArch, Budget, Glass, LeadsOn, WalkBand, RouteMoved, Carved, Count,
};

enum class FloorBand : std::uint8_t { None, Mid, Calm, Pressure, Approach };
enum class FloorBandStrength : std::uint8_t { Off, Light, Medium, Strong };

struct FloorStationTemplate final {
    RoomModuleData module;
    ModuleSide e1Side = ModuleSide::West, e2Side = ModuleSide::South;
    std::int32_t e1Index = 0, e2Index = 0;
    float e1Center = 0, e1Width = 0, e2Width = 0;

    GridCoord InCell(ModuleSide side, std::int32_t index) const {
        switch (side) {
        case ModuleSide::South: return {index, 0};
        case ModuleSide::North: return {index, module.depth - 1};
        case ModuleSide::West: return {0, index};
        case ModuleSide::East: return {module.width - 1, index};
        }
        return {};
    }

    static GridCoord OutStep(ModuleSide side) {
        switch (side) {
        case ModuleSide::South: return {0, -1};
        case ModuleSide::North: return {0, 1};
        case ModuleSide::West: return {-1, 0};
        case ModuleSide::East: return {1, 0};
        }
        return {};
    }
};

// The shipped profile uses the unturned station assets. Props and kit
// footprints are validated by their Unity authoring/export tools.
inline std::optional<FloorStationTemplate> MakeFloorStationTemplate(RoomModuleData module) {
    const auto desk = module.theme == ZoneTheme::Office;
    if ((!desk && module.theme != ZoneTheme::Level0) || module.height != ZoneHeight::Standard
        || module.width != 3 || module.depth != (desk ? 3 : 2) || module.weight != 0.0f || module.allowRotate
        || module.columns != ModuleColumns::None || module.fill != ModuleFill::None
        || module.placement != ModulePlacement::Room) return {};
    module.Normalize();
    const auto e1Side = desk ? ModuleSide::South : ModuleSide::West;
    const auto e2Side = desk ? ModuleSide::East : ModuleSide::South;
    const auto e1Index = desk ? 2 : 1, e2Index = desk ? 1 : 2;
    std::array<const std::vector<ModuleEdge>*, 4> sides{&module.south, &module.north, &module.west, &module.east};
    for (std::size_t side = 0; side < sides.size(); ++side) {
        const auto& row = *sides[side];
        for (std::size_t k = 0; k < row.size(); ++k) {
            const auto arch = (side == static_cast<std::size_t>(e1Side) && k == static_cast<std::size_t>(e1Index))
                || (side == static_cast<std::size_t>(e2Side) && k == static_cast<std::size_t>(e2Index));
            if (row[k] != (arch ? ModuleEdge::Arch : ModuleEdge::Wall)) return {};
        }
    }

    const auto widthAt = [&](ModuleSide side, std::int32_t index) {
        for (const auto& edge : module.edgeRecords) {
            if (edge.side == side && edge.index == index) return edge.archWidth;
        }
        return 0.0f;
    };
    const auto w1 = widthAt(e1Side, e1Index), w2 = widthAt(e2Side, e2Index);
    if ((w1 != 0.0f && !(w1 >= 1.6f && w1 <= 1.8f)) || (w2 != 0.0f && !(w2 >= 1.1f && w2 <= 1.4f))) return {};

    const auto archMarker = std::find_if(module.markers.begin(), module.markers.end(),
        [](const ModuleMarker& marker) { return marker.kind == ModuleMarkerKind::StationArch; });
    std::array<std::int32_t, 6> markerCounts{};
    for (const auto& marker : module.markers) {
        const auto kind = static_cast<std::size_t>(marker.kind);
        if (kind >= markerCounts.size()) return {};
        ++markerCounts[kind];
    }
    if (markerCounts != std::array<std::int32_t, 6>{{1, 0, 1, 1, 0, 1}}) return {};
    constexpr auto cellSize = MapConstants::CellSizeMeters;
    const auto center = (desk ? archMarker->x : archMarker->z) - e1Index * cellSize;
    const auto wall = desk ? archMarker->z : archMarker->x;
    const auto margin = (w1 > 0.0f ? w1 : 1.1f) * .5f + .2f;
    if (!(std::abs(wall) <= .1f && center >= margin - .001f && center <= cellSize - margin + .001f)) return {};

    auto steady = 0;
    for (auto j = 0; j < module.depth; ++j) {
        for (auto i = 0; i < module.width; ++i) {
            const auto lamp = module.LampAt(i, j);
            if (lamp == ModuleLamp::Auto) return {};
            if ((desk ? j == 0 : i == 0) && lamp == ModuleLamp::Steady) ++steady;
        }
    }
    if (steady < 2) return {};
    return FloorStationTemplate{std::move(module), e1Side, e2Side, e1Index, e2Index, center, w1, w2};
}

struct FloorBands final {
    static constexpr std::int32_t ApproachCells = 2;
    std::int32_t route = 0, calmMax = 0, pressureMax = 0;
    GridCoord door, front;
    std::optional<GridCoord> fork;
    std::map<GridCoord, FloorBand, stair_floor_detail::CoordLess> cells;
    std::int32_t calmCells = 0, pressureCells = 0, approachCells = 0;

    FloorBand At(GridCoord cell) const {
        const auto found = cells.find(cell);
        return found == cells.end() ? FloorBand::Mid : found->second;
    }
};

// With steady lamps the strong pressure band burns dim throughout: a lamp that is out always means the Relay.
inline ModuleLamp FloorBandLampMode(std::int32_t seed, GridCoord cell, FloorBand band,
                                    FloorBandStrength strength = FloorBandStrength::Strong, bool steadyLamps = false) {
    if (band == FloorBand::Calm) return ModuleLamp::Steady;
    if (band != FloorBand::Pressure || strength == FloorBandStrength::Off) return ModuleLamp::Auto;
    const auto pick = MapHash::Hash(seed, cell.x, cell.y, 251);
    if (strength == FloorBandStrength::Strong) return !steadyLamps && pick % 4 == 0 ? ModuleLamp::Off : ModuleLamp::Dim;
    if (pick % (strength == FloorBandStrength::Medium ? 2 : 4) != 0) return ModuleLamp::Auto;
    return (MapHash::Hash(seed, cell.x, cell.y, 257) & 1) == 0 ? ModuleLamp::Dim : ModuleLamp::Off;
}

struct FloorStationPlan final {
    StartGroupLayout layout;
    MapCarve carve;
    RoomModuleData module;
    ZoneTheme theme = ZoneTheme::Level0;
    EdgeKind secondOpening = EdgeKind::Arch;
    std::vector<GridCoord> walk;
    std::optional<FloorBands> bands;
    std::uint64_t hash = 0;
    std::int32_t repairA = 0, repairB = 0, repairC = 0, roomDrops = 0, borderOverrides = 0;
    std::int32_t walkCells = 0, exitCells = 0;

    // The station owns its authored lamps. Reserved cells belong to the stair
    // shells. An Auto answer leaves the underlying chunk lamp mode alone.
    ModuleLamp BandLampAt(std::int32_t seed, GridCoord cell, const StairFloorReservation& stair,
                         FloorBandStrength strength = FloorBandStrength::Strong, bool steadyLamps = false) const {
        if (!bands || layout.InStation(cell) || stair.IsReserved(cell)) return ModuleLamp::Auto;
        if (bands->fork && *bands->fork == cell) return ModuleLamp::Steady;
        return FloorBandLampMode(seed, cell, bands->At(cell), strength, steadyLamps);
    }
};

struct FloorStationReport final {
    FloorStationMiss miss = FloorStationMiss::None;
    std::int32_t candidates = 0, passed = 0, tries = 0, replanRejects = 0;
    std::array<std::int32_t, static_cast<std::size_t>(FloorStationMiss::Count)> rejects{};
};

struct FloorStationResult final {
    std::optional<FloorStationPlan> plan;
    FloorStationReport report;
};

namespace floor_station_detail {

using stair_exit_detail::Distances;
using stair_floor_detail::Add;
using stair_floor_detail::Chunks;
using stair_floor_detail::CoordLess;
using stair_floor_detail::Steps;
using stair_floor_detail::Walkable;
using start_group_detail::EachCell;

constexpr std::int32_t WalkMin = 10, WalkMax = 20, ExitGapCells = 6, MaxCarves = 9;
constexpr auto N = MapConstants::ChunkCells;
constexpr auto CellSize = MapConstants::CellSizeMeters;

inline StartGroupLayout Layout(const FloorStationTemplate& station, GridCoord e1Out,
                               CellRect startArea, const WalkableStairExit& exit) {
    const auto out = FloorStationTemplate::OutStep(station.e1Side);
    const auto e1In = GridCoord{e1Out.x - out.x, e1Out.y - out.y};
    const auto cell = station.InCell(station.e1Side, station.e1Index);
    const auto origin = GridCoord{e1In.x - cell.x, e1In.y - cell.y};
    const auto e2In = Add(origin, station.InCell(station.e2Side, station.e2Index));
    return {e1In, {origin.x, origin.y, station.module.width, station.module.depth}, e1In, e1Out,
            e2In, Add(e2In, FloorStationTemplate::OutStep(station.e2Side)), 0, exit.front, exit.exit, startArea};
}

inline bool InRing(CellRect area, GridCoord cell) {
    return area.w > 0 && area.h > 0 && CellRect{area.x - 1, area.y - 1, area.w + 2, area.h + 2}.Contains(cell.x, cell.y);
}

inline bool OnShortestWalk(GridCoord cell, const Distances& fromDoor, const Distances& fromN, std::int32_t route) {
    const auto a = fromDoor.find(cell), b = fromN.find(cell);
    return a != fromDoor.end() && b != fromN.end() && a->second + b->second <= route;
}

inline FloorStationMiss Prefilter(MapGenerator& generator, const FloorStationTemplate& station,
                                  const StartGroupLayout& layout, GridCoord door, const WalkableStairExit& exit,
                                  const Distances& fromDoor, const Distances& fromN, std::int32_t route, EdgeKind& e2) {
    const auto zone = generator.ZoneOf(layout.e1In);
    if (zone.theme != station.module.theme
        || (zone.theme == ZoneTheme::Level0 ? zone.height != ZoneHeight::Standard : zone.height == ZoneHeight::Tall)
        || generator.ZoneOf(layout.e1Out).id != zone.id) return FloorStationMiss::Zone;

    std::vector<GridCoord> footprint;
    EachCell(layout.station, [&](GridCoord cell) { footprint.push_back(cell); });
    for (const auto cell : footprint) {
        if (generator.ZoneOf(cell).id != zone.id) return FloorStationMiss::Zone;
    }
    if (layout.InStrip(layout.e2Out) || layout.e2Out == door || layout.e1Out == door) return FloorStationMiss::StartArea;
    for (const auto cell : footprint) {
        if (InRing(layout.strip, cell) || InRing({door.x, door.y, 1, 1}, cell)) return FloorStationMiss::StartArea;
    }
    const auto xr = exit.area;
    for (const auto cell : footprint) {
        const auto dx = std::max({0, xr.x - cell.x, cell.x - (xr.x + xr.w - 1)});
        const auto dy = std::max({0, xr.y - cell.y, cell.y - (xr.y + xr.h - 1)});
        if (std::max(dx, dy) < ExitGapCells) return FloorStationMiss::NearExit;
    }
    const auto exitChunk = MapGenerator::ChunkOf(exit.exit);
    if (MapGenerator::ChunkOf(layout.e1Out) == exitChunk || MapGenerator::ChunkOf(layout.e2Out) == exitChunk) return FloorStationMiss::ExitChunk;
    for (const auto cell : footprint) {
        if (MapGenerator::ChunkOf(cell) == exitChunk) return FloorStationMiss::ExitChunk;
    }
    for (const auto cell : footprint) {
        if (OnShortestWalk(cell, fromDoor, fromN, route)) return FloorStationMiss::OnRoute;
    }

    e2 = start_group_detail::RepairOpening::Between(generator, layout.e2In, layout.e2Out).kind;
    if (e2 == EdgeKind::Window || (e2 == EdgeKind::Door && station.module.theme != ZoneTheme::Office)) return FloorStationMiss::SecondOpening;
    for (const auto cell : footprint) {
        for (const auto step : Steps) {
            const auto outside = Add(cell, step);
            if (!layout.InStation(outside) && generator.IsTallExit(cell, outside)) return FloorStationMiss::TallArch;
        }
    }
    return FloorStationMiss::None;
}

inline EdgeKind ToEdge(ModuleEdge edge) {
    switch (edge) {
    case ModuleEdge::Open: return EdgeKind::Open;
    case ModuleEdge::Arch: return EdgeKind::Arch;
    case ModuleEdge::Door: return EdgeKind::Door;
    default: return EdgeKind::Wall;
    }
}

inline void ForceStation(start_group_detail::Candidate& candidate, const FloorStationTemplate& station, EdgeKind e2) {
    const auto& l = candidate.plan.layout;
    const auto s = l.station;
    EachCell(s, [&](GridCoord cell) {
        const auto i = cell.x - s.x, j = cell.y - s.y;
        if (i < s.w - 1) candidate.Force(cell, Add(cell, {1, 0}), ToEdge(station.module.innerEast[i + j * (s.w - 1)]));
        if (j < s.h - 1) candidate.Force(cell, Add(cell, {0, 1}), ToEdge(station.module.innerNorth[i + j * s.w]));
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (!l.InStation(next)) candidate.Force(cell, next, EdgeKind::Wall);
        }
    });
    candidate.Force(l.e1In, l.e1Out, EdgeKind::Arch);
    candidate.Force(l.e2In, l.e2Out, e2);
}

inline void StationKeyMoves(Chunks& raw, start_group_detail::Candidate& candidate) {
    auto& generator = raw.generator;
    const auto& layout = candidate.plan.layout;
    const auto& carve = candidate.plan.carve;
    Chunks trimmed{generator, &carve, raw.tier, {}, raw.records, raw.visits};
    std::vector<GridCoord> zones;
    const auto addZone = [&](GridCoord cell) {
        const auto id = raw.ZoneOf(cell).id;
        if (std::find(zones.begin(), zones.end(), id) == zones.end()) zones.push_back(id);
    };
    EachCell(layout.station, addZone);
    addZone(layout.exit);
    const auto off = [&](GridCoord cell) { return layout.InStation(cell) || cell == layout.exit; };
    for (const auto id : zones) {
        const auto zone = generator.Zone(id);
        if (zone.height == ZoneHeight::Tall) continue;
        const auto& home = trimmed.Get(id);
        if (!home.hasKey || (!off(home.keyCell) && !off(home.keySiteCell))) continue;

        auto best = std::numeric_limits<float>::max();
        auto to = home.keySiteCell;
        EachCell({(id.x - 2) * N, (id.y - 2) * N, 5 * N, 5 * N}, [&](GridCoord cell) {
            if (off(cell) || generator.ZoneOf(cell).id != id) return;
            const auto x = (cell.x + .5f) * CellSize - zone.siteX;
            const auto z = (cell.y + .5f) * CellSize - zone.siteZ;
            const auto d = x * x + z * z;
            if (d >= best) return;
            best = d;
            to = cell;
        });
        candidate.keyMoves.push_back({id, home.keyCell, home.keySiteCell, to});
    }
}

inline start_group_detail::Candidate BuildOverlay(Chunks& raw, const FloorStationTemplate& station,
                                                  const StartGroupLayout& layout, EdgeKind e2) {
    start_group_detail::Candidate candidate;
    candidate.plan.layout = layout;
    ForceStation(candidate, station, e2);
    auto& carve = candidate.plan.carve;
    std::set<GridCoord, CoordLess> pins{MapGenerator::ChunkOf(layout.e1Out), MapGenerator::ChunkOf(layout.e2Out)};
    EachCell(layout.station, [&](GridCoord cell) {
        pins.insert(MapGenerator::ChunkOf(cell));
        carve.Protect(cell);
    });

    // The shared repair reads generated inner edges only in the pinned
    // region, and reads seed-only border edges for its neighbours.
    start_group_detail::ChunkCache repair{raw.generator, nullptr, {}};
    std::vector<GridCoord> region;
    for (const auto coord : pins) {
        carve.Pin(coord);
        const auto& chunk = raw.Get(coord);
        repair.chunks.emplace(coord, chunk);
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        EachCell({origin.x, origin.y, N, N}, [&](GridCoord cell) { region.push_back(cell); });
        for (const auto room : chunk.rooms) {
            bool hit = false, outside = false;
            EachCell(room, [&](GridCoord local) {
                const auto cell = Add(origin, local);
                if (layout.InStation(cell) || cell == layout.exit) hit = true;
                else outside = true;
            });
            if (!hit) continue;
            ++candidate.plan.roomDrops;
            if (outside) ++candidate.plan.roomDropsOutside;
            candidate.dropped.emplace_back(coord, room);
        }
    }
    StationKeyMoves(raw, candidate);

    const auto excludedC = [&](GridCoord cell) { return layout.InStation(cell) || cell == layout.exit; };
    const auto excludedAB = [&](GridCoord cell) { return excludedC(cell) || layout.InStrip(cell); };
    start_group_detail::RepairGeometric(repair, candidate, region, excludedAB);
    start_group_detail::RepairJoin(repair, candidate, region, excludedAB, candidate.plan.repairB);
    start_group_detail::RepairJoin(repair, candidate, region, excludedC, candidate.plan.repairC);
    return candidate;
}

inline MapCarveArch ArchSpan(std::int32_t seed, GridCoord a, GridCoord b, float specifiedWidth, float specifiedCenter) {
    return MapArchOpening(seed, a, b, specifiedWidth, specifiedCenter);
}

inline void FinishOverlay(Chunks& raw, const FloorStationTemplate& station, EdgeKind e2,
                          start_group_detail::Candidate& candidate) {
    auto& plan = candidate.plan;
    const auto& layout = plan.layout;
    auto hash = UINT64_C(14695981039346656037);
    const auto add = [&](std::uint64_t value) {
        for (auto i = 0; i < 8; ++i) {
            hash ^= static_cast<std::uint8_t>(value >> (8 * i));
            hash *= UINT64_C(1099511628211);
        }
    };
    const auto coord = [&](GridCoord cell) {
        add(static_cast<std::uint64_t>(cell.x));
        add(static_cast<std::uint64_t>(cell.y));
    };
    coord({});
    coord(layout.door);
    coord(layout.exit);
    for (const auto& [id, edge] : candidate.forced) {
        plan.carve.ForceEdge(edge.a, edge.b, edge.kind, edge.isProtected);
        if (MapGenerator::ChunkOf(edge.a) != MapGenerator::ChunkOf(edge.b)
            && raw.generator.BorderEdge(edge.a, edge.b.x > edge.a.x) != edge.kind) ++plan.borderOverrides;
        add(id);
        add(static_cast<std::uint64_t>(edge.kind));
    }

    auto& carve = plan.carve;
    const auto seed = raw.generator.Seed();
    carve.SetArch(layout.e1In, layout.e1Out, ArchSpan(seed, layout.e1In, layout.e1Out, station.e1Width, station.e1Center));
    if (e2 == EdgeKind::Arch) carve.SetArch(layout.e2In, layout.e2Out, ArchSpan(seed, layout.e2In, layout.e2Out, station.e2Width, -1.0f));
    EachCell(layout.station, [&](GridCoord cell) {
        carve.AddLamp(cell, station.module.LampAt(cell.x - layout.station.x, cell.y - layout.station.y));
    });
    for (const auto& move : candidate.keyMoves) {
        carve.MoveKey(move);
        coord(move.zone);
        coord(move.to);
    }
    for (const auto& [chunk, room] : candidate.dropped) {
        coord(chunk);
        add(static_cast<std::uint64_t>(room.x));
        add(static_cast<std::uint64_t>(room.y));
        add(static_cast<std::uint64_t>(room.w));
        add(static_cast<std::uint64_t>(room.h));
    }
    plan.hash = hash;
}

template <class Edge>
Distances Walk(Edge edge, CellRect start, CellRect exit, GridCoord from, std::int32_t limit) {
    Distances distances{{from, 0}};
    std::queue<GridCoord> queue;
    queue.push(from);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        const auto d = distances.at(cell);
        if (d >= limit) continue;
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (distances.count(next) || start.Contains(next.x, next.y) || exit.Contains(next.x, next.y)
                || !Walkable(edge(cell, next))) continue;
            distances.emplace(next, d + 1);
            queue.push(next);
        }
    }
    return distances;
}

template <class Edge>
std::vector<GridCoord> RouteTo(Edge edge, const Distances& dist, GridCoord cell) {
    std::vector<GridCoord> path{cell};
    auto distance = dist.at(cell);
    while (distance > 0) {
        const auto original = distance;
        for (const auto step : Steps) {
            const auto earlier = Add(cell, step);
            const auto found = dist.find(earlier);
            if (found == dist.end() || found->second != distance - 1 || !Walkable(edge(cell, earlier))) continue;
            path.push_back(earlier);
            cell = earlier;
            --distance;
            break;
        }
        if (distance == original) break;
    }
    std::reverse(path.begin(), path.end());
    return path;
}

inline FloorBands MakeBands(const Distances& fromDoor, const Distances& fromN, std::int32_t route,
                            GridCoord door, GridCoord front, const std::vector<GridCoord>& walk) {
    FloorBands bands;
    bands.route = route;
    bands.calmMax = (route + 3) / 4;
    bands.pressureMax = (route + 2) / 3;
    bands.door = door;
    bands.front = front;
    constexpr auto r = FloorBands::ApproachCells;
    EachCell({front.x - r, front.y - r, 2 * r + 1, 2 * r + 1}, [&](GridCoord cell) {
        bands.cells.emplace(cell, FloorBand::Approach);
        ++bands.approachCells;
    });
    for (const auto& [cell, dist] : fromDoor) {
        if (dist <= bands.calmMax && bands.cells.emplace(cell, FloorBand::Calm).second) ++bands.calmCells;
    }
    for (const auto& [cell, dist] : fromN) {
        if (dist <= bands.pressureMax && bands.cells.emplace(cell, FloorBand::Pressure).second) ++bands.pressureCells;
    }
    for (const auto cell : walk) {
        const auto a = fromDoor.find(cell), b = fromN.find(cell);
        if (a != fromDoor.end() && b != fromN.end() && a->second + b->second == route) bands.fork = cell;
    }
    return bands;
}

template <class Edge>
FloorStationMiss CheckOverlay(Edge edge, const start_group_detail::Candidate& candidate,
                              GridCoord door, const WalkableStairExit& exit, std::int32_t route, std::int32_t reach,
                              std::int32_t walkMin, std::int32_t walkMax,
                              std::vector<GridCoord>& walk, Distances& fromDoor, Distances& fromN) {
    const auto& plan = candidate.plan;
    const auto& l = plan.layout;
    if (plan.windowJoins > 0 || plan.repairFailures > 0) return FloorStationMiss::Glass;
    if (!start_group_detail::LeadsOn(l, l.e1Out, edge) || !start_group_detail::LeadsOn(l, l.e2Out, edge)) return FloorStationMiss::LeadsOn;
    fromDoor = Walk(edge, l.strip, exit.area, door, reach);
    auto best = std::numeric_limits<std::int32_t>::max();
    GridCoord entry;
    EachCell(l.station, [&](GridCoord cell) {
        const auto found = fromDoor.find(cell);
        if (found == fromDoor.end() || found->second >= best) return;
        best = found->second;
        entry = cell;
    });
    if (best < walkMin || best > walkMax) return FloorStationMiss::WalkBand;

    const auto toN = fromDoor.find(exit.front);
    if (toN == fromDoor.end() || toN->second != route) return FloorStationMiss::RouteMoved;
    fromN = Walk(edge, l.strip, exit.area, exit.front, route);
    bool onRoute = false;
    EachCell(l.station, [&](GridCoord cell) { onRoute = onRoute || OnShortestWalk(cell, fromDoor, fromN, route); });
    if (onRoute) return FloorStationMiss::RouteMoved;
    walk = RouteTo(edge, fromDoor, entry);
    return FloorStationMiss::None;
}

inline bool ArrivalPlacard(Chunks& chunks, CellRect area, GridCoord door) {
    const auto stair = area.w == 1 && area.h == 2 && area.x == door.x && area.y == door.y + 1;
    const auto side = Add(door, {stair ? 1 : -1, 0});
    return chunks.Edge(door, side) == EdgeKind::Open
        && chunks.Edge(side, Add(side, {0, stair ? 1 : -1})) == EdgeKind::Wall;
}

inline bool ReadBack(MapGenerator generator, std::int32_t tier, const start_group_detail::Candidate& candidate,
                     EdgeKind e2, GridCoord door, const WalkableStairExit& exit, bool placard,
                     const PlanningChunkRecords* records, PlanningZoneVisits* visits) {
    const auto& plan = candidate.plan;
    const auto& l = plan.layout;
    plan.carve.InstallBorders(generator);
    Chunks finished{generator, &plan.carve, tier, {}, records, visits};
    const auto edge = [&](GridCoord a, GridCoord b) { return finished.Edge(a, b); };
    return edge(l.e1In, l.e1Out) == EdgeKind::Arch && edge(l.e2In, l.e2Out) == e2
        && start_group_detail::LeadsOn(l, l.e1Out, edge) && start_group_detail::LeadsOn(l, l.e2Out, edge)
        && stair_floor_detail::ExitCellsFit(finished, l.strip, exit.exit, exit.area.h)
        && stair_floor_detail::KeepsChunkWhole(finished, l.strip, exit)
        && finished.ZoneOf(exit.front).height == ZoneHeight::Standard
        && stair_exit_detail::Sightline(finished, exit) == stair_exit_detail::SightlineView::Clear
        && ArrivalPlacard(finished, l.strip, door) == placard;
}

struct Pick final {
    const FloorStationTemplate* station;
    StartGroupLayout layout;
    EdgeKind e2;
    std::uint32_t hash;
    std::int32_t order, away;

    bool operator<(const Pick& other) const {
        return std::tie(away, hash, order, layout.e1Out.x, layout.e1Out.y)
            < std::tie(other.away, other.hash, other.order, other.layout.e1Out.x, other.layout.e1Out.y);
    }
};

}  // namespace floor_station_detail

// Mainline Waiting/Desk station planning, after ChooseStairExit and before
// streaming. Both candidates use their authored orientation. A miss leaves
// the map raw and its EXIT playable without a station key.
inline FloorStationResult PlanFloorStation(const MapGenerator& generator, const FloorStationTemplate* waiting,
                                           const FloorStationTemplate* desk, CellRect startArea, GridCoord startDoor,
                                           const StairExitPlan& exitPlan, std::int32_t tier = 1,
                                           bool bands = true, bool stationAway = true, const ReplanAsk* ask = nullptr,
                                           const PlanningChunkRecords* records = nullptr, PlanningZoneVisits* visits = nullptr) {
    using namespace floor_station_detail;
    FloorStationResult result;
    auto& report = result.report;
    if (!waiting && !desk) {
        report.miss = FloorStationMiss::NoModule;
        return result;
    }
    if (exitPlan.throughGlass || exitPlan.distance <= 0) {
        report.miss = FloorStationMiss::NoExit;
        return result;
    }

    auto probe = generator;
    probe.SetBorderOverrides({});
    Chunks raw{probe, nullptr, std::max(1, tier), {}, records, visits};
    const auto rawEdge = [&](GridCoord a, GridCoord b) { return raw.Edge(a, b); };
    const auto& exit = exitPlan.stair;
    const auto walkMin = ask ? ask->stationBandMin : WalkMin;
    const auto walkMax = ask ? ask->stationBandMax : WalkMax;
    const auto reach = std::max(walkMax, exitPlan.distance);
    const auto fromDoor = Walk(rawEdge, startArea, exit.area, startDoor, reach);
    const auto n = fromDoor.find(exit.front);
    if (n == fromDoor.end()) {
        report.miss = FloorStationMiss::NoExit;
        return result;
    }
    const auto route = n->second;
    const auto fromN = Walk(rawEdge, startArea, exit.area, exit.front, route);
    const auto arrivalZone = stationAway ? probe.ZoneOf(startDoor).id : GridCoord{};
    const auto pressureMax = (route + 2) / 3;
    const auto reject = [&](FloorStationMiss miss) { ++report.rejects[static_cast<std::size_t>(miss)]; };

    std::vector<Pick> picks;
    std::int32_t order = 0;
    for (const auto* station : {waiting, desk}) {
        if (!station) continue;
        for (const auto& [cell, offset] : fromDoor) {
            if (offset + 1 < walkMin || offset + 1 > walkMax) continue;
            if (ask && ask->SectorDistance(cell) > ask->cone) continue;
            ++report.candidates;
            auto layout = Layout(*station, cell, startArea, exit);
            auto e2 = EdgeKind::Arch;
            const auto miss = Prefilter(probe, *station, layout, startDoor, exit, fromDoor, fromN, route, e2);
            if (miss != FloorStationMiss::None) {
                reject(miss);
                continue;
            }
            if (ask && !ask->LayoutFree(layout.station)) {
                ++report.replanRejects;
                continue;
            }
            std::int32_t away = 0;
            if (stationAway) {
                if (probe.ZoneOf(layout.e1Out).id == arrivalZone) away += 2;
                const auto near = fromN.find(layout.e1Out);
                if (near != fromN.end() && near->second <= pressureMax) ++away;
            }
            if (ask) {
                away = ask->SectorDistance(cell) * 1000 + stair_exit_detail::NearestGap(offset + 1, {WalkMin, WalkMax});
            }
            const auto hash = ask ? ask->Pick(cell, order) : MapHash::Hash(probe.Seed(), cell.x, cell.y, 233 + order);
            picks.push_back({station, layout, e2, hash, order, away});
        }
        ++order;
    }
    report.passed = static_cast<std::int32_t>(picks.size());
    std::sort(picks.begin(), picks.end());
    const auto placard = ArrivalPlacard(raw, startArea, startDoor);
    for (const auto& pick : picks) {
        if (report.tries >= MaxCarves) {
            report.rejects[static_cast<std::size_t>(FloorStationMiss::Budget)] = report.passed - report.tries;
            break;
        }
        ++report.tries;
        auto candidate = BuildOverlay(raw, *pick.station, pick.layout, pick.e2);
        const auto carvedEdge = [&](GridCoord a, GridCoord b) {
            const auto found = candidate.forced.find(start_group_detail::EdgeId(a, b));
            return found == candidate.forced.end() ? raw.Edge(a, b) : found->second.kind;
        };
        std::vector<GridCoord> walk;
        Distances carvedFromDoor, carvedFromN;
        const auto miss = CheckOverlay(carvedEdge, candidate, startDoor, exit, route, reach,
                                       walkMin, walkMax, walk, carvedFromDoor, carvedFromN);
        if (miss != FloorStationMiss::None) {
            reject(miss);
            continue;
        }
        FinishOverlay(raw, *pick.station, pick.e2, candidate);
        if (ask && !ask->CarveFree(candidate.plan.carve)) {
            ++report.replanRejects;
            continue;
        }
        if (!ReadBack(raw.generator, raw.tier, candidate, pick.e2, startDoor, exit, placard, records, visits)) {
            reject(FloorStationMiss::Carved);
            continue;
        }
        const auto& stats = candidate.plan;
        FloorStationPlan plan;
        plan.layout = pick.layout;
        plan.carve = std::move(candidate.plan.carve);
        plan.module = pick.station->module;
        plan.theme = plan.module.theme;
        plan.secondOpening = pick.e2;
        plan.walkCells = static_cast<std::int32_t>(walk.size()) - 1;
        plan.exitCells = exitPlan.distance;
        plan.walk = std::move(walk);
        if (bands) plan.bands = MakeBands(carvedFromDoor, carvedFromN, route, startDoor, exit.front, plan.walk);
        plan.hash = stats.hash;
        plan.repairA = stats.repairA;
        plan.repairB = stats.repairB;
        plan.repairC = stats.repairC;
        plan.roomDrops = stats.roomDrops;
        plan.borderOverrides = stats.borderOverrides;
        result.plan = std::move(plan);
        return result;
    }
    report.miss = FloorStationMiss::NoWalk;
    for (std::size_t i = report.rejects.size() - 1; i > static_cast<std::size_t>(FloorStationMiss::NoWalk); --i) {
        if (report.rejects[i] == 0) continue;
        report.miss = static_cast<FloorStationMiss>(i);
        break;
    }
    return result;
}

}  // namespace frontrooms::migration
