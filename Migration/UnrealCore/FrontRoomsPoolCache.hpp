#pragma once

#include "FrontRoomsMapCarve.hpp"
#include "FrontRoomsPoolRepair.hpp"

#include <memory>
#include <optional>
#include <unordered_map>

namespace frontrooms::migration::pool {

struct PoolOverlayChunk final {
    std::array<GridCoord, MapConstants::CellsPerChunk> zone{};
    std::array<ZoneHeight, MapConstants::CellsPerChunk> height{};
    std::array<EdgeKind, MapConstants::CellsPerChunk> east{}, north{};
    std::array<EdgeKind, MapConstants::ChunkCells> west{}, south{};
    std::array<ModuleLamp, MapConstants::CellsPerChunk> lamp{};
    std::array<CellTerrain, MapConstants::CellsPerChunk> terrain{};
    std::vector<CellRect> rooms;
    std::vector<RoomModuleRef> roomModules;
    std::vector<std::size_t> planRoomIndices;
    std::unordered_map<std::uint64_t, PoolEdgeRecord> records;
};

class PoolCacheOverlay final {
public:
    static constexpr std::int32_t ZoneBase = 1 << 24;
    static constexpr std::int32_t VoidZoneIndex = 4095;

    static std::shared_ptr<const PoolCacheOverlay> Build(const PoolRecipe& recipe,
        const PoolInitialEdges& graph, std::span<const PoolEdgeModule> library);

    const PoolOverlayChunk* Find(GridCoord chunk) const {
        const auto found = chunks_.find(chunk);
        return found == chunks_.end() ? nullptr : &found->second;
    }

    const PoolEdgeRecord* Record(GridCoord a, GridCoord b) const {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto* chunk = Find(MapGenerator::ChunkOf(a));
        if (!chunk) return nullptr;
        const auto found = chunk->records.find(MapGenerator::EdgeId(a, a.x < b.x));
        return found == chunk->records.end() ? nullptr : &found->second;
    }

    const std::vector<GridCoord>& Touched() const { return touched_; }

    // The generator needs this overlay before it generates the plan or any ring chunk.
    void Install(MapGenerator& generator) const { generator.SetPoolOverrides(overrides_); }

    void Apply(MapGenerator& generator, ChunkSnapshot& chunk) const {
        const auto* pool = Find(chunk.coord);
        if (!pool) return;
        chunk.zone = pool->zone;
        chunk.height = pool->height;
        chunk.east = pool->east;
        chunk.north = pool->north;
        chunk.west = pool->west;
        chunk.south = pool->south;
        chunk.lamp = pool->lamp;
        chunk.rooms = pool->rooms;
        chunk.roomModules = pool->roomModules;
        chunk.hasKey = false;
        chunk.keySpot = false;
        chunk.keyHost.clear();
        generator.RebuildPoolColumns(chunk);
    }

private:
    std::shared_ptr<const MapGenerator::PoolOverrides> overrides_;
    std::unordered_map<GridCoord, PoolOverlayChunk, MapGenerator::CoordHash> chunks_;
    std::vector<GridCoord> touched_;
};

inline std::shared_ptr<const PoolCacheOverlay> PoolCacheOverlay::Build(const PoolRecipe& recipe,
    const PoolInitialEdges& graph, std::span<const PoolEdgeModule> library) {
    if (recipe.rooms.empty() || recipe.rooms.size() >= VoidZoneIndex) return {};
    auto overlay = std::make_shared<PoolCacheOverlay>();
    auto overrides = std::make_shared<MapGenerator::PoolOverrides>();
    constexpr auto n = MapConstants::ChunkCells;
    for (const auto coord : recipe.chunks) {
        if (!overlay->chunks_.try_emplace(coord).second) return {};
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const GridCoord near{coord.x + dx, coord.y + dy};
                if (std::find(overlay->touched_.begin(), overlay->touched_.end(), near) == overlay->touched_.end())
                    overlay->touched_.push_back(near);
            }
        }
    }

    const auto zoneId = [](int index) { return GridCoord{ZoneBase + index, ZoneBase}; };
    const auto voidSite = MapGenerator::Cell(recipe.chunks.front(), 8, 20);
    const ZoneInfo voidZone{zoneId(VoidZoneIndex), ZoneHeight::Standard, ZoneTheme::PoolLevel,
        (voidSite.x + .5f) * CellMeters, (voidSite.y + .5f) * CellMeters};
    overrides->zones.emplace(voidZone.id, voidZone);
    std::vector<edge_rule_detail::PlacedRoom> placements;
    std::vector<ZoneInfo> roomZones;
    for (std::size_t i = 0; i < recipe.rooms.size(); ++i) {
        const auto& room = recipe.rooms[i];
        const auto coord = MapGenerator::ChunkOf(room.origin);
        const auto at = overlay->chunks_.find(coord);
        if (at == overlay->chunks_.end() || graph.RoomIndex(room.origin) != static_cast<int>(i)) return {};

        const PoolEdgeModule* authored = nullptr;
        auto height = ZoneHeight::Standard;
        auto theme = ZoneTheme::Level0;
        if (room.variant != PoolRecipeTransform::Approach) {
            const auto source = std::find_if(library.begin(), library.end(), [&](const auto& entry) {
                return entry.module.id == room.sourceId;
            });
            if (source == library.end() || source->module.width != room.width || source->module.depth != room.depth ||
                source->terrain.size() != static_cast<std::size_t>(room.width * room.depth) ||
                source->module.lamps.size() != source->terrain.size())
                return {};
            authored = &*source;
            auto placed = source->module;
            placed.id = room.id;
            if (room.variant == PoolRecipeTransform::DarkCopy) {
                placed.theme = ZoneTheme::PoolDark;
                placed.weight = 0.f;
                std::fill(placed.lamps.begin(), placed.lamps.end(), ModuleLamp::Off);
            } else if (room.variant == PoolRecipeTransform::ExitDryNorthEast) {
                if (room.width != 2 || room.depth != 2) return {};
                placed.lamps[3] = ModuleLamp::Steady;
            }
            height = placed.height;
            theme = placed.theme;
            auto& payload = at->second;
            const auto origin = MapGenerator::Cell(coord, 0, 0);
            payload.rooms.push_back({room.origin.x - origin.x, room.origin.y - origin.y, room.width, room.depth});
            payload.roomModules.push_back(MapGenerator::PoolModuleRef(static_cast<int>(overrides->roomModules.size())));
            payload.planRoomIndices.push_back(i);
            overrides->roomModules.push_back(std::move(placed));
        }
        placements.push_back({&room, authored});
        const ZoneInfo zone{zoneId(static_cast<int>(i)), height, theme,
            (room.origin.x + room.width * .5f) * CellMeters, (room.origin.y + room.depth * .5f) * CellMeters};
        roomZones.push_back(zone);
        overrides->zones.emplace(zone.id, zone);
    }

    for (const auto& edge : graph.ordered) {
        const auto a = MapGenerator::ChunkOf(edge.a), b = MapGenerator::ChunkOf(edge.b);
        const auto key = MapGenerator::EdgeId(edge.a, edge.a.x < edge.b.x);
        if (a != b) overrides->borders.emplace(key, edge.kind);
        if (edge.record) {
            const auto chunk = overlay->chunks_.find(a);
            if (chunk != overlay->chunks_.end()) chunk->second.records.emplace(key, *edge.record);
        }
    }
    const auto edgeOf = [&](GridCoord a, GridCoord b) {
        const auto* edge = graph.Find(a, b);
        return edge ? edge->kind : EdgeKind::Wall;
    };
    for (const auto coord : recipe.chunks) {
        auto& payload = overlay->chunks_.at(coord);
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const auto cell = MapGenerator::Cell(coord, i, j);
                const auto room = graph.RoomIndex(cell);
                if (room == PoolInitialEdges::Outside ||
                    (room >= 0 && static_cast<std::size_t>(room) >= placements.size())) return {};
                const auto& zone = room < 0 ? voidZone : roomZones[room];
                overrides->cells.emplace(cell, zone);
                const auto index = LocalIndex(i, j);
                payload.zone[index] = zone.id;
                payload.height[index] = zone.height;
                payload.east[index] = edgeOf(cell, {cell.x + 1, cell.y});
                payload.north[index] = edgeOf(cell, {cell.x, cell.y + 1});
                if (room < 0) {
                    payload.terrain[index].connector = Connector::Void;
                    payload.lamp[index] = ModuleLamp::Off;
                } else {
                    const auto& placed = placements[room];
                    payload.terrain[index] = pool_repair_detail::TerrainAt(placed, cell);
                    const auto variant = placed.placement->variant;
                    const auto u = cell.x - placed.placement->origin.x;
                    const auto v = cell.y - placed.placement->origin.y;
                    if (variant == PoolRecipeTransform::DarkCopy) payload.lamp[index] = ModuleLamp::Off;
                    else if (variant == PoolRecipeTransform::ExitDryNorthEast && u == 1 && v == 1)
                        payload.lamp[index] = ModuleLamp::Steady;
                    else if (placed.authored) payload.lamp[index] = placed.authored->module.LampAt(u, v);
                }
            }
        }
        for (int k = 0; k < n; ++k) {
            payload.west[k] = edgeOf(MapGenerator::Cell(coord, -1, k), MapGenerator::Cell(coord, 0, k));
            payload.south[k] = edgeOf(MapGenerator::Cell(coord, k, -1), MapGenerator::Cell(coord, k, 0));
        }
    }
    overlay->overrides_ = std::move(overrides);
    return overlay;
}

class PoolMapCache final {
public:
    explicit PoolMapCache(MapGenerator generator, int tier = 1, const MapCarve* carve = nullptr)
        : generator_(std::move(generator)), carve_(carve), tier_(std::max(1, tier)) {
        if (carve_) carve_->InstallBorders(generator_);
    }

    std::int32_t Seed() const { return generator_.Seed(); }
    void SetTier(int tier) { tier_ = std::max(1, tier); }
    MapGenerator& Generator() { return generator_; }
    const PoolCacheOverlay* Pool() const { return pool_.get(); }

    std::vector<GridCoord> BuiltCoords() const {
        std::vector<GridCoord> result;
        result.reserve(chunks_.size());
        for (const auto& coord : order_)
            if (coord) result.push_back(*coord);
        return result;
    }

    void Drop(GridCoord coord) {
        const auto chunk = chunks_.find(coord);
        if (chunk == chunks_.end()) return;
        const auto at = chunk->second.order;
        order_[at].reset();
        freeSlots_.push_back(at);
        chunks_.erase(chunk);
    }

    void Shift(GridCoord coord) {
        ++revisions_[coord];
        Drop(coord);
    }

    void ClearPool() {
        if (!pool_) return;
        generator_.SetPoolOverrides({});
        for (const auto coord : pool_->Touched()) Drop(coord);
        pool_.reset();
    }

    void SetPool(std::shared_ptr<const PoolCacheOverlay> overlay) {
        ClearPool();
        if (!overlay) return;
        pool_ = std::move(overlay);
        pool_->Install(generator_);
        for (const auto coord : pool_->Touched()) Drop(coord);
    }

    ZoneInfo ZoneOf(GridCoord cell) {
        const auto zone = generator_.ZoneOf(cell);
        zoneTiers_.try_emplace(zone.id, tier_);
        return zone;
    }

    int ZoneTier(GridCoord id) { return zoneTiers_.try_emplace(id, tier_).first->second; }

    const ChunkSnapshot& Get(GridCoord coord) {
        if (const auto found = chunks_.find(coord); found != chunks_.end()) return found->second.chunk;
        const int tier = chunkTiers_.try_emplace(coord, tier_).first->second;
        auto chunk = generator_.Generate(coord, revisions_[coord], tier);
        if (carve_) carve_->Apply(generator_, chunk);
        if (pool_) pool_->Apply(generator_, chunk);
        zoneTiers_.try_emplace(chunk.ownZone.id, tier);
        for (const auto zone : chunk.zone) zoneTiers_.try_emplace(zone, tier);
        const auto at = freeSlots_.empty() ? order_.size() : freeSlots_.back();
        if (freeSlots_.empty()) order_.emplace_back(coord);
        else {
            freeSlots_.pop_back();
            order_[at] = coord;
        }
        return chunks_.emplace(coord, Entry{std::move(chunk), at}).first->second.chunk;
    }

    EdgeKind Edge(GridCoord a, GridCoord b) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto dx = static_cast<std::int64_t>(b.x) - a.x;
        const auto dy = static_cast<std::int64_t>(b.y) - a.y;
        if (dx + dy != 1 || dx < 0 || dy < 0) return EdgeKind::Wall;
        const auto coord = MapGenerator::ChunkOf(a);
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        const auto& chunk = Get(coord);
        const auto i = LocalIndex(a.x - origin.x, a.y - origin.y);
        return dx == 1 ? chunk.east[i] : chunk.north[i];
    }

private:
    struct Entry final {
        ChunkSnapshot chunk;
        std::size_t order;
    };

    MapGenerator generator_;
    const MapCarve* carve_;
    int tier_;
    std::shared_ptr<const PoolCacheOverlay> pool_;
    std::unordered_map<GridCoord, Entry, MapGenerator::CoordHash> chunks_;
    std::unordered_map<GridCoord, int, MapGenerator::CoordHash> revisions_, chunkTiers_, zoneTiers_;
    std::vector<std::optional<GridCoord>> order_;
    std::vector<std::size_t> freeSlots_;
};

} // namespace frontrooms::migration::pool
