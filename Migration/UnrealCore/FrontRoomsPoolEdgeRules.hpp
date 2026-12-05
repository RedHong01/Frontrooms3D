#pragma once

#include "FrontRoomsMapGenerator.hpp"
#include "FrontRoomsPoolGeometry.hpp"
#include "FrontRoomsPoolRecipe.hpp"

#include <array>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>

namespace frontrooms::migration::pool {

struct PoolEdgeRecord final {
    ModuleSide side = ModuleSide::South;
    int index = 0;
    float archWidth = 0.f, crown = 0.f;
    EdgeStyle style = EdgeStyle::None;
    std::uint8_t trim = 0;
};

struct PoolStandIn final {
    std::string kit;
    float x = 0.f, z = 0.f, y = 0.f, yaw = 0.f, length = 0.f;
    bool collider = false, fromBase = false;
};

struct PoolEdgeModule final {
    RoomModuleData module;
    float baseY = 0.f;
    std::vector<PoolEdgeRecord> records;
    std::vector<CellTerrain> terrain;
    std::vector<PoolStandIn> standIns;
};

struct PoolInitialEdge final {
    GridCoord a, b;
    EdgeKind kind = EdgeKind::Wall;
    std::optional<PoolEdgeRecord> record;
};

class PoolInitialEdges;
inline std::optional<PoolInitialEdges> BuildPoolInitialEdges(
    const PoolRecipe& recipe, std::span<const PoolEdgeModule> library);

class PoolInitialEdges final {
public:
    static constexpr int VoidRoom = -1, Outside = -2;

    int RoomIndex(GridCoord cell) const {
        const auto room = rooms_.find(CellKey(cell));
        return room == rooms_.end() ? Outside : room->second;
    }

    const PoolInitialEdge* Find(GridCoord a, GridCoord b) const {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto index = edgeIndices_.find(MapGenerator::EdgeId(a, a.x < b.x));
        return index == edgeIndices_.end() ? nullptr : &ordered[index->second];
    }

    // The same first-insertion order as FrontRoomsPoolPlan.SetEdge.
    std::vector<PoolInitialEdge> ordered;

private:
    friend std::optional<PoolInitialEdges> BuildPoolInitialEdges(
        const PoolRecipe& recipe, std::span<const PoolEdgeModule> library);

    static std::uint64_t CellKey(GridCoord cell) {
        return static_cast<std::uint64_t>(static_cast<std::uint32_t>(cell.x)) << 32 |
            static_cast<std::uint32_t>(cell.y);
    }

    std::unordered_map<std::uint64_t, int> rooms_;
    std::unordered_map<std::uint64_t, std::size_t> edgeIndices_;
};

namespace edge_rule_detail {

struct Boundary final {
    ModuleEdge kind = ModuleEdge::Wall;
    const PoolEdgeRecord* record = nullptr;
};

struct PlacedRoom final {
    const PoolRecipeRoom* placement;
    const PoolEdgeModule* authored;

    float BaseY() const {
        if (!authored) return 0.f;
        return placement->variant == PoolRecipeTransform::DarkCopy ? DarkBaseMeters : authored->baseY;
    }

    float CeilingY() const {
        return BaseY() + MapConstants::CeilingMeters(authored ? authored->module.height : ZoneHeight::Standard);
    }

    Boundary Perimeter(GridCoord cell, int dx, int dy) const {
        if (!authored) return {};
        const auto i = cell.x - placement->origin.x;
        const auto j = cell.y - placement->origin.y;
        const auto side = dx == 1 ? ModuleSide::East : dx == -1 ? ModuleSide::West :
            dy == 1 ? ModuleSide::North : ModuleSide::South;
        const auto index = dx != 0 ? j : i;
        const auto along = dx != 0 ? placement->depth : placement->width;
        if (index < 0 || index >= along) return {};
        const auto record = std::find_if(authored->records.begin(), authored->records.end(), [=](const auto& entry) {
            return entry.side == side && entry.index == index;
        });
        return {authored->module.EdgeAt(i, j, dx, dy), record != authored->records.end() ? &*record : nullptr};
    }
};

inline EdgeKind ToPoolEdge(ModuleEdge edge) {
    switch (edge) {
    case ModuleEdge::Open: return EdgeKind::Open;
    case ModuleEdge::Arch: return EdgeKind::Arch;
    case ModuleEdge::Door: return EdgeKind::Door;
    default: return EdgeKind::Wall;
    }
}

inline bool IsGlass(const PoolEdgeRecord* record) {
    return record && (record->style == EdgeStyle::ObsWindow || record->style == EdgeStyle::ClearGlass);
}

inline int Rank(const PoolEdgeRecord& record) {
    if (IsGlass(&record)) return 4;
    if (record.style == EdgeStyle::Gate) return 3;
    if (record.style == EdgeStyle::RoundArch) return 2;
    return record.archWidth > 0.f ? 1 : 0;
}

inline PoolEdgeRecord Settle(PoolEdgeRecord record, const PlacedRoom& author, const PlacedRoom& a, const PlacedRoom& b) {
    if (record.style == EdgeStyle::RoundArch)
        record.crown = std::min(author.BaseY() + record.crown, std::min(a.CeilingY(), b.CeilingY()) - .3f);
    return record;
}

using Link = std::pair<int, int>;

inline void Select(PoolInitialEdge& edge, const PoolInitialEdges& graph, std::span<const PlacedRoom> rooms,
    const std::array<Link, 3>& fixedLinks, GridCoord entranceOutside, GridCoord entranceIn) {
    const auto a = edge.a, b = edge.b;
    if (a == entranceOutside && b == entranceIn) {
        edge.kind = EdgeKind::Arch;
        return;
    }

    const auto ra = graph.RoomIndex(a), rb = graph.RoomIndex(b);
    if (ra == PoolInitialEdges::Outside || rb == PoolInitialEdges::Outside) return;
    const bool voidA = ra == PoolInitialEdges::VoidRoom, voidB = rb == PoolInitialEdges::VoidRoom;
    if (voidA && voidB) return;

    const auto dx = b.x - a.x, dy = b.y - a.y;
    if (voidA || voidB) {
        const auto wall = voidA ? rooms[rb].Perimeter(b, -dx, -dy) : rooms[ra].Perimeter(a, dx, dy);
        if (IsGlass(wall.record)) edge.record = *wall.record;
        return;
    }

    const auto& roomA = rooms[ra];
    const auto& roomB = rooms[rb];
    if (ra == rb) {
        edge.kind = roomA.authored ? ToPoolEdge(roomA.authored->module.EdgeAt(
            a.x - roomA.placement->origin.x, a.y - roomA.placement->origin.y, dx, dy)) : EdgeKind::Open;
        return;
    }

    const auto partA = roomA.placement->part, partB = roomB.placement->part;
    if ((partA != partB || partA == PoolRecipePart::Approach || partB == PoolRecipePart::Approach) &&
        std::find(fixedLinks.begin(), fixedLinks.end(), Link{std::min(ra, rb), std::max(ra, rb)}) == fixedLinks.end())
        return;

    const auto wallA = roomA.Perimeter(a, dx, dy);
    const auto wallB = roomB.Perimeter(b, -dx, -dy);
    if (IsGlass(wallA.record)) {
        edge.record = *wallA.record;
        return;
    }
    if (IsGlass(wallB.record)) {
        edge.record = *wallB.record;
        return;
    }
    if (wallA.kind == ModuleEdge::Door || wallB.kind == ModuleEdge::Door) {
        edge.kind = EdgeKind::Door;
        return;
    }

    const auto openA = wallA.kind == ModuleEdge::Arch || wallA.kind == ModuleEdge::Open;
    const auto openB = wallB.kind == ModuleEdge::Arch || wallB.kind == ModuleEdge::Open;
    if (!openA && !openB) return;

    const auto* aRecord = openA ? wallA.record : nullptr;
    const auto* bRecord = openB ? wallB.record : nullptr;
    if (aRecord && bRecord) {
        const auto aRank = Rank(*aRecord), bRank = Rank(*bRecord);
        if (bRank > aRank || (bRank == aRank && bRecord->archWidth > aRecord->archWidth)) aRecord = nullptr;
    }
    if (aRecord) edge.record = Settle(*aRecord, roomA, roomA, roomB);
    else if (bRecord) edge.record = Settle(*bRecord, roomB, roomA, roomB);
    edge.kind = EdgeKind::Arch;
}

} // namespace edge_rule_detail

// Mirrors FrontRoomsPoolPlan.SetEdge up to, but before, the directed-walk Repair.
inline std::optional<PoolInitialEdges> BuildPoolInitialEdges(
    const PoolRecipe& recipe, std::span<const PoolEdgeModule> library) {
    using namespace edge_rule_detail;
    PoolInitialEdges result;
    constexpr auto n = MapConstants::ChunkCells;
    constexpr auto minCell = std::numeric_limits<std::int32_t>::min();
    constexpr auto maxCell = std::numeric_limits<std::int32_t>::max();
    result.rooms_.reserve(recipe.chunks.size() * MapConstants::CellsPerChunk);
    for (const auto chunk : recipe.chunks) {
        if (static_cast<std::int64_t>(chunk.x) * n <= minCell ||
            static_cast<std::int64_t>(chunk.y) * n <= minCell ||
            static_cast<std::int64_t>(chunk.x) * n + n > maxCell ||
            static_cast<std::int64_t>(chunk.y) * n + n > maxCell)
            return std::nullopt;
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const auto cell = MapGenerator::Cell(chunk, i, j);
                if (!result.rooms_.emplace(result.CellKey(cell), PoolInitialEdges::VoidRoom).second)
                    return std::nullopt;
            }
        }
    }

    std::vector<PlacedRoom> rooms;
    rooms.reserve(recipe.rooms.size());
    for (const auto& room : recipe.rooms) {
        const auto module = std::find_if(library.begin(), library.end(), [&](const auto& candidate) {
            return candidate.module.id == room.sourceId;
        });
        if (room.width < 1 || room.width > n || room.depth < 1 || room.depth > n ||
            static_cast<std::int64_t>(room.origin.x) + room.width > maxCell ||
            static_cast<std::int64_t>(room.origin.y) + room.depth > maxCell)
            return std::nullopt;
        if (room.variant != PoolRecipeTransform::Approach) {
            if (module == library.end()) return std::nullopt;
            const auto& data = module->module;
            const auto w = static_cast<std::size_t>(room.width), d = static_cast<std::size_t>(room.depth);
            if (data.width != room.width || data.depth != room.depth || data.south.size() != w ||
                data.north.size() != w || data.west.size() != d || data.east.size() != d ||
                data.innerEast.size() != (w - 1) * d || data.innerNorth.size() != w * (d - 1))
                return std::nullopt;
        }
        for (int j = 0; j < room.depth; ++j) {
            for (int i = 0; i < room.width; ++i) {
                const auto cell = result.rooms_.find(result.CellKey({room.origin.x + i, room.origin.y + j}));
                if (cell == result.rooms_.end() || cell->second != PoolInitialEdges::VoidRoom) return std::nullopt;
                cell->second = static_cast<int>(rooms.size());
            }
        }
        const auto* authored = room.variant == PoolRecipeTransform::Approach ? nullptr : &*module;
        rooms.push_back({&room, authored});
    }

    const auto findRoom = [&](std::string_view id) -> int {
        const auto room = std::find_if(rooms.begin(), rooms.end(), [&](const auto& entry) { return entry.placement->id == id; });
        return room != rooms.end() ? static_cast<int>(room - rooms.begin()) : -1;
    };
    const auto approach = findRoom("Approach"), entry = findRoom("PC_Entry");
    const auto hall = findRoom("PC_Hall"), turn = findRoom("PL_Turn");
    const auto stair = findRoom("PL_FireStair"), darkGate = findRoom("PL_Dark");
    if (approach < 0 || entry < 0 || hall < 0 || turn < 0 || stair < 0 || darkGate < 0)
        return std::nullopt;
    const std::array<Link, 3> links{{std::minmax(approach, entry), std::minmax(hall, turn), std::minmax(stair, darkGate)}};
    const auto entranceIn = rooms[approach].placement->origin;
    const GridCoord entranceOutside{entranceIn.x, entranceIn.y - 1};
    const auto setEdge = [&](GridCoord a, GridCoord b) {
        const auto key = MapGenerator::EdgeId(a, a.x < b.x);
        if (!result.edgeIndices_.try_emplace(key, result.ordered.size()).second) return;
        PoolInitialEdge edge{a, b, EdgeKind::Wall, {}};
        Select(edge, result, rooms, links, entranceOutside, entranceIn);
        result.ordered.push_back(std::move(edge));
    };
    for (const auto chunk : recipe.chunks) {
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const auto cell = MapGenerator::Cell(chunk, i, j);
                setEdge(cell, {cell.x + 1, cell.y});
                setEdge(cell, {cell.x, cell.y + 1});
                setEdge({cell.x - 1, cell.y}, cell);
                setEdge({cell.x, cell.y - 1}, cell);
            }
        }
    }
    return result;
}

} // namespace frontrooms::migration::pool
