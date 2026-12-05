#pragma once

#include "FrontRoomsMapArch.hpp"
#include "FrontRoomsMapGenerator.hpp"

#include <map>
#include <set>

namespace frontrooms::migration {

struct MapCarveEdge final {
    GridCoord a, b;
    EdgeKind kind = EdgeKind::Wall;
    bool isProtected = false;
};


struct MapCarveKeyMove final {
    GridCoord zone, from, site, to;
};

// Applying a resolved carve is separate from planning it. The caller owns the
// chunk cache: install borders before generating, apply after authored rooms,
// and invalidate Touched() whenever the carve changes.
class MapCarve final {
public:
    void Pin(GridCoord chunk) {
        auto& writes = Touch(chunk);
        if (writes.pinned) return;
        writes.pinned = true;
        pins_.push_back(chunk);
    }

    void Protect(GridCoord cell) { protectedCells_.insert(cell); }

    bool IsPinned(GridCoord chunk) const {
        const auto found = chunks_.find(chunk);
        return found != chunks_.end() && found->second.pinned;
    }

    const std::vector<GridCoord>& Pins() const noexcept { return pins_; }
    const std::vector<GridCoord>& Touched() const noexcept { return touched_; }

    // On either a new or existing edge, retain a single kind and write it to
    // both owners of a chunk seam. Invalid, non-adjacent endpoints are rejected.
    bool ForceEdge(GridCoord a, GridCoord b, EdgeKind kind, bool isProtected = false) {
        if (!Canonicalize(a, b) || kind > EdgeKind::Window) return false;
        const auto east = b.x > a.x;
        const auto id = MapGenerator::EdgeId(a, east);
        const auto inserted = edges_.insert_or_assign(id, MapCarveEdge{a, b, kind, isProtected}).second;
        const auto owner = MapGenerator::ChunkOf(a);
        const auto other = MapGenerator::ChunkOf(b);
        if (inserted) {
            const auto index = LocalIndexIn(owner, a);
            Touch(owner).edges.push_back({id, index, east ? Side::East : Side::North});
            if (owner != other) {
                const auto indexOther = LocalIndexIn(other, b);
                const auto sideIndex = east ? indexOther / N : indexOther % N;
                Touch(other).edges.push_back({id, sideIndex, east ? Side::West : Side::South});
            }
        }
        if (owner != other) borderOverrides_.insert_or_assign(id, kind);
        return true;
    }

    // The reception switch changes the two existing kinds without replacing
    // the planner's protection or the authored arch spans.
    bool SetForcedKind(GridCoord a, GridCoord b, EdgeKind kind) {
        const auto* edge = FindEdge(a, b);
        return edge && ForceEdge(edge->a, edge->b, kind, edge->isProtected);
    }

    bool TryForced(GridCoord a, GridCoord b, EdgeKind& kind) const {
        const auto* edge = FindEdge(a, b);
        if (!edge) return false;
        kind = edge->kind;
        return true;
    }

    bool IsProtected(GridCoord a, GridCoord b) const {
        const auto* edge = FindEdge(a, b);
        return edge && edge->isProtected;
    }

    bool SetArch(GridCoord a, GridCoord b, MapCarveArch span) {
        if (!Canonicalize(a, b)) return false;
        arches_.insert_or_assign(MapGenerator::EdgeId(a, b.x > a.x), span);
        return true;
    }

    bool TryArch(GridCoord a, GridCoord b, MapCarveArch& span) const {
        if (!Canonicalize(a, b)) return false;
        const auto found = arches_.find(MapGenerator::EdgeId(a, b.x > a.x));
        if (found == arches_.end()) return false;
        span = found->second;
        return true;
    }

    void AddLamp(GridCoord cell, ModuleLamp lamp) {
        const auto chunk = MapGenerator::ChunkOf(cell);
        Touch(chunk).lamps.push_back({LocalIndexIn(chunk, cell), lamp});
    }

    void MoveKey(MapCarveKeyMove move) { Touch(move.zone).key = move; }

    bool TryKeyMove(GridCoord zone, MapCarveKeyMove& move) const {
        const auto found = chunks_.find(zone);
        if (found == chunks_.end() || !found->second.key) return false;
        move = *found->second.key;
        return true;
    }

    void InstallBorders(MapGenerator& generator) const { generator.SetBorderOverrides(borderOverrides_); }

    void Apply(MapGenerator& generator, ChunkSnapshot& chunk) const {
        const auto found = chunks_.find(chunk.coord);
        if (found == chunks_.end()) return;
        const auto& writes = found->second;
        if (writes.pinned) DropRooms(generator, chunk);

        for (const auto& write : writes.edges) {
            const auto kind = edges_.at(write.id).kind;
            switch (write.side) {
            case Side::East: chunk.east[write.index] = kind; break;
            case Side::North: chunk.north[write.index] = kind; break;
            case Side::West: chunk.west[write.index] = kind; break;
            case Side::South: chunk.south[write.index] = kind; break;
            }
        }
        for (const auto& write : writes.lamps) chunk.lamp[write.index] = write.lamp;
        if (writes.key && chunk.hasKey) {
            chunk.keyCell = writes.key->to;
            chunk.keySiteCell = writes.key->to;
            chunk.keySpot = false;
            chunk.keyHost.clear();
        }
    }

private:
    static constexpr auto N = MapConstants::ChunkCells;
    enum class Side : std::uint8_t { East, North, West, South };

    struct CoordLess final {
        bool operator()(GridCoord a, GridCoord b) const noexcept {
            return a.x < b.x || (a.x == b.x && a.y < b.y);
        }
    };

    struct EdgeWrite final {
        std::uint64_t id;
        std::int32_t index;
        Side side;
    };

    struct LampWrite final {
        std::int32_t index;
        ModuleLamp lamp;
    };

    struct ChunkWrites final {
        bool pinned = false;
        std::vector<EdgeWrite> edges;
        std::vector<LampWrite> lamps;
        std::optional<MapCarveKeyMove> key;
    };

    std::map<GridCoord, ChunkWrites, CoordLess> chunks_;
    std::unordered_map<std::uint64_t, MapCarveEdge> edges_;
    MapGenerator::BorderOverrides borderOverrides_;
    std::unordered_map<std::uint64_t, MapCarveArch> arches_;
    std::set<GridCoord, CoordLess> protectedCells_;
    std::vector<GridCoord> pins_;
    std::vector<GridCoord> touched_;

    static bool Canonicalize(GridCoord& a, GridCoord& b) noexcept {
        const auto dx = static_cast<std::int64_t>(b.x) - a.x;
        const auto dy = static_cast<std::int64_t>(b.y) - a.y;
        if (std::abs(dx) + std::abs(dy) != 1) return false;
        if (dx < 0 || dy < 0) std::swap(a, b);
        return true;
    }

    static std::int32_t LocalIndexIn(GridCoord chunk, GridCoord cell) noexcept {
        const auto origin = MapGenerator::Cell(chunk, 0, 0);
        return LocalIndex(cell.x - origin.x, cell.y - origin.y);
    }

    const MapCarveEdge* FindEdge(GridCoord a, GridCoord b) const {
        if (!Canonicalize(a, b)) return nullptr;
        const auto found = edges_.find(MapGenerator::EdgeId(a, b.x > a.x));
        return found == edges_.end() ? nullptr : &found->second;
    }

    ChunkWrites& Touch(GridCoord coord) {
        const auto changed = chunks_.try_emplace(coord);
        if (changed.second) touched_.push_back(coord);
        return changed.first->second;
    }

    bool IntersectsProtected(GridCoord chunk, CellRect room) const {
        for (auto j = room.y; j < room.y + room.h; ++j) {
            for (auto i = room.x; i < room.x + room.w; ++i) {
                if (protectedCells_.count(MapGenerator::Cell(chunk, i, j))) return true;
            }
        }
        return false;
    }

    void DropRooms(MapGenerator& generator, ChunkSnapshot& chunk) const {
        std::vector<CellRect> kept, droppedModules;
        std::vector<RoomModuleRef> keptModules;
        for (std::size_t r = 0; r < chunk.rooms.size(); ++r) {
            const auto room = chunk.rooms[r];
            if (IntersectsProtected(chunk.coord, room)) {
                if (generator.ModuleOf(chunk, r)) droppedModules.push_back(room);
            } else {
                kept.push_back(room);
                keptModules.push_back(r < chunk.roomModules.size() ? chunk.roomModules[r] : RoomModuleRef{});
            }
        }
        if (kept.size() == chunk.rooms.size()) return;

        chunk.rooms = std::move(kept);
        chunk.roomModules = std::move(keptModules);
        generator.RebuildRoomDerivedData(chunk);

        // Dropping a room retains its already carved edges. Its module lamps
        // return to the last surviving module covering each cell, or Auto.
        for (const auto room : droppedModules) {
            for (auto j = room.y; j < room.y + room.h; ++j) {
                for (auto i = room.x; i < room.x + room.w; ++i) {
                    chunk.lamp[LocalIndex(i, j)] = KeptLamp(generator, chunk, i, j);
                }
            }
        }
    }

    static ModuleLamp KeptLamp(const MapGenerator& generator, const ChunkSnapshot& chunk,
                               std::int32_t i, std::int32_t j) {
        for (auto r = chunk.rooms.size(); r > 0; --r) {
            const auto* module = generator.ModuleOf(chunk, r - 1);
            const auto room = chunk.rooms[r - 1];
            if (module && room.Contains(i, j)) return module->LampAt(i - room.x, j - room.y);
        }
        return ModuleLamp::Auto;
    }
};

}  // namespace frontrooms::migration
