#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsMapHash.hpp"
#include "FrontRoomsRoomModules.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>

namespace frontrooms::migration {

// FrontRoomsLevel0.asset values for the base generator and room library.
struct MapSettings final {
    std::int32_t seed = 20261001;
    float lowShare = .35f, standardShare = .55f, tallShare = .10f;
    float lowDoorway = .25f, standardDoorway = .30f, tallDoorway = .10f;
    float lowWall = .50f, lowArch = .20f;
    float standardWall = .82f, standardArch = .10f;
    float tallWall = .30f, tallArch = .10f;
    std::int32_t lowRooms = 2, lowRoomMin = 2, lowRoomMax = 3;
    std::int32_t standardRooms = 2, standardRoomMin = 2, standardRoomMax = 4;
    std::int32_t tallRooms = 1, tallRoomMin = 5, tallRoomMax = 7;
    float borderOpening = .15f;
    std::int32_t columnMinRoomCells = 3;
    float level0ColumnRooms = .25f, officeColumnRooms = .75f, tallColumnHalls = .7f;
    float officeShare = .30f;
    float moduleChance = .30f;
    std::int32_t moduleTier = 0;

    // Rooms that end at doorways (FrontRoomsMapRooms.hpp). Off, the map is
    // the one Unity made before c6fbf18f.
    bool doorRooms = false;
    std::int32_t roomCells = 54, roomMinCells = 8;
    float roomBridges = .7f;
    std::int32_t doorsPerPair = 2;
    float roomIdleWall = .5f;
};

// Port of FrontRoomsMapGenerator with optional authored rooms. Floor carves,
// Run! and pool overrides stay in their own layers. World cells use Unity X/Z.
// Use one generator per seed. Its caches belong to the calling thread.
class MapGenerator final {
public:
    struct CoordHash final {
        std::size_t operator()(GridCoord coord) const noexcept {
            return static_cast<uint32>(coord.x) * UINT32_C(73856093) ^
                   static_cast<uint32>(coord.y) * UINT32_C(19349663);
        }
    };

    using BorderOverrides = std::unordered_map<std::uint64_t, EdgeKind>;

    struct PoolOverrides final {
        std::unordered_map<GridCoord, ZoneInfo, CoordHash> cells, zones;
        BorderOverrides borders;
        std::vector<RoomModuleData> roomModules;
    };

    explicit MapGenerator(MapSettings settings = {}) : settings_(settings) {}
    explicit MapGenerator(std::int32_t seed) { settings_.seed = seed; }

    // The caller supplies the de-duplicated Unity profile order.
    MapGenerator(MapSettings settings, const std::vector<RoomModuleData>& moduleLibrary) : settings_(settings) {
        for (const auto& source : moduleLibrary) {
            auto module = source;
            module.Normalize();
            if (module.weight <= 0.0f) continue;

            std::array<std::optional<RoomModuleData>, 4> turns;
            turns[0] = std::move(module);
            if (turns[0]->allowRotate) {
                for (auto turn = 1; turn < 4; ++turn) turns[turn] = turns[0]->Rotated(turn);
            }
            modules_.push_back(std::move(turns));
        }
    }

    std::size_t ModuleCount() const noexcept { return modules_.size(); }

    const RoomModuleData* ModuleAt(RoomModuleRef reference) const noexcept {
        if (reference.libraryIndex < -1) {
            const auto index = static_cast<std::size_t>(-(reference.libraryIndex + 2));
            return pool_ && reference.quarterTurns == 0 && index < pool_->roomModules.size()
                ? &pool_->roomModules[index] : nullptr;
        }
        if (reference.libraryIndex < 0 || static_cast<std::size_t>(reference.libraryIndex) >= modules_.size()
            || reference.quarterTurns >= 4) {
            return nullptr;
        }
        const auto& module = modules_[reference.libraryIndex][reference.quarterTurns];
        return module ? &*module : nullptr;
    }

    const RoomModuleData* ModuleOf(const ChunkSnapshot& chunk, std::size_t room) const noexcept {
        return room < chunk.roomModules.size() ? ModuleAt(chunk.roomModules[room]) : nullptr;
    }

    std::int32_t Seed() const noexcept { return settings_.seed; }

    static constexpr GridCoord ChunkOf(GridCoord cell) noexcept {
        return {FloorDiv(cell.x), FloorDiv(cell.y)};
    }

    static constexpr GridCoord Cell(GridCoord chunk, std::int32_t x, std::int32_t y) noexcept {
        return {chunk.x * N + x, chunk.y * N + y};
    }

    ZoneInfo Zone(GridCoord siteChunk) {
        if (pool_) {
            const auto found = pool_->zones.find(siteChunk);
            if (found != pool_->zones.end()) return found->second;
        }
        if (const auto found = zones_.find(siteChunk); found != zones_.end()) {
            return found->second;
        }

        ZoneInfo zone;
        zone.id = siteChunk;
        zone.siteX = (siteChunk.x + .15f + .7f * Roll(siteChunk, MapHash::SiteX)) * MapConstants::ChunkSizeMeters;
        zone.siteZ = (siteChunk.y + .15f + .7f * Roll(siteChunk, MapHash::SiteZ)) * MapConstants::ChunkSizeMeters;
        const auto total = std::max(1e-4f, settings_.lowShare + settings_.standardShare + settings_.tallShare);
        const auto heightRoll = Roll(siteChunk, MapHash::Height) * total;
        if (heightRoll < settings_.lowShare) {
            zone.height = ZoneHeight::Low;
        } else if (heightRoll < settings_.lowShare + settings_.standardShare) {
            zone.height = ZoneHeight::Standard;
        } else {
            zone.height = ZoneHeight::Tall;
        }
        if (zone.height == ZoneHeight::Standard && Roll(siteChunk, MapHash::Theme) < settings_.officeShare) {
            zone.theme = ZoneTheme::Office;
        }
        zones_.emplace(siteChunk, zone);
        return zone;
    }

    ZoneInfo ZoneOf(GridCoord cell) {
        if (pool_) {
            const auto found = pool_->cells.find(cell);
            if (found != pool_->cells.end()) return found->second;
        }
        if (const auto found = cellZones_.find(cell); found != cellZones_.end()) {
            return Zone(found->second);
        }

        const auto chunk = ChunkOf(cell);
        const auto cx = (cell.x + .5f) * MapConstants::CellSizeMeters;
        const auto cz = (cell.y + .5f) * MapConstants::CellSizeMeters;
        auto best = std::numeric_limits<float>::max();
        auto bestId = chunk;
        for (auto dy = -2; dy <= 2; ++dy) {
            for (auto dx = -2; dx <= 2; ++dx) {
                const auto candidate = Zone({chunk.x + dx, chunk.y + dy});
                const auto distance = DistanceSquared(candidate.siteX - cx, candidate.siteZ - cz);
                if (distance < best - 1e-4f || (std::abs(distance - best) <= 1e-4f && Less(candidate.id, bestId))) {
                    best = distance;
                    bestId = candidate.id;
                }
            }
        }
        cellZones_.emplace(cell, bestId);
        return Zone(bestId);
    }

    ZoneHeight HeightOf(GridCoord cell) { return ZoneOf(cell).height; }

    bool TallExit(GridCoord zoneId, GridCoord& a, GridCoord& b) {
        auto cached = tallExits_.find(zoneId);
        if (cached == tallExits_.end()) {
            const auto exit = FindTallExit(Zone(zoneId));
            cached = tallExits_.emplace(zoneId, exit).first;
        }
        a = cached->second.a;
        b = cached->second.b;
        return cached->second.found;
    }

    bool IsTallExit(GridCoord a, GridCoord b) {
        if (pool_ && (pool_->cells.contains(a) || pool_->cells.contains(b))) return false;
        const auto heightA = HeightOf(a);
        const auto heightB = HeightOf(b);
        if (heightA == heightB || (heightA != ZoneHeight::Tall && heightB != ZoneHeight::Tall)) {
            return false;
        }
        const auto tall = heightA == ZoneHeight::Tall ? a : b;
        GridCoord from, to;
        if (!TallExit(ZoneOf(tall).id, from, to)) {
            return false;
        }
        return (from == a && to == b) || (from == b && to == a);
    }

    static constexpr std::uint64_t EdgeId(GridCoord owner, bool east) noexcept {
        const auto x = static_cast<std::uint64_t>(static_cast<std::uint32_t>(owner.x));
        const auto y = static_cast<std::uint64_t>(static_cast<std::uint32_t>(owner.y) & UINT32_C(0x7fffffff));
        return (x << 33) | (y << 1) | static_cast<std::uint64_t>(east);
    }

    // Install a value copy before generating any chunk affected by a carve.
    // Clearing it does not change zone caches or the seed's native rolls.
    void SetBorderOverrides(BorderOverrides overrides) { borderOverrides_ = std::move(overrides); }
    void SetRunBorderOverrides(BorderOverrides overrides) { runBorderOverrides_ = std::move(overrides); }

    void SetPoolOverrides(std::shared_ptr<const PoolOverrides> overrides) {
        if (pool_ || overrides) tallExits_.clear();
        pool_ = std::move(overrides);
    }

    static constexpr RoomModuleRef PoolModuleRef(std::int32_t index) noexcept {
        return {-2 - index, 0};
    }

    void RebuildPoolColumns(ChunkSnapshot& chunk) { PlaceColumns(chunk); }

    void RebuildRoomDerivedData(ChunkSnapshot& chunk) {
        PlaceColumns(chunk);
        PlaceKeySpot(chunk);
    }

    // Cell owns the east or north side. West and south look up the same edge
    // using the adjacent chunk's owning cell.
    EdgeKind BorderEdge(GridCoord cell, bool east) {
        const auto key = EdgeId(cell, east);
        if (const auto forced = borderOverrides_.find(key); forced != borderOverrides_.end()) {
            return forced->second;
        }
        if (const auto forced = runBorderOverrides_.find(key); forced != runBorderOverrides_.end())
            return forced->second;
        if (pool_) {
            const auto forced = pool_->borders.find(key);
            if (forced != pool_->borders.end()) return forced->second;
        }
        return settings_.doorRooms ? BorderRoomEdge(cell, east) : BorderRoll(cell, east);
    }

    ChunkSnapshot Generate(GridCoord coord, std::int32_t revision = 0, std::int32_t tier = 1) {
        ChunkSnapshot chunk;
        chunk.coord = coord;
        chunk.revision = revision;
        chunk.tier = std::max(1, tier);
        chunk.ownZone = Zone(coord);
        for (auto j = 0; j < N; ++j) {
            for (auto i = 0; i < N; ++i) {
                const auto zone = ZoneOf(Cell(coord, i, j));
                const auto index = LocalIndex(i, j);
                chunk.zone[index] = zone.id;
                chunk.height[index] = zone.height;
            }
        }

        std::array<bool, Count> treeEast{}, treeNorth{};
        CarveTree(Hash(coord, MapHash::Tree, revision) | 1u, treeEast, treeNorth);
        const auto roomIds = CarveRooms(chunk);
        chunk.roomModules.resize(chunk.rooms.size());
        for (auto j = 0; j < N; ++j) {
            for (auto i = 0; i < N; ++i) {
                const auto index = LocalIndex(i, j);
                const auto cell = Cell(coord, i, j);
                chunk.east[index] = i < N - 1
                    ? Resolve(cell, {cell.x + 1, cell.y}, treeEast[index],
                              SameRoom(roomIds[index], roomIds[index + 1]), Roll(cell, MapHash::EdgeEast, revision))
                    : BorderEdge(cell, true);
                chunk.north[index] = j < N - 1
                    ? Resolve(cell, {cell.x, cell.y + 1}, treeNorth[index],
                              SameRoom(roomIds[index], roomIds[index + N]), Roll(cell, MapHash::EdgeNorth, revision))
                    : BorderEdge(cell, false);
            }
        }
        for (auto k = 0; k < N; ++k) {
            chunk.west[k] = BorderEdge(Cell(coord, -1, k), true);
            chunk.south[k] = BorderEdge(Cell(coord, k, -1), false);
        }

        PlaceColumns(chunk);
        PlaceModules(chunk);
        CloseRooms(chunk);
        PlaceKey(chunk);
        PlaceKeySpot(chunk);
        return chunk;
    }

    // Direct equivalent of RoomModuleStamp.Apply. Chunk-border edges are
    // owned by the original generator even when the module reaches a border.
    bool StampModule(ChunkSnapshot& chunk, RoomModuleRef reference, std::int32_t x0, std::int32_t y0) {
        const auto* module = ModuleAt(reference);
        if (!module || x0 < 0 || y0 < 0 || x0 > N - module->width || y0 > N - module->depth) {
            return false;
        }
        const auto w = module->width, d = module->depth;
        for (auto j = y0; j < y0 + d; ++j) {
            for (auto i = x0; i < x0 + w; ++i) {
                const auto zone = ZoneOf(Cell(chunk.coord, i, j));
                if (zone.height != module->height || zone.theme != module->theme) return false;
            }
        }

        EdgeOwners owners{};
        for (std::size_t r = 0; r < chunk.rooms.size(); ++r) {
            if (ModuleOf(chunk, r)) MarkRoomEdges(owners, chunk.rooms[r]);
        }
        const auto set = [&](auto i, auto j, bool east, ModuleEdge edge, std::uint8_t owner) {
            const auto index = LocalIndex(i, j);
            (east ? chunk.east : chunk.north)[index] = module->ToEdge(edge);
            owners[(east ? 0 : Count) + index] = owner;
        };
        const auto sameHeight = [&](auto i, auto j) {
            return HeightOf(Cell(chunk.coord, i, j)) == module->height;
        };
        for (auto j = 0; j < d; ++j) {
            for (auto i = 0; i < w - 1; ++i) {
                set(x0 + i, y0 + j, true, module->innerEast[i + j * (w - 1)], Inside);
            }
        }
        for (auto j = 0; j < d - 1; ++j) {
            for (auto i = 0; i < w; ++i) {
                set(x0 + i, y0 + j, false, module->innerNorth[i + j * w], Inside);
            }
        }
        for (auto i = 0; i < w; ++i) {
            if (y0 > 0 && sameHeight(x0 + i, y0 - 1)) {
                set(x0 + i, y0 - 1, false, module->south[i], Perimeter);
            }
            if (y0 + d < N && sameHeight(x0 + i, y0 + d)) {
                set(x0 + i, y0 + d - 1, false, module->north[i], Perimeter);
            }
        }
        for (auto j = 0; j < d; ++j) {
            if (x0 > 0 && sameHeight(x0 - 1, y0 + j)) {
                set(x0 - 1, y0 + j, true, module->west[j], Perimeter);
            }
            if (x0 + w < N && sameHeight(x0 + w, y0 + j)) {
                set(x0 + w - 1, y0 + j, true, module->east[j], Perimeter);
            }
        }

        chunk.roomModules.resize(chunk.rooms.size());
        chunk.rooms.push_back({x0, y0, w, d});
        chunk.roomModules.push_back(reference);
        for (auto j = 0; j < d; ++j) {
            for (auto i = 0; i < w; ++i) {
                chunk.lamp[LocalIndex(x0 + i, y0 + j)] = module->LampAt(i, j);
            }
        }

        // Unity re-places columns before opening any wall for connectivity.
        PlaceColumns(chunk);
        Reconnect(chunk, owners);
        return true;
    }

    void PlaceKeySpot(ChunkSnapshot& chunk) {
        chunk.keySpot = false;
        chunk.keyHost.clear();
        if (!chunk.hasKey) return;

        chunk.keyCell = chunk.keySiteCell;
        const auto origin = Cell(chunk.coord, 0, 0);
        const auto x = chunk.keySiteCell.x - origin.x;
        const auto y = chunk.keySiteCell.y - origin.y;
        for (auto r = chunk.rooms.size(); r > 0; --r) {
            const auto room = chunk.rooms[r - 1];
            if (!room.Contains(x, y)) continue;
            const auto* module = ModuleOf(chunk, r - 1);
            if (!module || !chunk.RoomIntact(r - 1)) return;

            for (const auto& marker : module->markers) {
                if (marker.kind != ModuleMarkerKind::KeySpot) continue;
                constexpr auto cellSize = MapConstants::CellSizeMeters;
                constexpr auto inset = .16f * .5f + .05f; // ModuleUnits.WallHalf and clearance
                if (!(marker.x >= inset && marker.z >= inset && marker.x <= module->WidthMetres() - inset
                      && marker.z <= module->DepthMetres() - inset)) {
                    return;
                }
                const auto i = room.x + std::clamp(static_cast<std::int32_t>(std::floor(marker.x / cellSize)), 0, module->width - 1);
                const auto j = room.y + std::clamp(static_cast<std::int32_t>(std::floor(marker.z / cellSize)), 0, module->depth - 1);
                const auto cell = Cell(chunk.coord, i, j);
                if (ZoneOf(cell).id != chunk.ownZone.id) return;

                chunk.keyCell = cell;
                chunk.keySpot = true;
                chunk.keyX = room.x * cellSize + marker.x;
                chunk.keyZ = room.y * cellSize + marker.z;
                chunk.keyY = marker.y;
                chunk.keyYaw = marker.yaw;
                chunk.keyHost = marker.host;
                return;
            }
            return;
        }
    }

private:
    static constexpr auto N = MapConstants::ChunkCells;
    static constexpr auto Count = MapConstants::CellsPerChunk;
    using EdgeOwners = std::array<std::uint8_t, 2 * Count>;
    static constexpr std::uint8_t Perimeter = 1, Inside = 2;

    struct ExitEdge final {
        bool found = false;
        GridCoord a, b;
    };

    struct EdgeGrammar final {
        float doorway, wall, arch;
    };

    struct RoomSizes final {
        std::int32_t count, min, max;
    };

    // One chunk border under the room rule, as bits over its eight edges.
    struct RoomBorderPlan final {
        std::uint8_t bridge = 0, doorways = 0;
    };

    // What the two cells of a border edge are to each other: rooms that may
    // join, one Tall hall, or another height or theme.
    enum class RoomSide : std::uint8_t { Rooms, Hall, Other };

    struct RoomWork;

    MapSettings settings_;
    std::vector<std::array<std::optional<RoomModuleData>, 4>> modules_;
    std::unordered_map<GridCoord, ZoneInfo, CoordHash> zones_;
    std::unordered_map<GridCoord, GridCoord, CoordHash> cellZones_;
    std::unordered_map<GridCoord, ExitEdge, CoordHash> tallExits_;
    std::array<std::unordered_map<GridCoord, RoomBorderPlan, CoordHash>, 2> roomBorders_; // east, north
    BorderOverrides borderOverrides_, runBorderOverrides_;
    std::shared_ptr<const PoolOverrides> pool_;

    static constexpr std::int32_t FloorDiv(std::int32_t value) noexcept {
        return value / N - (value % N < 0 ? 1 : 0);
    }

    static constexpr bool Less(GridCoord a, GridCoord b) noexcept {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    }

    static constexpr bool SameRoom(std::uint8_t a, std::uint8_t b) noexcept {
        return a != 0 && a == b;
    }

    static constexpr float DistanceSquared(float x, float z) noexcept {
        return x * x + z * z;
    }

    uint32 Hash(GridCoord coord, std::int32_t salt, std::int32_t revision = 0) const noexcept {
        return MapHash::Hash(settings_.seed, coord.x, coord.y, salt, revision);
    }

    float Roll(GridCoord coord, std::int32_t salt, std::int32_t revision = 0) const noexcept {
        return MapHash::Unit(Hash(coord, salt, revision));
    }

    ExitEdge FindTallExit(ZoneInfo zone) {
        if (zone.height != ZoneHeight::Tall) {
            return {};
        }
        const GridCoord site{
            static_cast<std::int32_t>(std::floor(zone.siteX / MapConstants::CellSizeMeters)),
            static_cast<std::int32_t>(std::floor(zone.siteZ / MapConstants::CellSizeMeters))
        };
        constexpr std::array<GridCoord, 4> Neighbors{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
        for (auto ring = 0; ring <= 3 * N; ++ring) {
            for (auto dy = -ring; dy <= ring; ++dy) {
                for (auto dx = -ring; dx <= ring; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != ring) {
                        continue;
                    }
                    const GridCoord cell{site.x + dx, site.y + dy};
                    if (ZoneOf(cell).id != zone.id) {
                        continue;
                    }
                    for (const auto delta : Neighbors) {
                        const GridCoord next{cell.x + delta.x, cell.y + delta.y};
                        if (HeightOf(next) != ZoneHeight::Tall) {
                            return {true, cell, next};
                        }
                    }
                }
            }
        }
        return {};
    }

    EdgeGrammar Grammar(ZoneHeight height) const noexcept {
        switch (height) {
        case ZoneHeight::Low: return {settings_.lowDoorway, settings_.lowWall, settings_.lowArch};
        case ZoneHeight::Tall: return {settings_.tallDoorway, settings_.tallWall, settings_.tallArch};
        default: return {settings_.standardDoorway, settings_.standardWall, settings_.standardArch};
        }
    }

    EdgeKind Resolve(GridCoord a, GridCoord b, bool required, bool inRoom, float roll) {
        const auto heightA = HeightOf(a);
        const auto heightB = HeightOf(b);
        if (heightA != heightB) {
            if (IsTallExit(a, b)) {
                return EdgeKind::Arch;
            }
            const auto exit = heightA == ZoneHeight::Tall || heightB == ZoneHeight::Tall ? EdgeKind::Window : EdgeKind::Door;
            return required || roll < settings_.borderOpening ? exit : EdgeKind::Wall;
        }
        if (inRoom) {
            return EdgeKind::Open;
        }
        const auto grammar = Grammar(heightA);
        if (required) {
            return roll < grammar.doorway ? EdgeKind::Arch : EdgeKind::Open;
        }
        if (roll < grammar.wall) {
            return EdgeKind::Wall;
        }
        return roll < grammar.wall + grammar.arch ? EdgeKind::Arch : EdgeKind::Open;
    }

    // The map's own roll for a border edge. The gate is always a passage.
    EdgeKind BorderRoll(GridCoord cell, bool east) {
        const auto chunk = ChunkOf(cell);
        const auto local = east ? cell.y - chunk.y * N : cell.x - chunk.x * N;
        const auto other = east ? GridCoord{cell.x + 1, cell.y} : GridCoord{cell.x, cell.y + 1};
        return Resolve(cell, other, local == BorderGate(chunk, east), false, Roll(cell, east ? MapHash::EdgeEast : MapHash::EdgeNorth));
    }

    std::int32_t BorderGate(GridCoord chunk, bool east) const {
        return static_cast<std::int32_t>(Hash(chunk, east ? MapHash::GateEast : MapHash::GateNorth) % N);
    }

    // Defined in FrontRoomsMapRooms.hpp.
    EdgeKind BorderRoomEdge(GridCoord cell, bool east);
    RoomSide RoomSides(GridCoord cell, bool east);
    RoomBorderPlan RoomBorder(GridCoord chunk, bool east);
    std::uint8_t BridgeOf(GridCoord chunk, std::int32_t side);
    void StepOffBridges(GridCoord chunk, CellRect& room);
    void CloseRooms(ChunkSnapshot& chunk);
    static std::int32_t RoomLink(const ChunkSnapshot& chunk, std::int32_t i, std::int32_t j, std::int32_t d, EdgeKind kind, bool zoneBorder);
    static bool InOneRoom(const ChunkSnapshot& chunk, std::int32_t i, std::int32_t j, std::int32_t d);

    static constexpr std::int32_t BridgeCell(std::int32_t side, std::int32_t k) noexcept {
        return side == 1 ? LocalIndex(N - 1, k) : side == 2 ? LocalIndex(k, N - 1) : side == 3 ? LocalIndex(0, k) : LocalIndex(k, 0);
    }

    static void CarveTree(uint32 rng, std::array<bool, Count>& east, std::array<bool, Count>& north) {
        std::array<std::int32_t, Count> stack{};
        std::array<bool, Count> visited{};
        std::array<std::int32_t, 4> choices{};
        auto top = 0;
        const auto start = static_cast<std::int32_t>(MapHash::Next(rng) % Count);
        stack[top++] = start;
        visited[start] = true;
        while (top > 0) {
            const auto current = stack[top - 1];
            const auto ci = current % N, cj = current / N;
            auto count = 0;
            if (ci + 1 < N && !visited[current + 1]) choices[count++] = current + 1;
            if (ci > 0 && !visited[current - 1]) choices[count++] = current - 1;
            if (cj + 1 < N && !visited[current + N]) choices[count++] = current + N;
            if (cj > 0 && !visited[current - N]) choices[count++] = current - N;
            if (count == 0) {
                --top;
                continue;
            }
            const auto next = choices[MapHash::Next(rng) % static_cast<uint32>(count)];
            if (next == current + 1) east[current] = true;
            else if (next == current - 1) east[next] = true;
            else if (next == current + N) north[current] = true;
            else north[next] = true;
            visited[next] = true;
            stack[top++] = next;
        }
    }

    RoomSizes Rooms(ZoneHeight height) const noexcept {
        RoomSizes sizes{settings_.standardRooms, settings_.standardRoomMin, settings_.standardRoomMax};
        if (height == ZoneHeight::Low) {
            sizes = {settings_.lowRooms, settings_.lowRoomMin, settings_.lowRoomMax};
        } else if (height == ZoneHeight::Tall) {
            sizes = {settings_.tallRooms, settings_.tallRoomMin, settings_.tallRoomMax};
        }
        sizes.min = std::clamp(sizes.min, 1, N);
        sizes.max = std::clamp(sizes.max, sizes.min, N);
        return sizes;
    }

    std::array<std::uint8_t, Count> CarveRooms(ChunkSnapshot& chunk) {
        std::array<std::uint8_t, Count> roomIds{};
        const auto sizes = Rooms(chunk.ownZone.height);
        auto rng = Hash(chunk.coord, MapHash::Rooms, chunk.revision) | 1u;
        for (auto r = 1; r <= sizes.count; ++r) {
            const auto w = sizes.min + static_cast<std::int32_t>(MapHash::Next(rng) % (sizes.max - sizes.min + 1));
            const auto h = sizes.min + static_cast<std::int32_t>(MapHash::Next(rng) % (sizes.max - sizes.min + 1));
            const auto x0 = static_cast<std::int32_t>(MapHash::Next(rng) % (N - w + 1));
            const auto y0 = static_cast<std::int32_t>(MapHash::Next(rng) % (N - h + 1));
            CellRect room{x0, y0, w, h};
            StepOffBridges(chunk.coord, room);
            chunk.rooms.push_back(room);
            for (auto y = room.y; y < room.y + h; ++y) {
                for (auto x = room.x; x < room.x + w; ++x) {
                    roomIds[LocalIndex(x, y)] = static_cast<std::uint8_t>(r);
                }
            }
        }
        return roomIds;
    }

    bool Uniform(GridCoord coord, CellRect rect, ZoneInfo first) {
        for (auto y = rect.y; y < rect.y + rect.h; ++y) {
            for (auto x = rect.x; x < rect.x + rect.w; ++x) {
                const auto zone = ZoneOf(Cell(coord, x, y));
                if (zone.height != first.height || zone.theme != first.theme) {
                    return false;
                }
            }
        }
        return true;
    }

    void PlaceModules(ChunkSnapshot& chunk) {
        if (modules_.empty() || settings_.moduleChance <= 0.0f) return;

        struct Candidate { RoomModuleRef reference; float weight; };
        std::vector<Candidate> candidates;
        const auto generated = chunk.rooms.size();
        const auto tier = settings_.moduleTier + chunk.tier - 1;
        for (std::size_t r = 0; r < generated; ++r) {
            if (!chunk.RoomIntact(r) || ModuleOf(chunk, r)) continue;
            const auto room = chunk.rooms[r];
            const auto zone = ZoneOf(Cell(chunk.coord, room.x, room.y));
            if (!Uniform(chunk.coord, room, zone)) continue;
            const GridCoord salt{chunk.coord.x * 16 + static_cast<std::int32_t>(r), chunk.coord.y};
            if (Roll(salt, MapHash::Modules, chunk.revision) >= settings_.moduleChance) continue;

            candidates.clear();
            auto total = 0.0f;
            const auto fits = [room](const auto& module) {
                return module && module->width <= room.w && module->depth <= room.h;
            };
            for (std::size_t index = 0; index < modules_.size(); ++index) {
                const auto& turns = modules_[index];
                const auto& module = *turns[0];
                if (module.height != zone.height || module.theme != zone.theme || tier < module.minTier
                    || tier > module.maxTier || module.placement != ModulePlacement::Room) {
                    continue;
                }

                const auto count = std::count_if(turns.begin(), turns.end(), fits);
                if (count == 0) continue;
                const auto weight = module.weight / static_cast<float>(count);
                for (std::uint8_t turn = 0; turn < 4; ++turn) {
                    if (!fits(turns[turn])) continue;
                    candidates.push_back({{static_cast<std::int32_t>(index), turn}, weight});
                    total += weight;
                }
            }
            if (candidates.empty()) continue;

            auto pick = Roll(salt, MapHash::ModulePick, chunk.revision) * total;
            auto chosen = candidates.back().reference;
            for (const auto& candidate : candidates) {
                if (pick < candidate.weight) {
                    chosen = candidate.reference;
                    break;
                }
                pick -= candidate.weight;
            }
            const auto& module = *ModuleAt(chosen);
            const auto hash = Hash(salt, MapHash::ModuleSpot, chunk.revision);
            const auto columns = module.columns == ModuleColumns::Auto;
            const auto x = Spot(room.x, room.w, module.width, hash, columns ? (N - module.width) / 2 : -1);
            const auto y = Spot(room.y, room.h, module.depth, hash / 97u, columns ? (N - module.depth) / 2 : -1);
            if (x >= 0 && y >= 0) StampModule(chunk, chosen, x, y);
        }
    }

    static std::int32_t Spot(std::int32_t from, std::int32_t room, std::int32_t size, uint32 hash, std::int32_t phase) {
        auto lo = from, hi = from + room - size;
        const auto innerLo = std::max(lo, 1);
        const auto innerHi = std::min(hi, N - 1 - size);
        if (phase >= 0) {
            const auto inner = Pick(innerLo, innerHi, phase, hash);
            return inner >= 0 ? inner : Pick(lo, hi, phase, hash);
        }
        if (innerLo <= innerHi) {
            lo = innerLo;
            hi = innerHi;
        }
        return lo + static_cast<std::int32_t>(hash % static_cast<uint32>(hi - lo + 1));
    }

    static std::int32_t Pick(std::int32_t lo, std::int32_t hi, std::int32_t phase, uint32 hash) {
        if ((lo - phase) % 2 != 0) ++lo;
        if (lo > hi) return -1;
        return lo + 2 * static_cast<std::int32_t>(hash % static_cast<uint32>((hi - lo) / 2 + 1));
    }

    static void MarkRoomEdges(EdgeOwners& owners, CellRect room) {
        for (auto j = room.y; j < room.y + room.h; ++j) {
            for (auto i = room.x; i < room.x + room.w; ++i) {
                const auto index = LocalIndex(i, j);
                if (i < room.x + room.w - 1) owners[index] = Inside;
                else if (i < N - 1) owners[index] = Perimeter;
                if (j < room.y + room.h - 1) owners[Count + index] = Inside;
                else if (j < N - 1) owners[Count + index] = Perimeter;
                if (i == room.x && i > 0) owners[index - 1] = Perimeter;
                if (j == room.y && j > 0) owners[Count + index - N] = Perimeter;
            }
        }
    }

    void Reconnect(ChunkSnapshot& chunk, const EdgeOwners& owners) {
        std::array<std::int32_t, Count> parent{};
        const auto find = [&](auto index) {
            while (parent[index] != index) {
                parent[index] = parent[parent[index]];
                index = parent[index];
            }
            return index;
        };
        while (true) {
            for (auto i = 0; i < Count; ++i) parent[i] = i;
            for (auto j = 0; j < N; ++j) {
                for (auto i = 0; i < N; ++i) {
                    const auto index = LocalIndex(i, j);
                    if (i < N - 1 && chunk.east[index] != EdgeKind::Wall) parent[find(index)] = find(index + 1);
                    if (j < N - 1 && chunk.north[index] != EdgeKind::Wall) parent[find(index)] = find(index + N);
                }
            }

            const auto root = find(0);
            auto joined = true;
            for (auto index = 1; index < Count && joined; ++index) joined = find(index) == root;
            if (joined) return;

            auto best = -1, bestCost = std::numeric_limits<int>::max();
            for (auto j = 0; j < N; ++j) {
                for (auto i = 0; i < N; ++i) {
                    const auto index = LocalIndex(i, j);
                    if (i < N - 1 && chunk.east[index] == EdgeKind::Wall && find(index) != find(index + 1)
                        && owners[index] < bestCost) {
                        best = index;
                        bestCost = owners[index];
                    }
                    if (j < N - 1 && chunk.north[index] == EdgeKind::Wall && find(index) != find(index + N)
                        && owners[Count + index] < bestCost) {
                        best = Count + index;
                        bestCost = owners[Count + index];
                    }
                }
            }
            if (best < 0) return;

            const auto east = best < Count;
            const auto index = best % Count;
            const auto a = Cell(chunk.coord, index % N, index / N);
            const auto b = east ? GridCoord{a.x + 1, a.y} : GridCoord{a.x, a.y + 1};
            const auto ha = HeightOf(a), hb = HeightOf(b);
            const auto kind = ha == hb ? EdgeKind::Arch
                : ha == ZoneHeight::Tall || hb == ZoneHeight::Tall ? EdgeKind::Window : EdgeKind::Door;
            (east ? chunk.east : chunk.north)[index] = kind;
        }
    }

    void PlaceColumns(ChunkSnapshot& chunk) {
        chunk.pillar.fill(false);
        chunk.pillarStyle.fill(0);
        for (std::size_t r = 0; r < chunk.rooms.size(); ++r) {
            const auto rect = chunk.rooms[r];
            const auto* module = ModuleOf(chunk, r);
            if (module && module->columns == ModuleColumns::None) continue;
            if (!chunk.RoomIntact(r)) continue;

            if (module && module->columns == ModuleColumns::Custom) {
                for (const auto column : module->customColumns) {
                    if (column.x <= 0 || column.y <= 0 || column.x >= rect.w || column.y >= rect.h) continue;
                    const auto index = rect.x + column.x + (rect.y + column.y) * (N + 1);
                    chunk.pillar[index] = true;
                    chunk.pillarStyle[index] = column.large ? ChunkSnapshot::ColumnLarge : 0;
                }
                continue;
            }
            if (rect.w < settings_.columnMinRoomCells || rect.h < settings_.columnMinRoomCells) continue;

            const auto zone = ZoneOf(Cell(chunk.coord, rect.x, rect.y));
            if (zone.height == ZoneHeight::Low || !Uniform(chunk.coord, rect, zone)) {
                continue;
            }
            const auto office = zone.theme == ZoneTheme::Office;
            const auto tall = zone.height == ZoneHeight::Tall;
            const auto chance = tall ? settings_.tallColumnHalls : office ? settings_.officeColumnRooms : settings_.level0ColumnRooms;
            const GridCoord roomSalt{chunk.coord.x * 16 + static_cast<std::int32_t>(r), chunk.coord.y};
            if (Roll(roomSalt, MapHash::Columns, chunk.revision) >= chance) {
                continue;
            }

            const auto free = [&](auto i, auto j) {
                return !module
                    || (chunk.east[LocalIndex(i - 1, j)] == EdgeKind::Open
                        && chunk.east[LocalIndex(i - 1, j - 1)] == EdgeKind::Open
                        && chunk.north[LocalIndex(i - 1, j - 1)] == EdgeKind::Open
                        && chunk.north[LocalIndex(i, j - 1)] == EdgeKind::Open);
            };
            for (auto j = rect.y + 1; j < rect.y + rect.h; ++j) {
                for (auto i = rect.x + 1; i < rect.x + rect.w; ++i) {
                    const auto corner = Cell(chunk.coord, i, j);
                    if (corner.x % 2 != 0 || corner.y % 2 != 0 || !free(i, j)) continue;

                    const auto index = i + j * (N + 1);
                    auto flags = static_cast<std::uint8_t>(office || tall ? ChunkSnapshot::ColumnLarge : 0);
                    if (office && i + 2 < rect.x + rect.w && free(i + 2, j)) flags |= ChunkSnapshot::ColumnBeamEast;
                    if (office && j + 2 < rect.y + rect.h && free(i, j + 2)) flags |= ChunkSnapshot::ColumnBeamNorth;
                    chunk.pillar[index] = true;
                    chunk.pillarStyle[index] = flags;
                }
            }
        }
    }

    void PlaceKey(ChunkSnapshot& chunk) {
        const auto zone = chunk.ownZone;
        if (zone.height == ZoneHeight::Tall) {
            return;
        }
        auto best = std::numeric_limits<float>::max();
        const auto min = Cell(chunk.coord, -2 * N, -2 * N);
        const auto max = Cell(chunk.coord, 3 * N, 3 * N);
        for (auto y = min.y; y < max.y; ++y) {
            for (auto x = min.x; x < max.x; ++x) {
                const GridCoord cell{x, y};
                if (ZoneOf(cell).id != zone.id) {
                    continue;
                }
                const auto ex = (x + .5f) * MapConstants::CellSizeMeters - zone.siteX;
                const auto ez = (y + .5f) * MapConstants::CellSizeMeters - zone.siteZ;
                const auto distance = DistanceSquared(ex, ez);
                if (distance >= best) {
                    continue;
                }
                best = distance;
                chunk.keyCell = cell;
                chunk.keySiteCell = cell;
                chunk.hasKey = true;
            }
        }
    }
};

}  // namespace frontrooms::migration

#include "FrontRoomsMapRooms.hpp"
