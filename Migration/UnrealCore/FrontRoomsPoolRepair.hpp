#pragma once

#include "FrontRoomsPoolEdgeRules.hpp"
#include "FrontRoomsPoolWalk.hpp"

#include <bit>
#include <cmath>
#include <numbers>

namespace frontrooms::migration::pool {

struct PoolRepairResult final {
    // Indices into PoolInitialEdges::ordered, in the order Unity repairs them.
    std::vector<std::size_t> opened;
    std::size_t missing = 0;
};

namespace pool_repair_detail {

using edge_rule_detail::PlacedRoom;

inline constexpr float repairArch = 1.4f;

struct KitFootprint final {
    float halfX, halfZ, bottom;
};

inline std::optional<KitFootprint> Footprint(const PoolStandIn& kit) {
    constexpr std::array<std::string_view, 6> exempt{
        "Kit_FloorDrain", "Kit_MainDrainGrate", "Kit_DepthMark", "Kit_CourtLines", "Kit_PipeRail", "Kit_GateBars"
    };
    if (std::find(exempt.begin(), exempt.end(), kit.kit) != exempt.end()) return std::nullopt;
    struct Rule final { std::string_view id; KitFootprint fixed; float defaultLength = 0.f; };
    // ModuleStandIn.Footprint, the clearance box used by the source planner.
    constexpr std::array<Rule, 18> rules{{
        {"Kit_TowelDesk", {.05f, .36f, 0.f}, 3.f},
        {"Kit_SignBlank", {0.f, .03f, -.2f}, 1.2f},
        {"Kit_LockerBank", {0.f, .22f, 0.f}, 3.4f},
        {"Kit_LockerBench", {0.f, .18f, 0.f}, 3.4f},
        {"Kit_ShowerSet", {.08f, .3f, 1.f}},
        {"Kit_GlassBlockHalfWall", {.01f, .07f, 0.f}, 2.9f},
        {"Kit_GlassBlockWall", {0.f, .03f, 0.f}, 3.4f},
        {"Kit_PoolLadder", {.29f, .39f, 0.f}},
        {"Kit_GuardChair", {.34f, .33f, 0.f}},
        {"Kit_RingBuoy", {.39f, .11f, -.39f}},
        {"Kit_RulesBoard", {.6f, .03f, -.45f}},
        {"Kit_PaceClock", {.44f, .05f, -.44f}},
        {"Kit_ObsWindow", {.5f, .04f, -.19f}},
        {"Kit_Soffit", {0.f, 1.5f, 0.f}, 15.f},
        {"Kit_Beam", {0.f, .25f, 0.f}, 15.f},
        {"Kit_PipeRun", {0.f, .08f, -.07f}, 6.f},
        {"Kit_Oculus", {.78f, .05f, -.78f}},
        {"Kit_SlideTube", {.5f, 3.7f, -2.1f}}
    }};
    const auto rule = std::find_if(rules.begin(), rules.end(), [&](const Rule& entry) { return entry.id == kit.kit; });
    if (rule == rules.end()) return KitFootprint{.25f, .25f, 0.f};
    auto box = rule->fixed;
    if (rule->defaultLength > 0.f)
        box.halfX += (kit.length > 0.f ? kit.length : rule->defaultLength) * .5f;
    return box;
}

inline ZoneTheme Theme(const PlacedRoom& room) {
    if (!room.authored) return ZoneTheme::Level0;
    return room.placement->variant == PoolRecipeTransform::DarkCopy ? ZoneTheme::PoolDark : room.authored->module.theme;
}

inline CellTerrain TerrainAt(const PlacedRoom& room, GridCoord cell) {
    if (!room.authored) return {};
    const auto i = cell.x - room.placement->origin.x;
    const auto j = cell.y - room.placement->origin.y;
    const auto index = i + j * room.placement->width;
    const auto& source = room.authored->terrain[index];
    if (room.placement->variant == PoolRecipeTransform::ExitDryNorthEast && index == 3)
        return {};
    if (room.placement->variant != PoolRecipeTransform::DarkCopy) return source;
    CellTerrain dark;
    dark.water = Water::Wade;
    dark.floorY = source.water == Water::Wade ? -2.80f : DarkBaseMeters;
    dark.waterY = -1.5f;
    return dark;
}

inline PoolEdgeRecord RepairRecord(const PlacedRoom& a, const PlacedRoom& b) {
    PoolEdgeRecord record;
    record.archWidth = repairArch;
    if (Theme(a) == ZoneTheme::PoolLevel && Theme(b) == ZoneTheme::PoolLevel) {
        record.style = EdgeStyle::RoundArch;
        record.crown = 2.3f;
        record = edge_rule_detail::Settle(record, a, a, b);
    }
    return record;
}

inline float RepairOpeningTop(const PoolEdgeRecord& record, const PlacedRoom& a, const PlacedRoom& b, float floorMax) {
    const float ceilMin = std::min(a.CeilingY(), b.CeilingY());
    const float baseMin = std::min(a.BaseY(), b.BaseY());
    if (record.style == EdgeStyle::RoundArch) {
        const float crown = std::min(record.crown > 0.f || baseMin < -.01f ? record.crown : baseMin + 2.3f,
            ceilMin - .3f);
        return std::min(std::max(crown, floorMax + record.archWidth * .5f + 1.2f), ceilMin - .05f);
    }
    const float top = baseMin + std::min(2.2f, ceilMin - baseMin - .2f);
    return top < floorMax + 2.f ? std::min(floorMax + 2.f, ceilMin - .05f) : top;
}

inline bool KitBlocks(const PlacedRoom& room, const PoolStandIn& kit, float floor, bool alongX,
    float line, float start, float half, float top, bool round,
    float centre = CellMeters * .5f, float margin = .1f) {
    const auto box = Footprint(kit);
    if (!box) return false;
    const float low = (kit.fromBase ? room.BaseY() : floor) + kit.y + box->bottom;
    if (low >= top - .02f) return false;
    const double yaw = kit.yaw * (std::numbers::pi / 180.0);
    const float cos = static_cast<float>(std::abs(std::cos(yaw)));
    const float sin = static_cast<float>(std::abs(std::sin(yaw)));
    const float px = room.placement->origin.x * CellMeters + kit.x;
    const float pz = room.placement->origin.y * CellMeters + kit.z;
    const float off = std::abs((alongX ? pz : px) - line);
    const float along = (alongX ? px : pz) - start;
    const float offExtent = (alongX ? sin : cos) * box->halfX + (alongX ? cos : sin) * box->halfZ;
    const float alongExtent = (alongX ? cos : sin) * box->halfX + (alongX ? sin : cos) * box->halfZ;
    if (off - offExtent > .35f) return false;
    const float spring = top - half;
    const float rise = low - spring;
    const float span = round && low > spring
        ? static_cast<float>(std::sqrt(static_cast<double>(std::max(0.f, half * half - rise * rise))))
        : half;

    return along + alongExtent > centre - span - margin && along - alongExtent < centre + span + margin;
}

inline bool OpeningClear(const PoolInitialEdge& edge, const PlacedRoom& a, const PlacedRoom& b) {
    const auto opening = RepairRecord(a, b);
    const float floorA = TerrainAt(a, edge.a).floorY, floorB = TerrainAt(b, edge.b).floorY;
    const float top = RepairOpeningTop(opening, a, b, std::max(floorA, floorB));
    const bool alongX = edge.a.y != edge.b.y;
    const float line = (alongX ? edge.b.y : edge.b.x) * CellMeters;
    const float start = (alongX ? edge.a.x : edge.a.y) * CellMeters;
    const auto blocked = [&](const PlacedRoom& room, float floor) {
        return room.authored && std::any_of(room.authored->standIns.begin(), room.authored->standIns.end(),
            [&](const auto& kit) {
                return KitBlocks(room, kit, floor, alongX, line, start, repairArch * .5f, top,
                    opening.style == EdgeStyle::RoundArch);
            });
    };
    return !blocked(a, floorA) && !blocked(b, floorB);
}

inline std::int64_t SignedKey(const PoolInitialEdge& edge) {
    return std::bit_cast<std::int64_t>(MapGenerator::EdgeId(edge.a, edge.a.x < edge.b.x));
}

} // namespace pool_repair_detail

// Mirrors FrontRoomsPoolPlan.Repair. The graph must come from the same recipe
// and library; changing an edge in place preserves its original hash order.
inline std::optional<PoolRepairResult> RepairPoolEdges(const PoolRecipe& recipe,
    std::span<const PoolEdgeModule> library, PoolInitialEdges& graph) {
    using namespace pool_repair_detail;
    std::vector<PlacedRoom> rooms;
    std::vector<GridCoord> cells;
    rooms.reserve(recipe.rooms.size());
    cells.reserve(recipe.chunks.size() * MapConstants::CellsPerChunk);
    std::optional<GridCoord> entrance;
    for (const auto& room : recipe.rooms) {
        const PoolEdgeModule* authored = nullptr;
        if (room.variant == PoolRecipeTransform::Approach) {
            entrance = room.origin;
        } else {
            const auto module = std::find_if(library.begin(), library.end(), [&](const auto& candidate) {
                return candidate.module.id == room.sourceId;
            });
            if (module == library.end() || module->module.width != room.width || module->module.depth != room.depth ||
                module->terrain.size() != static_cast<std::size_t>(room.width * room.depth))
                return std::nullopt;
            authored = &*module;
        }
        for (int j = 0; j < room.depth; ++j) {
            for (int i = 0; i < room.width; ++i) {
                const GridCoord cell{room.origin.x + i, room.origin.y + j};
                if (graph.RoomIndex(cell) != static_cast<int>(rooms.size())) return std::nullopt;
                cells.push_back(cell);
            }
        }
        rooms.push_back({&room, authored});
    }
    if (!entrance || graph.RoomIndex(*entrance) < 0) return std::nullopt;

    const auto canStep = [&](GridCoord a, GridCoord b) {
        const auto ra = graph.RoomIndex(a), rb = graph.RoomIndex(b);
        if (ra < 0 || rb < 0) return false;
        const auto* edge = graph.Find(a, b);
        return edge && CanStep(TerrainAt(rooms[ra], a), TerrainAt(rooms[rb], b),
            edge->kind, {b.x - a.x, b.y - a.y});
    };
    PoolRepairResult result;
    for (int guard = 0; ; ++guard) {
        const auto fwd = WalkTree::Search(*entrance, canStep);
        const auto back = WalkTree::Search(*entrance, [&](GridCoord a, GridCoord b) { return canStep(b, a); });
        const auto home = [&](GridCoord cell) { return fwd.Contains(cell) && back.Contains(cell); };
        result.missing = static_cast<std::size_t>(std::count_if(cells.begin(), cells.end(), [&](auto at) { return !home(at); }));
        if (result.missing == 0 || guard == 200) return result;

        std::vector<std::vector<std::size_t>> runs(rooms.size());
        for (std::size_t index = 0; index < graph.ordered.size(); ++index) {
            const auto& edge = graph.ordered[index];
            if (edge.kind != EdgeKind::Wall || edge.record) continue;
            const auto ra = graph.RoomIndex(edge.a), rb = graph.RoomIndex(edge.b);
            if (ra < 0 || rb < 0 || ra == rb) continue;
            const auto ha = home(edge.a), hb = home(edge.b);
            if (ha == hb) continue;
            const auto& a = rooms[ra];
            const auto& b = rooms[rb];
            if (a.placement->part != b.placement->part || a.placement->part == PoolRecipePart::Approach ||
                a.placement->id == "PL_FireStair" || b.placement->id == "PL_FireStair") continue;
            const auto dx = edge.b.x - edge.a.x, dy = edge.b.y - edge.a.y;
            const auto fa = TerrainAt(a, edge.a).EdgeFloor(dx, dy);
            const auto fb = TerrainAt(b, edge.b).EdgeFloor(-dx, -dy);
            if (std::abs(fa - fb) <= StepUpMeters + 1e-3f) runs[ha ? rb : ra].push_back(index);
        }
        auto& run = *std::max_element(runs.begin(), runs.end(),
            [](const auto& a, const auto& b) { return a.size() < b.size(); });
        if (run.empty()) return result;
        std::sort(run.begin(), run.end(), [&](std::size_t a, std::size_t b) {
            return SignedKey(graph.ordered[a]) < SignedKey(graph.ordered[b]);
        });

        // Unity tries the middle, then alternates left/right, falling back to the middle.
        const auto count = static_cast<int>(run.size()), middle = count / 2;
        auto pick = run[middle];
        for (int step = 0; step < 2 * count; ++step) {
            const auto i = middle + (step + 1) / 2 * (step % 2 == 1 ? -1 : 1);
            if (i < 0 || i >= count) continue;
            const auto& edge = graph.ordered[run[i]];
            if (OpeningClear(edge, rooms[graph.RoomIndex(edge.a)], rooms[graph.RoomIndex(edge.b)])) {
                pick = run[i];
                break;
            }
        }
        auto& edge = graph.ordered[pick];
        edge.kind = EdgeKind::Arch;
        edge.record = RepairRecord(rooms[graph.RoomIndex(edge.a)], rooms[graph.RoomIndex(edge.b)]);
        result.opened.push_back(pick);
    }
}

} // namespace frontrooms::migration::pool
