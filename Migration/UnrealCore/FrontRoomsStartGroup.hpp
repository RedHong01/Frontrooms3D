#pragma once

#include "FrontRoomsMapCarve.hpp"
#include "FrontRoomsPlanningZoneVisits.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <set>

namespace frontrooms::migration {

struct StartGroupTemplate final {
    static constexpr std::int32_t Width = 4;
    std::int32_t depth = 4, corridor = 4, entrance = 2, e2Row = 1;
    float e1Width = 1.7f, e2Width = 1.2f;
    std::vector<ModuleLamp> lamps;
    std::vector<ModuleEdge> innerEast, innerNorth;

    ModuleLamp LampAt(std::int32_t i, std::int32_t j) const {
        if (!lamps.empty()) return lamps[i + j * Width];
        if (j == 0 && (i == entrance - 1 || i == entrance + 1)) return ModuleLamp::Steady;
        if (j == depth - 1 && i == 1) return ModuleLamp::Steady;
        if (j == depth - 1 && (i == Width - 1 || i == entrance)) return ModuleLamp::Off;
        return ModuleLamp::Dim;
    }

    EdgeKind InnerEast(std::int32_t i, std::int32_t j) const {
        return innerEast.empty() ? EdgeKind::Open : ToEdge(innerEast[i + j * (Width - 1)]);
    }

    EdgeKind InnerNorth(std::int32_t i, std::int32_t j) const {
        return innerNorth.empty() ? EdgeKind::Open : ToEdge(innerNorth[i + j * Width]);
    }

    bool Valid() const {
        if (depth < 3 || depth > 4 || corridor < 3 || corridor > 5 || depth + corridor < 7
            || depth + corridor > 8 || entrance != 2 || e2Row < 1 || e2Row >= depth
            || !(e1Width >= 1.6f && e1Width <= 1.8f && e2Width >= 1.1f && e2Width <= 1.4f)) return false;
        if ((!lamps.empty() && lamps.size() != static_cast<std::size_t>(Width * depth))
            || std::find(lamps.begin(), lamps.end(), ModuleLamp::Auto) != lamps.end()
            || (!innerEast.empty() && innerEast.size() != static_cast<std::size_t>((Width - 1) * depth))
            || (!innerNorth.empty() && innerNorth.size() != static_cast<std::size_t>(Width * (depth - 1)))) return false;
        if (InnerEast(entrance - 1, 0) != EdgeKind::Open) return false;
        for (auto j = 0; j < depth - 1; ++j) {
            if (InnerNorth(entrance, j) != EdgeKind::Open) return false;
        }
        return true;
    }

private:
    static EdgeKind ToEdge(ModuleEdge edge) {
        switch (edge) {
        case ModuleEdge::Open: return EdgeKind::Open;
        case ModuleEdge::Arch: return EdgeKind::Arch;
        case ModuleEdge::Door: return EdgeKind::Door;
        default: return EdgeKind::Wall;
        }
    }
};

// Unity validates prop footprints against the kit in the editor. Check the
// station properties used by this planner again when loading its native data.
inline std::optional<StartGroupTemplate> MakeStartGroupTemplate(RoomModuleData module) {
    if (module.width != StartGroupTemplate::Width || module.depth < 3 || module.depth > 4
        || module.height != ZoneHeight::Standard || module.theme != ZoneTheme::Level0
        || module.columns != ModuleColumns::None || module.fill != ModuleFill::None
        || module.weight != 0.0f || module.allowRotate || module.placement != ModulePlacement::Room) return {};
    module.Normalize();
    StartGroupTemplate result;
    result.depth = module.depth;
    std::int32_t entrances = 0;
    for (const auto& marker : module.markers) {
        if (marker.kind != ModuleMarkerKind::StationEntrance) continue;
        if (!(marker.x >= 6.0f && marker.x < 9.0f && marker.z >= 0.0f && marker.z <= 3.0f)) return {};
        ++entrances;
    }
    if (entrances != 1) return {};
    for (auto i = 0; i < module.width; ++i) {
        if (module.south[i] != ModuleEdge::Wall
            || module.north[i] != (i == result.entrance ? ModuleEdge::Arch : ModuleEdge::Wall)) return {};
    }
    for (auto j = 0; j < module.depth; ++j) {
        if (module.east[j] != ModuleEdge::Wall
            || module.west[j] != (j == result.e2Row ? ModuleEdge::Arch : ModuleEdge::Wall)) return {};
    }
    if (std::count(module.lamps.begin(), module.lamps.begin() + module.width, ModuleLamp::Steady) < 2) return {};
    const auto archWidth = [&module](ModuleSide side, std::int32_t index, float fallback) {
        for (const auto& edge : module.edgeRecords) {
            if (edge.side == side && edge.index == index) return edge.archWidth > 0.0f ? edge.archWidth : fallback;
        }
        return fallback;
    };
    result.e1Width = archWidth(ModuleSide::North, result.entrance, result.e1Width);
    result.e2Width = archWidth(ModuleSide::West, result.e2Row, result.e2Width);
    result.lamps = std::move(module.lamps);
    result.innerEast = std::move(module.innerEast);
    result.innerNorth = std::move(module.innerNorth);
    return result.Valid() ? std::optional{std::move(result)} : std::nullopt;
}

struct StartGroupLayout final {
    GridCoord door;
    CellRect station;
    GridCoord e1In, e1Out, e2In, e2Out;
    std::int32_t corridor = 0;
    GridCoord front, exit;
    CellRect strip;

    // Floor 1's hall behind glass (c6fbf18f): a straight row of cells out of the
    // station's west (side -1) or east (+1) wall at one of its rows, glazed to
    // the station, walled but for one arch on the far cell. Side 0 is none.
    std::int32_t gallerySide = 0, galleryRow = 0, galleryLength = 0, galleryArchSide = 0;

    GridCoord Corridor(std::int32_t i) const { return {door.x, station.y + station.h - 1 + i}; }
    bool InStation(GridCoord cell) const { return station.Contains(cell.x, cell.y); }
    bool InStrip(GridCoord cell) const { return strip.Contains(cell.x, cell.y); }
    bool InCorridor(GridCoord cell) const {
        return corridor > 0 && cell.x == door.x && cell.y > station.y + station.h - 1 && cell.y <= front.y;
    }
    bool Protected(GridCoord cell) const {
        return InStation(cell) || InCorridor(cell) || cell == exit || InGallery(cell);
    }

    bool HasGallery() const { return gallerySide != 0 && galleryLength > 0; }
    GridCoord GalleryWindowIn() const {
        return {gallerySide < 0 ? station.x : station.x + station.w - 1, station.y + galleryRow};
    }
    GridCoord Gallery(std::int32_t i) const {
        const auto glass = GalleryWindowIn();
        return {glass.x + gallerySide * (1 + i), glass.y};
    }
    bool InGallery(GridCoord cell) const {
        if (!HasGallery() || cell.y != station.y + galleryRow) return false;
        const auto i = (cell.x - GalleryWindowIn().x) * gallerySide - 1;
        return i >= 0 && i < galleryLength;
    }
    GridCoord GalleryArchIn() const { return Gallery(galleryLength - 1); }
    GridCoord GalleryArchOut() const { return {GalleryArchIn().x, GalleryArchIn().y + galleryArchSide}; }
};

struct StartGroupPlan final {
    GridCoord root;
    StartGroupLayout layout;
    MapCarve carve;
    std::int32_t rootIndex = 0, ring = 0, zoneRoots = 0, leadsOnRetries = 0, distance = 0;
    std::int32_t repairA = 0, repairB = 0, repairC = 0, repairFailures = 0;
    std::int32_t windowJoins = 0, tallWindowJoins = 0, glassWalled = 0, borderOverrides = 0;
    std::int32_t roomDrops = 0, roomDropsOutside = 0;
    bool leadsOnE2 = false, leadsOnC1 = false;
    std::uint64_t hash = 0;

    // One door: the reception's second way out (E2) becomes a wall. The carve's repair has joined the cells behind both already.
    bool SetReceptionDoors(bool doors, bool oneDoor = false) {
        EdgeKind oldKind;
        if (!carve.TryForced(layout.e1In, layout.e1Out, oldKind)
            || !carve.TryForced(layout.e2In, layout.e2Out, oldKind)) return false;
        const auto kind = doors ? EdgeKind::Door : EdgeKind::Arch;
        carve.SetForcedKind(layout.e1In, layout.e1Out, kind);
        carve.SetForcedKind(layout.e2In, layout.e2Out, doors && oneDoor ? EdgeKind::Wall : kind);
        return true;
    }
};

namespace start_group_detail {

inline constexpr auto N = MapConstants::ChunkCells;
inline constexpr float CellSize = MapConstants::CellSizeMeters;
inline constexpr auto RootRings = 24, PeriodCells = 64, MaxLeadsOnRetries = 8;
inline constexpr auto LeadsOnCells = 150, SightlineCells = 3, MaxExitDistance = 40;
inline constexpr std::array<GridCoord, 4> Steps = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

struct CoordLess final {
    bool operator()(GridCoord a, GridCoord b) const { return a.y < b.y || (a.y == b.y && a.x < b.x); }
};

struct EdgeLess final {
    bool operator()(std::uint64_t a, std::uint64_t b) const {
        // Unity orders its packed edge IDs as signed long values.
        return (a ^ (UINT64_C(1) << 63)) < (b ^ (UINT64_C(1) << 63));
    }
};

inline GridCoord Add(GridCoord a, GridCoord b) { return {a.x + b.x, a.y + b.y}; }
inline bool Walkable(EdgeKind kind) { return kind != EdgeKind::Wall && kind != EdgeKind::Window; }

inline StartGroupLayout MakeLayout(const StartGroupTemplate& station, GridCoord door, std::int32_t stripRows) {
    const auto x0 = door.x - station.entrance;
    const auto top = door.y + station.depth - 1;
    const auto e2 = door.y + station.e2Row;
    return {
        door, {x0, door.y, station.Width, station.depth},
        {door.x, top}, {door.x, top + 1}, {x0, e2}, {x0 - 1, e2}, station.corridor,
        {door.x, top + station.corridor}, {door.x, top + station.corridor + 1},
        {door.x - 2, door.y - stripRows, 5, stripRows},
    };
}

template <class Visit>
void EachCell(CellRect rect, Visit visit) {
    for (auto j = rect.y; j < rect.y + rect.h; ++j) {
        for (auto i = rect.x; i < rect.x + rect.w; ++i) visit(GridCoord{i, j});
    }
}

inline bool ZoneFits(MapGenerator& generator, const StartGroupLayout& layout, PlanningZoneVisits* visits) {
    const auto standard = [&](GridCoord cell) {
        const auto zone = PlanningZoneOf(generator, cell, 1, visits);
        return zone.height == ZoneHeight::Standard && zone.theme == ZoneTheme::Level0;
    };
    for (auto i = -2; i <= 2; ++i) {
        if (!standard(Add(layout.door, {i, 0}))) return false;
    }
    bool stationFits = true;
    EachCell(layout.station, [&](GridCoord cell) { stationFits = stationFits && standard(cell); });
    if (!stationFits || PlanningZoneOf(generator, layout.e2Out, 1, visits).height != ZoneHeight::Standard) return false;
    for (auto i = 1; i <= layout.corridor; ++i) {
        if (!standard(layout.Corridor(i))) return false;
    }
    return true;
}

inline std::uint64_t EdgeId(GridCoord a, GridCoord b) {
    if (b.x < a.x || b.y < a.y) std::swap(a, b);
    return MapGenerator::EdgeId(a, a.x < b.x);
}

// Each planner pass reads revision-zero chunks at the time the floor starts.
struct ChunkCache final {
    MapGenerator& generator;
    const MapCarve* carve = nullptr;
    std::map<GridCoord, ChunkSnapshot, CoordLess> chunks;
    PlanningZoneVisits* visits = nullptr;

    ZoneInfo ZoneOf(GridCoord cell) { return PlanningZoneOf(generator, cell, 1, visits); }

    const ChunkSnapshot& Get(GridCoord coord) {
        const auto found = chunks.find(coord);
        if (found != chunks.end()) return found->second;
        if (visits) visits->ReadChunk(generator, coord, 1);
        auto chunk = generator.Generate(coord);
        if (carve) carve->Apply(generator, chunk);
        return chunks.emplace(coord, std::move(chunk)).first->second;
    }

    EdgeKind Edge(GridCoord a, GridCoord b) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto coord = MapGenerator::ChunkOf(a);
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        const auto index = LocalIndex(a.x - origin.x, a.y - origin.y);
        const auto& chunk = Get(coord);
        return a.x < b.x ? chunk.east[index] : chunk.north[index];
    }
};

struct Candidate final {
    StartGroupPlan plan;
    std::map<std::uint64_t, MapCarveEdge, EdgeLess> forced;
    std::vector<MapCarveKeyMove> keyMoves;
    std::vector<std::pair<GridCoord, CellRect>> dropped;

    void Force(GridCoord a, GridCoord b, EdgeKind kind, bool isProtected = true) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        forced.insert_or_assign(EdgeId(a, b), MapCarveEdge{a, b, kind, isProtected});
    }

    bool IsProtected(GridCoord a, GridCoord b) const {
        const auto found = forced.find(EdgeId(a, b));
        return found != forced.end() && found->second.isProtected;
    }

    EdgeKind Edge(ChunkCache& raw, GridCoord a, GridCoord b) const {
        const auto found = forced.find(EdgeId(a, b));
        return found == forced.end() ? raw.Edge(a, b) : found->second.kind;
    }

    EdgeKind OuterEdge(MapGenerator& generator, GridCoord a, GridCoord b) const {
        const auto found = forced.find(EdgeId(a, b));
        if (found != forced.end()) return found->second.kind;
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        return generator.BorderEdge(a, b.x > a.x);
    }
};

inline void ForceStation(Candidate& candidate, const StartGroupTemplate& station) {
    const auto& layout = candidate.plan.layout;
    const auto rect = layout.station;
    const auto x0 = rect.x, x1 = rect.x + rect.w - 1, y0 = rect.y, y1 = rect.y + rect.h - 1;
    EachCell(rect, [&](GridCoord cell) {
        if (cell.x < x1) candidate.Force(cell, Add(cell, {1, 0}), station.InnerEast(cell.x - x0, cell.y - y0));
        if (cell.y < y1) candidate.Force(cell, Add(cell, {0, 1}), station.InnerNorth(cell.x - x0, cell.y - y0));
    });
    for (auto x = x0; x <= x1; ++x) {
        candidate.Force({x, y0 - 1}, {x, y0}, EdgeKind::Wall);
        candidate.Force({x, y1}, {x, y1 + 1}, x == layout.e1In.x ? EdgeKind::Arch : EdgeKind::Wall);
    }
    for (auto y = y0; y <= y1; ++y) {
        candidate.Force({x0 - 1, y}, {x0, y}, y == layout.e2In.y ? EdgeKind::Arch : EdgeKind::Wall);
        candidate.Force({x1, y}, {x1 + 1, y}, EdgeKind::Wall);
    }
}

class Connectivity final {
public:
    explicit Connectivity(std::size_t count) : parent_(count), lower_(count) {
        std::iota(parent_.begin(), parent_.end(), std::size_t{0});
    }

    std::size_t Find(std::size_t i) {
        while (parent_[i] != i) {
            parent_[i] = parent_[parent_[i]];
            i = parent_[i];
        }
        return i;
    }

    void MarkLower(std::size_t i) { lower_[Find(i)] = true; }
    bool HasLower(std::size_t i) { return lower_[Find(i)]; }

    void Join(std::size_t a, std::size_t b) {
        a = Find(a);
        b = Find(b);
        if (a == b) return;
        if (b < a) std::swap(a, b);
        parent_[b] = a;
        lower_[a] = lower_[a] || lower_[b];
    }

private:
    std::vector<std::size_t> parent_;
    std::vector<bool> lower_;
};

struct RepairOpening final {
    GridCoord a, b;
    EdgeKind kind;
    std::int32_t cost;

    static RepairOpening Between(MapGenerator& generator, GridCoord a, GridCoord b) {
        const auto ha = generator.HeightOf(a), hb = generator.HeightOf(b);
        if (ha == hb) return {a, b, EdgeKind::Arch, 1};
        if (ha == ZoneHeight::Tall || hb == ZoneHeight::Tall) return {a, b, EdgeKind::Window, 9};
        return {a, b, EdgeKind::Door, 2};
    }

    bool operator<(const RepairOpening& other) const {
        return cost != other.cost ? cost < other.cost : EdgeLess{}(EdgeId(a, b), EdgeId(other.a, other.b));
    }

    void Force(Candidate& candidate, std::int32_t& count, bool lowerPiece = false) const {
        candidate.Force(a, b, kind, false);
        ++count;
        if (kind == EdgeKind::Window) {
            if (lowerPiece) ++candidate.plan.windowJoins;
            else ++candidate.plan.tallWindowJoins;
        }
    }
};

using CellIndex = std::map<GridCoord, std::size_t, CoordLess>;

template <class Excluded>
CellIndex Index(const std::vector<GridCoord>& cells, Excluded excluded) {
    CellIndex result;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (!excluded(cells[i])) result.emplace(cells[i], i);
    }
    return result;
}

inline bool InRegion(const Candidate& candidate, GridCoord cell) {
    return candidate.plan.carve.IsPinned(MapGenerator::ChunkOf(cell));
}

inline void KeepCheapest(std::map<std::size_t, RepairOpening>& openings,
                         std::size_t piece, RepairOpening opening) {
    const auto found = openings.find(piece);
    if (found == openings.end() || opening < found->second) openings.insert_or_assign(piece, opening);
}

inline std::set<std::size_t> Pieces(Connectivity& joiner, const CellIndex& index) {
    std::set<std::size_t> pieces;
    for (const auto& entry : index) pieces.insert(joiner.Find(entry.second));
    return pieces;
}

template <class Excluded>
void RepairGeometric(ChunkCache& raw, Candidate& candidate, const std::vector<GridCoord>& cells, Excluded excluded) {
    const auto index = Index(cells, excluded);
    auto& generator = raw.generator;
    Connectivity joiner(cells.size());
    for (const auto& [a, i] : index) {
        if (generator.HeightOf(a) != ZoneHeight::Tall) joiner.MarkLower(i);
        for (const auto step : {GridCoord{1, 0}, GridCoord{0, 1}}) {
            const auto b = Add(a, step);
            const auto found = index.find(b);
            if (found == index.end()) continue;
            if (candidate.IsProtected(a, b) && !Walkable(candidate.Edge(raw, a, b))) continue;
            joiner.Join(i, found->second);
        }
    }

    std::set<std::size_t> hasOut;
    std::map<std::size_t, RepairOpening> best;
    for (const auto& [a, i] : index) {
        const auto piece = joiner.Find(i);
        for (const auto step : Steps) {
            const auto b = Add(a, step);
            if (InRegion(candidate, b) || excluded(b)) continue;
            const auto kind = candidate.OuterEdge(generator, a, b);
            if (Walkable(kind) || (kind == EdgeKind::Window && !joiner.HasLower(piece))) {
                hasOut.insert(piece);
            } else if (kind == EdgeKind::Wall && !candidate.IsProtected(a, b)) {
                KeepCheapest(best, piece, RepairOpening::Between(generator, a, b));
            }
        }
    }

    for (const auto piece : Pieces(joiner, index)) {
        if (hasOut.count(piece)) continue;
        const auto found = best.find(piece);
        if (found == best.end()) ++candidate.plan.repairFailures;
        else found->second.Force(candidate, candidate.plan.repairA, joiner.HasLower(piece));
    }
}

// Unity's window-only repair diagnostic still meets zones in the adopted raw
// cache before the candidate is rejected. Its result never changes the repair.
inline void ObserveRawLeadsOn(ChunkCache& raw, GridCoord start, const CellRect* reserved) {
    if (!raw.visits) return;
    std::set<GridCoord, CoordLess> seen{start};
    std::queue<GridCoord> queue;
    queue.push(start);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || (reserved && reserved->Contains(next.x, next.y))
                || !Walkable(raw.Edge(cell, next))) continue;
            seen.insert(next);
            if (seen.size() >= LeadsOnCells) return;
            queue.push(next);
        }
    }
}

template <class Excluded>
void RepairJoin(ChunkCache& raw, Candidate& candidate, const std::vector<GridCoord>& cells,
                Excluded excluded, std::int32_t& count, const CellRect* rawReserved = nullptr) {
    const auto index = Index(cells, excluded);
    auto& generator = raw.generator;
    const auto outNode = cells.size();
    Connectivity walk(outNode), glass(outNode + 1);
    std::vector<RepairOpening> inner, border;
    std::set<std::size_t> walkOut;
    for (const auto& [a, i] : index) {
        if (generator.HeightOf(a) != ZoneHeight::Tall) {
            walk.MarkLower(i);
            glass.MarkLower(i);
        }
        for (const auto step : Steps) {
            const auto b = Add(a, step);
            if (!InRegion(candidate, b)) {
                if (excluded(b)) continue;
                const auto kind = candidate.OuterEdge(generator, a, b);
                if (Walkable(kind)) walkOut.insert(i);
                if (kind != EdgeKind::Wall) glass.Join(i, outNode);
                else if (!candidate.IsProtected(a, b)) border.push_back(RepairOpening::Between(generator, a, b));
                continue;
            }
            if (step.x < 0 || step.y < 0) continue;
            const auto next = index.find(b);
            if (next == index.end()) continue;
            const auto kind = candidate.Edge(raw, a, b);
            if (Walkable(kind)) walk.Join(i, next->second);
            if (kind != EdgeKind::Wall) glass.Join(i, next->second);
            else if (!candidate.IsProtected(a, b)) inner.push_back(RepairOpening::Between(generator, a, b));
        }
    }

    const auto tallFree = [&](std::size_t i) { return glass.HasLower(i) || glass.Find(i) == glass.Find(outNode); };
    std::sort(inner.begin(), inner.end());
    for (const auto& opening : inner) {
        const auto ia = index.at(opening.a), ib = index.at(opening.b);
        const auto ra = walk.Find(ia), rb = walk.Find(ib);
        if (ra == rb) continue;
        const auto la = walk.HasLower(ra), lb = walk.HasLower(rb);
        if (!(la && lb) && (la || tallFree(ia)) && (lb || tallFree(ib))) continue;
        opening.Force(candidate, count);
        if (Walkable(opening.kind)) walk.Join(ia, ib);
        glass.Join(ia, ib);
    }

    std::set<std::size_t> pieceOut;
    for (const auto i : walkOut) pieceOut.insert(walk.Find(i));
    std::map<std::size_t, RepairOpening> best;
    for (const auto& opening : border) KeepCheapest(best, walk.Find(index.at(opening.a)), opening);
    for (const auto piece : Pieces(walk, index)) {
        const auto lower = walk.HasLower(piece);
        if (lower ? pieceOut.count(piece) != 0 : tallFree(piece)) continue;
        const auto found = best.find(piece);
        if (found != best.end() && (!lower || found->second.cost < 9)) {
            found->second.Force(candidate, count);
        } else if (lower && (glass.Find(piece) == glass.Find(outNode) || found != best.end())) {
            ++candidate.plan.windowJoins;
            ObserveRawLeadsOn(raw, cells[piece], rawReserved);
        } else {
            ++candidate.plan.repairFailures;
        }
    }
}

inline void DropRoomsAndMoveKeys(ChunkCache& raw, Candidate& candidate) {
    const auto& layout = candidate.plan.layout;
    auto& carve = candidate.plan.carve;
    auto& generator = raw.generator;
    ChunkCache trimmed{generator, &carve, {}, raw.visits};
    for (const auto coord : carve.Pins()) {
        const auto& chunk = raw.Get(coord);
        for (const auto room : chunk.rooms) {
            bool hit = false, outside = false;
            EachCell(room, [&](GridCoord local) {
                if (layout.Protected(MapGenerator::Cell(coord, local.x, local.y))) hit = true;
                else outside = true;
            });
            if (!hit) continue;
            ++candidate.plan.roomDrops;
            if (outside) ++candidate.plan.roomDropsOutside;
            candidate.dropped.emplace_back(coord, room);
        }
    }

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
            const auto distance = x * x + z * z;
            if (distance >= best) return;
            best = distance;
            to = cell;
        });
        candidate.keyMoves.push_back({id, home.keyCell, home.keySiteCell, to});
    }
}

inline void ForceGallery(Candidate& candidate) {
    const auto& layout = candidate.plan.layout;
    const auto n = layout.galleryLength;
    candidate.Force(layout.GalleryWindowIn(), layout.Gallery(0), EdgeKind::Window);
    for (auto i = 0; i < n; ++i) {
        const auto cell = layout.Gallery(i);
        if (i + 1 < n) candidate.Force(cell, layout.Gallery(i + 1), EdgeKind::Open);
        for (const auto side : {1, -1}) {
            candidate.Force(cell, Add(cell, {0, side}),
                            i == n - 1 && side == layout.galleryArchSide ? EdgeKind::Arch : EdgeKind::Wall);
        }
    }
    candidate.Force(layout.GalleryArchIn(), Add(layout.GalleryArchIn(), {layout.gallerySide, 0}), EdgeKind::Wall);
}

inline Candidate BuildCarve(ChunkCache& raw, const StartGroupTemplate& station, StartGroupPlan plan) {
    Candidate result;
    result.plan = std::move(plan);
    const auto& layout = result.plan.layout;
    ForceStation(result, station);
    for (auto i = 1; i <= layout.corridor; ++i) result.Force(layout.Corridor(i), layout.Corridor(i + 1), EdgeKind::Open);
    for (const auto step : {GridCoord{-1, 0}, GridCoord{1, 0}}) {
        result.Force(layout.front, Add(layout.front, step), EdgeKind::Wall);
        result.Force(layout.exit, Add(layout.exit, step), EdgeKind::Wall);
    }
    result.Force(layout.exit, Add(layout.exit, {0, 1}), EdgeKind::Wall);
    result.Force(layout.front, layout.exit, EdgeKind::Open);
    for (auto k = 0; k < SightlineCells; ++k) {
        const auto a = Add(layout.front, {0, -k});
        for (const auto step : Steps) {
            const auto b = Add(a, step);
            if (b != layout.exit && !result.forced.count(EdgeId(a, b)) && raw.Edge(a, b) == EdgeKind::Window) {
                result.Force(a, b, EdgeKind::Wall);
                ++result.plan.glassWalled;
            }
        }
    }

    if (layout.HasGallery()) ForceGallery(result);

    std::vector<GridCoord> protectedCells;
    EachCell(layout.station, [&](GridCoord cell) { protectedCells.push_back(cell); });
    for (auto i = 1; i <= layout.corridor; ++i) protectedCells.push_back(layout.Corridor(i));
    if (layout.HasGallery()) {
        for (auto i = 0; i < layout.galleryLength; ++i) protectedCells.push_back(layout.Gallery(i));
    }
    protectedCells.push_back(layout.exit);
    std::set<GridCoord, CoordLess> pins;
    for (const auto cell : protectedCells) {
        result.plan.carve.Protect(cell);
        pins.insert(MapGenerator::ChunkOf(cell));
    }
    std::vector<GridCoord> regionCells;
    for (const auto coord : pins) {
        result.plan.carve.Pin(coord);
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        EachCell({origin.x, origin.y, N, N}, [&](GridCoord cell) { regionCells.push_back(cell); });
    }
    DropRoomsAndMoveKeys(raw, result);
    const auto excludedC = [&](GridCoord cell) { return layout.InStation(cell) || cell == layout.exit; };
    const auto excludedAB = [&](GridCoord cell) { return excludedC(cell) || layout.InStrip(cell); };
    RepairGeometric(raw, result, regionCells, excludedAB);
    RepairJoin(raw, result, regionCells, excludedAB, result.plan.repairB, &layout.strip);
    RepairJoin(raw, result, regionCells, excludedC, result.plan.repairC);
    return result;
}

template <class Edge>
bool LeadsOn(const StartGroupLayout& layout, GridCoord start, Edge edge) {
    std::set<GridCoord, CoordLess> seen{start, layout.door};
    std::queue<GridCoord> queue;
    queue.push(start);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || layout.InStrip(next) || layout.InStation(next) || next == layout.exit
                || !Walkable(edge(cell, next))) continue;
            seen.insert(next);
            if (seen.size() >= LeadsOnCells) return true;
            queue.push(next);
        }
    }
    return false;
}

inline void FinishCarve(MapGenerator& generator, const StartGroupTemplate& station, Candidate& candidate) {
    auto& plan = candidate.plan;
    const auto& layout = plan.layout;
    auto hash = UINT64_C(14695981039346656037);
    const auto add = [&](std::uint64_t value) {
        for (auto i = 0; i < 8; ++i) {
            hash ^= static_cast<std::uint8_t>(value >> (8 * i));
            hash *= UINT64_C(1099511628211);
        }
    };
    const auto addCoord = [&](GridCoord coord) {
        add(static_cast<std::uint64_t>(coord.x));
        add(static_cast<std::uint64_t>(coord.y));
    };
    addCoord(plan.root);
    addCoord(layout.door);
    addCoord(layout.exit);
    for (const auto& [id, edge] : candidate.forced) {
        plan.carve.ForceEdge(edge.a, edge.b, edge.kind, edge.isProtected);
        if (MapGenerator::ChunkOf(edge.a) != MapGenerator::ChunkOf(edge.b)
            && generator.BorderEdge(edge.a, edge.b.x > edge.a.x) != edge.kind) ++plan.borderOverrides;
        add(id);
        add(static_cast<std::uint64_t>(edge.kind));
    }
    plan.carve.SetArch(layout.e1In, layout.e1Out, {station.e1Width, .5f * CellSize});
    plan.carve.SetArch(layout.e2In, layout.e2Out, {station.e2Width, .5f * CellSize});
    EachCell(layout.station, [&](GridCoord cell) {
        plan.carve.AddLamp(cell, station.LampAt(cell.x - layout.station.x, cell.y - layout.station.y));
    });
    plan.carve.AddLamp(layout.e1Out, ModuleLamp::Steady);
    if (layout.HasGallery()) {
        for (auto i = 0; i < layout.galleryLength; ++i) plan.carve.AddLamp(layout.Gallery(i), ModuleLamp::Steady);
    }
    for (const auto& move : candidate.keyMoves) {
        plan.carve.MoveKey(move);
        addCoord(move.zone);
        addCoord(move.to);
    }
    for (const auto& [coord, room] : candidate.dropped) {
        addCoord(coord);
        add(static_cast<std::uint64_t>(room.x));
        add(static_cast<std::uint64_t>(room.y));
        add(static_cast<std::uint64_t>(room.w));
        add(static_cast<std::uint64_t>(room.h));
    }
    plan.hash = hash;
}

inline bool ExitFits(ChunkCache& final, const StartGroupLayout& layout) {
    const auto cell = layout.exit;
    const auto strip = layout.strip;
    if (strip.h > 0 && CellRect{strip.x - 1, strip.y - 1, strip.w + 2, strip.h + 2}.Contains(cell.x, cell.y)) {
        return false;
    }
    const auto coord = MapGenerator::ChunkOf(cell);
    const auto origin = MapGenerator::Cell(coord, 0, 0);
    const auto i = cell.x - origin.x, j = cell.y - origin.y;
    if (i < 1 || i > N - 2 || j < 1 || j > N - 2) return false;
    const auto& chunk = final.Get(coord);
    for (const auto& room : chunk.rooms) {
        if (room.Contains(i, j)) return false;
    }
    constexpr auto C = N + 1;
    if (chunk.pillar[i + j * C] || chunk.pillar[(i + 1) + j * C]
        || chunk.pillar[i + (j + 1) * C] || chunk.pillar[(i + 1) + (j + 1) * C]) return false;
    const auto& home = final.Get(final.ZoneOf(cell).id);
    return !home.hasKey || (home.keyCell != cell && home.keySiteCell != cell);
}

inline bool KeepsChunkWhole(ChunkCache& final, const StartGroupLayout& layout) {
    const auto coord = MapGenerator::ChunkOf(layout.exit);
    if (coord != MapGenerator::ChunkOf(layout.front)) return false;
    const auto reach = [&](bool avoidExit) {
        std::set<GridCoord, CoordLess> seen{layout.front};
        std::vector<GridCoord> stack{layout.front};
        while (!stack.empty()) {
            const auto cell = stack.back();
            stack.pop_back();
            for (const auto step : Steps) {
                const auto next = Add(cell, step);
                if (seen.count(next) || MapGenerator::ChunkOf(next) != coord || layout.InStrip(next)
                    || (avoidExit && next == layout.exit) || final.Edge(cell, next) == EdgeKind::Wall) continue;
                seen.insert(next);
                stack.push_back(next);
            }
        }
        return seen;
    };
    const auto withExit = reach(false);
    return withExit.count(layout.exit) && reach(true).size() + 1 == withExit.size();
}

inline bool ClearSightline(ChunkCache& final, const StartGroupLayout& layout) {
    const auto exitChunk = MapGenerator::ChunkOf(layout.exit);
    bool mayGetWindow = false;
    for (auto k = 0; k < SightlineCells; ++k) {
        const auto cell = Add(layout.front, {0, -k});
        const auto coord = MapGenerator::ChunkOf(cell);
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (next == layout.exit) continue;
            if (final.Edge(cell, next) == EdgeKind::Window) return false;
            if (mayGetWindow) continue;
            if (!final.visits && (coord == exitChunk || coord != MapGenerator::ChunkOf(next) || final.carve->IsPinned(coord))) continue;
            const auto cellHeight = final.ZoneOf(cell).height;
            const auto nextHeight = final.ZoneOf(next).height;
            if (cellHeight != nextHeight && (cellHeight == ZoneHeight::Tall || nextHeight == ZoneHeight::Tall)
                && coord != exitChunk && coord == MapGenerator::ChunkOf(next) && !final.carve->IsPinned(coord)) {
                if (!final.visits) return false;
                mayGetWindow = true;
            }
        }
    }
    return !mayGetWindow;
}

inline std::int32_t ExitDistance(ChunkCache& final, const StartGroupLayout& layout) {
    std::map<GridCoord, std::int32_t, CoordLess> seen{{layout.door, 0}};
    std::queue<GridCoord> queue;
    queue.push(layout.door);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        const auto distance = seen.at(cell);
        if (cell == layout.front && !final.visits) return distance + 1;
        if (distance >= MaxExitDistance) continue;
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || next == layout.exit || layout.InStrip(next) || !Walkable(final.Edge(cell, next))) continue;
            seen.emplace(next, distance + 1);
            queue.push(next);
        }
    }
    const auto front = seen.find(layout.front);
    return front == seen.end() ? -1 : front->second + 1;
}

inline bool PassesRules(ChunkCache& final, StartGroupPlan& plan) {
    const auto& layout = plan.layout;
    const auto edge = [&](GridCoord a, GridCoord b) { return final.Edge(a, b); };
    if (LeadsOn(layout, layout.e2Out, edge) != plan.leadsOnE2 || LeadsOn(layout, layout.e1Out, edge) != plan.leadsOnC1
        || edge(layout.door, Add(layout.door, {-1, 0})) != EdgeKind::Open
        || !ExitFits(final, layout) || !KeepsChunkWhole(final, layout) || !ClearSightline(final, layout)
        || final.ZoneOf(layout.front).height != ZoneHeight::Standard) return false;
    const auto west = Add(layout.front, {-1, 0}), east = Add(layout.front, {1, 0});
    if (!layout.InStrip(west) && !layout.InStrip(east) && Walkable(edge(layout.front, west)) && Walkable(edge(layout.front, east))) {
        return false;
    }
    plan.distance = ExitDistance(final, layout);
    return plan.distance >= 0;
}

inline bool ValidateFinal(MapGenerator& generator, StartGroupPlan& plan, PlanningZoneVisits* visits) {
    plan.carve.InstallBorders(generator);
    ChunkCache final{generator, &plan.carve, {}, visits};
    return PassesRules(final, plan);
}

inline bool GalleryZonesFit(ChunkCache& raw, const StartGroupLayout& layout) {
    const auto strip = layout.strip;
    const CellRect ring{strip.x - 1, strip.y - 1, strip.w + 2, strip.h + 2};
    for (auto i = -1; i < layout.galleryLength; ++i) {
        const auto cell = i < 0 ? layout.GalleryArchOut() : layout.Gallery(i);
        const auto zone = raw.ZoneOf(cell);
        if (zone.height != ZoneHeight::Standard || (zone.theme != ZoneTheme::Level0 && zone.theme != ZoneTheme::Office)
            || (strip.w > 0 && strip.h > 0 && ring.Contains(cell.x, cell.y))
            || layout.InStation(cell) || layout.InCorridor(cell) || cell == layout.exit
            || (std::abs(cell.x - layout.exit.x) <= 2 && std::abs(cell.y - layout.exit.y) <= 2)) return false;
    }
    return true;
}

template <class Edge>
bool GalleryLeadsOn(const StartGroupLayout& layout, Edge edge) {
    const auto start = layout.GalleryArchOut();
    std::set<GridCoord, CoordLess> seen{start};
    std::queue<GridCoord> queue;
    queue.push(start);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || layout.InGallery(next) || layout.InStrip(next) || layout.InStation(next)
                || next == layout.exit || !Walkable(edge(cell, next))) continue;
            seen.insert(next);
            if (seen.size() >= LeadsOnCells) return true;
            queue.push(next);
        }
    }
    return false;
}

// FrontRoomsStartGroup.TryGallery, on a plan that already passed every rule: the
// first wall, length and arch side that leave each of the plan's answers as it
// was. The plan is never moved for the hall, and stays plain when none fits.
inline std::optional<Candidate> TryGallery(ChunkCache& raw, const StartGroupTemplate& station, const StartGroupPlan& plain) {
    struct GalleryWall final { std::int32_t side, row; };
    for (const auto wall : {GalleryWall{-1, 2}, GalleryWall{-1, 3}, GalleryWall{1, 1}}) {
        for (const auto length : {8, 7, 6}) {
            for (const auto arch : {1, -1}) {
                StartGroupPlan plan;
                plan.root = plain.root;
                plan.rootIndex = plain.rootIndex;
                plan.ring = plain.ring;
                plan.layout = plain.layout;
                auto& layout = plan.layout;
                layout.gallerySide = wall.side;
                layout.galleryRow = wall.row;
                layout.galleryLength = length;
                layout.galleryArchSide = arch;
                if (wall.row >= layout.station.h || (wall.side < 0 && layout.station.y + wall.row == layout.e2In.y)
                    || !GalleryZonesFit(raw, layout)) continue;

                auto candidate = BuildCarve(raw, station, std::move(plan));
                auto& fit = candidate.plan;
                const auto edge = [&](GridCoord from, GridCoord to) { return candidate.Edge(raw, from, to); };
                fit.leadsOnE2 = plain.leadsOnE2;
                fit.leadsOnC1 = plain.leadsOnC1;
                if (LeadsOn(fit.layout, fit.layout.e2Out, edge) != plain.leadsOnE2
                    || LeadsOn(fit.layout, fit.layout.e1Out, edge) != plain.leadsOnC1
                    || fit.windowJoins != plain.windowJoins || fit.repairFailures != plain.repairFailures) continue;
                FinishCarve(raw.generator, station, candidate);
                // The carve on chunks generated without its borders: what the planner's overlay reads.
                ChunkCache overlay{raw.generator, &fit.carve, {}, raw.visits};
                if (!PassesRules(overlay, fit) || fit.distance != plain.distance || !GalleryLeadsOn(fit.layout, edge)) continue;
                return candidate;
            }
        }
    }
    return {};
}

}  // namespace start_group_detail

// Recreate the Unity floor-1 plan from an untouched revision-zero map. The
// caller can install the returned carve into its own generator and cache.
// gallery adds c6fbf18f's hall behind the station's glass where one fits.
inline std::optional<StartGroupPlan> PlanStartGroup(MapGenerator& generator, const StartGroupTemplate& station,
                                                   GridCoord doorWorldCell, std::int32_t stripRows = 20,
                                                   PlanningZoneVisits* visits = nullptr, bool gallery = false) {
    using namespace start_group_detail;
    if (!station.Valid() || stripRows < 0) return {};
    constexpr auto Margin = (RootRings + 8) * PeriodCells;
    const auto minDoor = std::numeric_limits<std::int32_t>::min() + Margin;
    const auto maxDoor = std::numeric_limits<std::int32_t>::max() - Margin;
    if (doorWorldCell.x < minDoor || doorWorldCell.x > maxDoor
        || static_cast<std::int64_t>(doorWorldCell.y) - stripRows < minDoor || doorWorldCell.y > maxDoor) return {};

    auto planningGenerator = generator;
    planningGenerator.SetBorderOverrides({});
    ChunkCache raw{planningGenerator, nullptr, {}, visits};
    std::optional<Candidate> first, chosen;
    std::int32_t rootIndex = 0, tried = 0;
    for (auto ring = 0; ring <= RootRings && !chosen && tried <= MaxLeadsOnRetries; ++ring) {
        for (auto b = -ring; b <= ring && !chosen && tried <= MaxLeadsOnRetries; ++b) {
            for (auto a = -ring; a <= ring && !chosen && tried <= MaxLeadsOnRetries; ++a) {
                if (std::max(std::abs(a), std::abs(b)) != ring) continue;
                StartGroupPlan plan;
                plan.root = {a * PeriodCells, b * PeriodCells};
                plan.rootIndex = rootIndex++;
                plan.ring = ring;
                plan.layout = MakeLayout(station, {doorWorldCell.x - plan.root.x, doorWorldCell.y - plan.root.y}, stripRows);
                if (!ZoneFits(planningGenerator, plan.layout, visits)) continue;

                ++tried;
                auto candidate = BuildCarve(raw, station, std::move(plan));
                const auto edge = [&](GridCoord from, GridCoord to) { return candidate.Edge(raw, from, to); };
                auto& p = candidate.plan;
                p.leadsOnE2 = LeadsOn(p.layout, p.layout.e2Out, edge);
                p.leadsOnC1 = LeadsOn(p.layout, p.layout.e1Out, edge);
                if (p.leadsOnE2 && p.leadsOnC1 && p.windowJoins == 0 && p.repairFailures == 0) chosen = std::move(candidate);
                else if (!first) first = std::move(candidate);
            }
        }
    }
    if (!chosen) chosen = std::move(first);
    if (!chosen) return {};
    FinishCarve(planningGenerator, station, *chosen);
    auto& plan = chosen->plan;
    plan.zoneRoots = tried;
    plan.leadsOnRetries = tried - 1;
    if (!ValidateFinal(planningGenerator, plan, visits)) return {};
    if (gallery) {
        planningGenerator.SetBorderOverrides({});
        if (auto withGallery = TryGallery(raw, station, plan)) {
            auto& fit = withGallery->plan;
            fit.zoneRoots = plan.zoneRoots;
            fit.leadsOnRetries = plan.leadsOnRetries;
            if (ValidateFinal(planningGenerator, fit, visits)) return std::move(fit);
        }
    }
    return std::move(plan);
}

}  // namespace frontrooms::migration
