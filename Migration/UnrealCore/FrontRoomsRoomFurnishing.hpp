#pragma once

#include "FrontRoomsFloorStation.hpp"
#include "FrontRoomsRoomMarkerPlan.hpp"

#include <bit>
#include <cmath>
#include <span>

namespace frontrooms::migration {

using RoomFurnishingRect = roomMarkers::Rect;
using RoomPileSite = roomMarkers::Disc;

enum class RoomFillKind : std::uint8_t { None, Office, Pile };

struct RoomFurnishingInputs final {
    const StairFloorReservation* reservation = nullptr;
    const FloorBands* activeBands = nullptr;
    const FloorBands* retiredBandsForChunk = nullptr;
    std::span<const RoomFurnishingRect> startKeepClear;
    std::span<const RoomFurnishingRect> placedFloorProps;
    std::optional<roomMarkers::Point> spawnOverride;
    float pileChance = .35f;
    bool dressOffices = true, hasPoolCells = false;
};

struct RoomFurnishingPlan final {
    bool eligible = false;
    RoomFillKind kind = RoomFillKind::None;
    std::int32_t seed = 0;
    float ceiling = 0.f;
    RoomFurnishingRect floor{};
    std::vector<RoomFurnishingRect> keepClear, columns, obstacles;
    std::optional<RoomPileSite> pile;
};

namespace room_furnishing_detail {

inline constexpr float Cell = MapConstants::CellSizeMeters, Wall = .08f, Grid = Cell * 2.f;
inline constexpr float Entry = 1.0f, Door = 1.2f, ColumnSmall = .60f, ColumnLarge = .90f;

inline bool Overlaps(RoomFurnishingRect a, RoomFurnishingRect b) {
    return a.minX < b.maxX && b.minX < a.maxX && a.minZ < b.maxZ && b.minZ < a.maxZ;
}

inline bool Contains(RoomFurnishingRect rect, float x, float z) {
    return x >= rect.minX && x < rect.maxX && z >= rect.minZ && z < rect.maxZ;
}

inline float Distance(RoomFurnishingRect rect, float x, float z) {
    const auto dx = std::max({rect.minX - x, 0.f, x - rect.maxX});
    const auto dz = std::max({rect.minZ - z, 0.f, z - rect.maxZ});
    return std::sqrt(dx * dx + dz * dz);
}

inline RoomFurnishingRect AcrossEdge(GridCoord cell, GridCoord step, float depth) {
    const float x = cell.x * Cell, z = cell.y * Cell;
    if (step.x == 1) return {x + Cell - depth, z, x + Cell, z + Cell};
    if (step.x == -1) return {x, z, x + depth, z + Cell};
    if (step.y == 1) return {x, z + Cell - depth, x + Cell, z + Cell};
    return {x, z, x + Cell, z + depth};
}

inline EdgeKind Edge(const ChunkSnapshot& chunk, GridCoord cell, GridCoord step) {
    const auto i = LocalIndex(cell.x, cell.y);
    if (step.x == 1) return chunk.east[i];
    if (step.x == -1) return cell.x > 0 ? chunk.east[i - 1] : chunk.west[cell.y];
    if (step.y == 1) return chunk.north[i];
    return cell.y > 0 ? chunk.north[i - MapConstants::ChunkCells] : chunk.south[cell.x];
}

inline void AddModuleClearance(const RoomModuleData& module, const CellRect& room, RoomFurnishingPlan& out) {
    for (int j = 0; j < module.depth; ++j) {
        for (int i = 0; i < module.width; ++i) {
            const auto x = (room.x + i) * Cell, z = (room.y + j) * Cell;
            const auto Add = [&](ModuleEdge edge, bool east) {
                if (edge == ModuleEdge::Open) return;
                const bool wall = edge == ModuleEdge::Wall;
                const auto half = wall ? Wall : Entry + Wall;
                const auto rect = east ? RoomFurnishingRect{x + Cell - half, z, x + Cell + half, z + Cell} :
                    RoomFurnishingRect{x, z + Cell - half, x + Cell, z + Cell + half};
                (wall ? out.obstacles : out.keepClear).push_back(rect);
            };
            if (i + 1 < module.width) Add(module.innerEast[i + j * (module.width - 1)], true);
            if (j + 1 < module.depth) Add(module.innerNorth[i + j * module.width], false);
        }
    }
}

}  // namespace room_furnishing_detail

inline std::optional<RoomPileSite> PlaceRoomPile(CellRect room, std::span<const RoomFurnishingRect> columns,
                                                std::span<const RoomFurnishingRect> keepClear) {
    using namespace room_furnishing_detail;
    constexpr float Ring = .6f, MinRadius = 1.2f;
    const float minX = room.x * Cell + Wall, minZ = room.y * Cell + Wall;
    const float maxX = (room.x + room.w) * Cell - Wall, maxZ = (room.y + room.h) * Cell - Wall;
    float x = (minX + maxX) * .5f, z = (minZ + maxZ) * .5f;
    if (!columns.empty()) {
        x = (std::floor(x / Grid) + .5f) * Grid;
        z = (std::floor(z / Grid) + .5f) * Grid;
    }
    float radius = std::min(3.2f, std::min(room.w, room.h) * Cell * .22f);
    radius = std::min(radius, std::min({x - minX, maxX - x, z - minZ, maxZ - z}) - Ring);
    for (const auto column : columns) radius = std::min(radius, Distance(column, x, z) - Ring);
    for (const auto strip : keepClear) radius = std::min(radius, Distance(strip, x, z));
    return radius >= MinRadius ? std::optional<RoomPileSite>{{x, z, radius}} : std::nullopt;
}

inline float BandedRoomPileChance(const FloorBands* bands, GridCoord origin, CellRect room, float chance) {
    if (!bands) return chance;
    const auto front = bands->front;
    const auto r = FloorBands::ApproachCells;
    room.x += origin.x;
    room.y += origin.y;
    if (room.Overlaps({front.x - r, front.y - r, 2 * r + 1, 2 * r + 1})) return 0.f;
    for (int j = 0; j < room.h; ++j)
        for (int i = 0; i < room.w; ++i)
            if (bands->At({room.x + i, room.y + j}) == FloorBand::Calm) return 0.f;
    return bands->At({room.x + room.w / 2, room.y + room.h / 2}) == FloorBand::Pressure ? std::max(chance, .6f) : chance;
}

// The gameplay dresser supplies footprints only for module props which were
// actually placed. Rectangles, including reserved-door strips and spots, are
// measured in chunk-local metres so both the art planner and renderer agree.
inline RoomFurnishingPlan PlanRoomFurnishing(MapGenerator& generator, const ChunkSnapshot& chunk,
                                             std::size_t index, const RoomFurnishingInputs& in = {}) {
    using namespace room_furnishing_detail;
    constexpr int N = MapConstants::ChunkCells;
    RoomFurnishingPlan out;
    if (index >= chunk.rooms.size() || in.hasPoolCells || !chunk.RoomIntact(index)) return out;
    const auto room = chunk.rooms[index];
    if (room.x < 0 || room.y < 0 || room.w <= 0 || room.h <= 0 || room.w > N - room.x || room.h > N - room.y)
        return out;
    const auto origin = MapGenerator::Cell(chunk.coord, 0, 0);
    const CellRect worldRoom{origin.x + room.x, origin.y + room.y, room.w, room.h};
    const auto* reserved = in.reservation;
    const bool hasStart = reserved && !reserved->startAreaCleared && reserved->startArea.w > 0 && reserved->startArea.h > 0;
    if ((hasStart && worldRoom.Overlaps(reserved->startArea)) ||
        (reserved && reserved->exit && worldRoom.Overlaps(reserved->exit->area))) return out;

    const auto zone = generator.ZoneOf({worldRoom.x, worldRoom.y});
    const auto* module = generator.ModuleOf(chunk, index);
    constexpr GridCoord Directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int j = room.y; j < room.y + room.h; ++j) {
        for (int i = room.x; i < room.x + room.w; ++i) {
            const GridCoord a{origin.x + i, origin.y + j};
            const auto other = generator.ZoneOf(a);
            if (other.theme != zone.theme || other.height != zone.height) return {};
            for (const auto step : Directions) {
                if (room.Contains(i + step.x, j + step.y)) continue;
                const GridCoord b{a.x + step.x, a.y + step.y};
                auto edge = Edge(chunk, {i, j}, step);
                if (reserved && (reserved->IsExit(a) || reserved->IsExit(b))) edge = reserved->EffectiveEdge(a, b, edge);
                if (edge != EdgeKind::Wall)
                    out.keepClear.push_back(AcrossEdge({i, j}, step, (edge == EdgeKind::Door ? Door : Entry) + Wall));
            }
        }
    }
    out.eligible = true;
    const auto channel = std::bit_cast<std::int32_t>(std::uint32_t(chunk.coord.x) * 16u + std::uint32_t(index));
    out.seed = std::bit_cast<std::int32_t>(MapHash::Hash(generator.Seed(), channel, chunk.coord.y, 307, chunk.revision));
    out.ceiling = MapConstants::CeilingMeters(zone.height);
    out.floor = {room.x * Cell + Wall, room.y * Cell + Wall,
        (room.x + room.w) * Cell - Wall, (room.y + room.h) * Cell - Wall};

    for (int j = room.y + 1; j < room.y + room.h; ++j)
        for (int i = room.x + 1; i < room.x + room.w; ++i) {
            const auto corner = i + j * (N + 1);
            if (!chunk.pillar[corner]) continue;
            const float half = (chunk.pillarStyle[corner] & ChunkSnapshot::ColumnLarge ? ColumnLarge : ColumnSmall) * .5f;
            out.columns.push_back({i * Cell - half, j * Cell - half, i * Cell + half, j * Cell + half});
        }
    out.obstacles = out.columns;
    out.obstacles.insert(out.obstacles.end(), in.placedFloorProps.begin(), in.placedFloorProps.end());

    if (hasStart) {
        const auto arrival = reserved->startDoor;
        if (worldRoom.Contains(arrival.x, arrival.y)) {
            const bool stair = arrival.y < reserved->startArea.y;
            out.keepClear.push_back(AcrossEdge({arrival.x - origin.x, arrival.y - origin.y}, {0, stair ? 1 : -1}, Door + Wall));
        }
        const RoomFurnishingRect roomCells{room.x * Cell, room.y * Cell, (room.x + room.w) * Cell, (room.y + room.h) * Cell};
        for (const auto clear : in.startKeepClear)
            if (Overlaps(clear, roomCells)) out.keepClear.push_back(clear);
    } else if (chunk.coord == GridCoord{} && room.Contains(N / 2, N / 2)) {
        const float mid = (N / 2 + .5f) * Cell;
        const auto spawn = in.spawnOverride.value_or(roomMarkers::Point{mid, .05f, mid});
        out.keepClear.push_back({spawn.x - 1.f, spawn.z - 1.f, spawn.x + 1.f, spawn.z + 1.f});
    }
    if (chunk.hasKey && worldRoom.Contains(chunk.keyCell.x, chunk.keyCell.y)) {
        const float x = chunk.keySpot ? chunk.keyX : (chunk.keyCell.x - origin.x + .5f) * Cell;
        const float z = chunk.keySpot ? chunk.keyZ : (chunk.keyCell.y - origin.y + .5f) * Cell;
        const bool raised = chunk.keySpot && chunk.keyY >= .05f &&
            std::any_of(in.placedFloorProps.begin(), in.placedFloorProps.end(), [&](auto rect) { return Contains(rect, x, z); });
        if (!raised) out.keepClear.push_back({x - .5f, z - .5f, x + .5f, z + .5f});
    }
    if (module) {
        for (const auto& marker : module->markers) {
            if (marker.kind != ModuleMarkerKind::RelayEntry) continue;
            const float x = room.x * Cell + marker.x, z = room.y * Cell + marker.z;
            out.keepClear.push_back({x - .4f, z - .4f, x + .4f, z + .4f});
        }
        AddModuleClearance(*module, room, out);
    }

    const auto fill = module ? module->fill : ModuleFill::Auto;
    if (fill == ModuleFill::Office || (fill == ModuleFill::Auto && zone.theme == ZoneTheme::Office)) {
        if (in.dressOffices) out.kind = RoomFillKind::Office;
        return out;
    }
    const auto rawChance = zone.height == ZoneHeight::Tall ? std::max(in.pileChance, .6f) : in.pileChance;
    const auto chance = BandedRoomPileChance(in.activeBands ? in.activeBands : in.retiredBandsForChunk, origin, room, rawChance);
    if (fill != ModuleFill::Pile &&
        !(fill == ModuleFill::Auto && std::min(room.w, room.h) >= 4 && MapHash::Unit(std::uint32_t(out.seed)) < chance)) return out;

    auto pileClear = out.keepClear;
    pileClear.insert(pileClear.end(), out.obstacles.begin() + out.columns.size(), out.obstacles.end());
    out.pile = PlaceRoomPile(room, out.columns, pileClear);
    if (out.pile) out.kind = RoomFillKind::Pile;
    return out;
}
}  // namespace frontrooms::migration
