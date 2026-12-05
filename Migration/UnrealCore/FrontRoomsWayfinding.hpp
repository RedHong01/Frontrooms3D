#pragma once

#include "FrontRoomsMapGenerator.hpp"

#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::wayfinding {

inline constexpr float Infinity = std::numeric_limits<float>::infinity();
inline constexpr float CapMetres = 150.f, Orthogonal = 3.f, Diagonal = 4.2426407f;
inline constexpr float AjarOpening = 4.f, ShutOpening = 9.f;
inline constexpr int Side = 64, Mask = Side - 1, Slots = Side * Side, MaxBuildRadius = 3;
inline constexpr std::array<GridCoord, 4> Directions{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};

struct Crossing final {
    EdgeKind edge = EdgeKind::Wall;
    float extraMetres = Infinity;
};

inline Crossing WalkingCost(EdgeKind edge, float openingCost, bool lockedAgainst) {
    if (edge == EdgeKind::Open || edge == EdgeKind::Arch) return {edge, 0.f};
    if (edge == EdgeKind::Door && (openingCost < ShutOpening || !lockedAgainst)) return {edge, openingCost};
    return {edge, Infinity};
}

struct Topology final {
    std::function<bool(GridCoord)> isBuilt, isReserved;
    std::function<EdgeKind(GridCoord, GridCoord)> edge, frontierEdge;
    std::function<Crossing(GridCoord, GridCoord)> crossing;
    std::function<const ChunkSnapshot*(GridCoord)> chunk;
};

inline GridCoord Next(GridCoord cell, int dir) {
    return {cell.x + Directions[dir].x, cell.y + Directions[dir].y};
}

// FrontRoomsWayfinding.FrontierEdgeOf uses a generated border without creating
// the unbuilt chunk. The caller still applies the ordinary player's door lock.
inline EdgeKind FrontierEdgeOf(MapGenerator& generator, const Topology& map, GridCoord built, GridCoord unbuilt) {
    if (unbuilt.x < built.x || unbuilt.y < built.y) std::swap(built, unbuilt);
    return MapGenerator::ChunkOf(built) == MapGenerator::ChunkOf(unbuilt)
        ? map.edge(built, unbuilt) : generator.BorderEdge(built, unbuilt.x > built.x);
}

inline std::vector<GridCoord> RoomSet(const Topology& map, GridCoord player) {
    std::vector<GridCoord> found;
    if (!map.isBuilt(player)) return found;
    const auto coord = MapGenerator::ChunkOf(player);
    if (const auto* chunk = map.chunk ? map.chunk(coord) : nullptr) {
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        for (auto room = chunk->rooms.rbegin(); room != chunk->rooms.rend(); ++room) {
            if (!room->Contains(player.x - origin.x, player.y - origin.y)) continue;
            for (int j = room->y; j < room->y + room->h; ++j) {
                for (int i = room->x; i < room->x + room->w; ++i) {
                    const GridCoord cell{origin.x + i, origin.y + j};
                    if (map.isBuilt(cell)) found.push_back(cell);
                }
            }
            return found;
        }
    }
    struct Visit { GridCoord cell; int depth; };
    std::array<Visit, 13> pending{}; // At most the Manhattan disk of radius two.
    pending[0] = {player, 0};
    constexpr std::array<int, 4> order{0, 2, 1, 3};
    int count = 1;
    for (int at = 0; at < count && found.size() < 9; ++at) {
        const auto [cell, depth] = pending[at];
        found.push_back(cell);
        if (depth >= 2) continue;
        for (const int dir : order) {
            const auto next = Next(cell, dir);
            if (std::any_of(pending.begin(), pending.begin() + count, [&](const Visit& visit) { return visit.cell == next; }) ||
                !map.isBuilt(next) || map.edge(cell, next) != EdgeKind::Open) continue;
            pending[count++] = {next, depth + 1};
        }
    }
    return found;
}

enum class Region : std::uint8_t { None, Target, Frontier };

struct RouteCell final {
    int direction = -1;
    Region region = Region::None;
    float field = Infinity, metres = Infinity;
    int openings = 0;
    bool frontierSeed = false;
};

class CalmRoute final {
public:
    explicit CalmRoute(float cap = CapMetres) : cap_(cap), slots_(Slots), previous_(Slots) {
        heap_.reserve(Slots * 9);
        order_.reserve(Slots * 2);
    }

    void SetExit(std::optional<GridCoord> cell) {
        if (exit_ == cell) return;
        exit_ = cell;
        dirty_ = true;
    }

    void SetStation(std::optional<GridCoord> cell, int wallDir) {
        const auto dir = cell && wallDir >= 0 && wallDir < 4 ? wallDir : -1;
        if (station_ == cell && stationDir_ == dir) return;
        station_ = cell;
        stationDir_ = dir;
        dirty_ = true;
    }

    void ClearStation() {
        station_.reset();
        stationDir_ = -1;
        keyTaken_ = false;
        dirty_ = true;
    }

    void SetStationKeyTaken(bool taken) {
        if (keyTaken_ == taken) return;
        keyTaken_ = taken;
        dirty_ = true;
    }

    void ResetHysteresis() {
        std::fill(previous_.begin(), previous_.end(), Remembered{});
        ++hysteresisRevision_;
        dirty_ = true;
    }

    void Invalidate() { dirty_ = true; }

    bool Refresh(const Topology& map, GridCoord centre, std::uint64_t revision) {
        const auto target = TargetNow();
        const bool targetBuilt = target && map.isBuilt(*target);
        const auto origin = WindowFor(centre);
        if (!dirty_ && revision == revision_ && target == target_ && targetBuilt == targetBuilt_ && origin == origin_)
            return false;
        Rebuild(map, centre, revision);
        return true;
    }

    void Rebuild(const Topology& map, GridCoord centre, std::uint64_t revision) {
        dirty_ = false;
        revision_ = revision;
        ++buildNumber_;
        target_ = TargetNow();
        targetIsStation_ = station_.has_value() && !keyTaken_;
        targetBuilt_ = target_ && map.isBuilt(*target_);
        origin_ = WindowFor(centre);
        std::fill(slots_.begin(), slots_.end(), FieldCell{});
        heap_.clear();
        order_.clear();
        for (int s = 0; s < Slots; ++s) slots_[s].built = map.isBuilt(CellAtSlot(s));
        if (!target_) return;

        if (InWindow(*target_) && slots_[Slot(*target_)].built) {
            Reach(Slot(*target_), Region::Target, 0.f, 0.f, 0.f, 0, Infinity);
            Run(map, Region::Target, Infinity);
        }

        // Target-connected cells keep the route even beyond 150 m. Only the
        // frontier's propagation through the other built cells has the cap.
        for (int s = 0; s < Slots; ++s) {
            auto& slot = slots_[s];
            if (!slot.built || slot.settled == Region::Target) continue;
            slot.eligible = true;
            const auto cell = CellAtSlot(s);
            float best = Infinity;
            for (int d = 0; d < 4; ++d) {
                const float value = FrontierRemainder(map, cell, Next(cell, d));
                if (value < best - Tie) best = value;
            }
            if (best == Infinity) continue;
            slot.frontierSeed = true;
            Reach(s, Region::Frontier, best, 0.f, best, 0, Infinity);
        }
        Run(map, Region::Frontier, cap_);

        for (int s = 0; s < Slots; ++s) {
            auto& slot = slots_[s];
            if (slot.settled == Region::None) continue;
            const auto cell = CellAtSlot(s);
            const auto dir = slot.settled == Region::Target && cell == *target_
                ? targetIsStation_ ? stationDir_ : 1
                : BestDir(map, s, cell);
            slot.direction = dir;
            if (dir >= 0) previous_[s] = {cell, dir};
        }
    }

    std::optional<GridCoord> Target() const { return target_; }
    bool TargetIsStation() const { return targetIsStation_; }
    GridCoord WindowOrigin() const { return origin_; }
    std::uint64_t BuildNumber() const { return buildNumber_; }
    std::uint64_t HysteresisRevision() const { return hysteresisRevision_; }
    const std::vector<int>& SettledOrder() const { return order_; }

    static int Slot(GridCoord cell) { return (cell.x & Mask) | ((cell.y & Mask) << 6); }

    GridCoord CellAtSlot(int slot) const {
        return {origin_.x + (((slot & Mask) - origin_.x) & Mask), origin_.y + (((slot >> 6) - origin_.y) & Mask)};
    }

    bool InWindow(GridCoord cell) const {
        return static_cast<std::uint32_t>(cell.x - origin_.x) < Side &&
            static_cast<std::uint32_t>(cell.y - origin_.y) < Side;
    }

    RouteCell At(GridCoord cell) const {
        if (!InWindow(cell)) return {};
        const auto& slot = slots_[Slot(cell)];
        if (slot.settled == Region::None) return {};
        return {slot.direction, slot.settled, slot.distance, slot.metres, slot.openings,
            slot.frontierSeed && slot.settled == Region::Frontier};
    }

    std::uint32_t Hash() const {
        std::uint32_t hash = 2166136261u;
        const auto mix = [&](std::uint32_t v) { hash = (hash ^ v) * 16777619u; };
        mix(static_cast<std::uint32_t>(origin_.x));
        mix(static_cast<std::uint32_t>(origin_.y));
        for (const auto& slot : slots_) {
            mix(static_cast<std::uint32_t>(slot.direction));
            mix(static_cast<std::uint32_t>(slot.settled));
            mix(slot.settled == Region::None ? UINT32_MAX :
                static_cast<std::uint32_t>(std::nearbyint(slot.distance * 1000.f)));
        }
        return hash;
    }

private:
    static constexpr float Tie = 1e-3f;
    static constexpr int WindowLead = 28;

    struct CachedEdge {
        float cost = Infinity;
        EdgeKind edge = EdgeKind::Wall;
        bool costKnown = false, edgeKnown = false;
    };
    struct FieldCell {
        std::array<CachedEdge, 4> edges;
        float distance = Infinity, walk = Infinity, metres = Infinity;
        int openings = 0, direction = -1;
        Region reached = Region::None, settled = Region::None;
        bool built = false, eligible = false, frontierSeed = false;
    };
    struct Remembered {
        GridCoord cell;
        int dir = -1;
    };
    struct HeapItem {
        int slot;
        float distance;
    };

    float cap_;
    std::optional<GridCoord> exit_, station_, target_;
    int stationDir_ = -1;
    bool keyTaken_ = false, targetIsStation_ = false, targetBuilt_ = false, dirty_ = true;
    std::uint64_t revision_ = 0, buildNumber_ = 0, hysteresisRevision_ = 0;
    GridCoord origin_;
    std::vector<FieldCell> slots_;
    std::vector<Remembered> previous_;
    std::vector<HeapItem> heap_;
    std::vector<int> order_;

    std::optional<GridCoord> TargetNow() const {
        if (station_ && !keyTaken_) return station_;
        if (exit_) return GridCoord{exit_->x, exit_->y - 1};
        return {};
    }

    static GridCoord WindowFor(GridCoord centre) {
        return MapGenerator::Cell(MapGenerator::ChunkOf(centre), -WindowLead, -WindowLead);
    }

    static float Straight(GridCoord a, GridCoord b) {
        const float dx = static_cast<float>(a.x - b.x), dy = static_cast<float>(a.y - b.y);
        return Orthogonal * static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
    }

    float FrontierRemainder(const Topology& map, GridCoord cell, GridCoord neighbour) const {
        if ((InWindow(neighbour) ? slots_[Slot(neighbour)].built : map.isBuilt(neighbour)) ||
            map.isReserved(neighbour))
            return Infinity;
        const auto edge = map.frontierEdge(cell, neighbour);
        return edge == EdgeKind::Wall || edge == EdgeKind::Window ? Infinity : Straight(neighbour, *target_);
    }

    // Preserve the source heap's equal-key behavior, since the chosen
    // predecessor also owns the distance and number of shut door openings.
    void Reach(int s, Region phase, float distance, float walk, float metres, int openings, float cap) {
        auto& slot = slots_[s];
        if (walk > cap || (slot.reached == phase && distance >= slot.distance - 1e-4f)) return;
        slot.reached = phase;
        slot.distance = distance;
        slot.walk = walk;
        slot.metres = metres;
        slot.openings = openings;
        auto at = heap_.size();
        heap_.push_back({s, distance});
        while (at > 0) {
            const auto parent = (at - 1) / 2;
            if (heap_[parent].distance <= distance) break;
            heap_[at] = heap_[parent];
            at = parent;
        }
        heap_[at] = {s, distance};
    }

    HeapItem Pop() {
        const auto result = heap_.front();
        const auto end = heap_.back();
        heap_.pop_back();
        if (heap_.empty()) return result;
        std::size_t at = 0;
        while (true) {
            auto child = at * 2 + 1;
            if (child >= heap_.size()) break;
            if (child + 1 < heap_.size() && heap_[child + 1].distance < heap_[child].distance) ++child;
            if (heap_[child].distance >= end.distance) break;
            heap_[at] = heap_[child];
            at = child;
        }
        heap_[at] = end;
        return result;
    }

    EdgeKind EdgeAt(const Topology& map, GridCoord cell, int dir) {
        auto& edge = slots_[Slot(cell)].edges[dir];
        if (edge.edgeKnown) return edge.edge;
        const auto neighbour = Next(cell, dir);
        const auto kind = map.edge(cell, neighbour);
        auto& reverse = slots_[Slot(neighbour)].edges[(dir + 2) & 3];
        edge.edge = reverse.edge = kind;
        edge.edgeKnown = reverse.edgeKnown = true;
        return kind;
    }

    void Run(const Topology& map, Region phase, float cap) {
        while (!heap_.empty()) {
            const auto [s, distance] = Pop();
            auto& slot = slots_[s];
            if (slot.settled == phase || distance > slot.distance) continue;
            slot.settled = phase;
            order_.push_back(s);
            const auto cell = CellAtSlot(s);
            int plain = 0;
            for (int d = 0; d < 4; ++d) {
                const auto neighbour = Next(cell, d);
                if (!InWindow(neighbour)) continue;
                const auto ns = Slot(neighbour);
                auto& other = slots_[ns];
                if (!other.built) continue;
                auto& cached = other.edges[(d + 2) & 3];
                if (!cached.costKnown) {
                    const auto crossed = map.crossing(neighbour, cell);
                    cached = {crossed.extraMetres, crossed.edge, true, true};
                    slot.edges[d].edge = crossed.edge;
                    slot.edges[d].edgeKnown = true;
                }
                if (cached.edge == EdgeKind::Open) plain |= 1 << d;
                if (cached.cost == Infinity || other.settled == phase ||
                    (phase == Region::Frontier && !other.eligible)) continue;
                const float step = Orthogonal + cached.cost;
                Reach(ns, phase, distance + step, slot.walk + step, slot.metres + Orthogonal,
                    slot.openings + (cached.cost >= AjarOpening - Tie ? 1 : 0), cap);
            }
            for (int d = 0; d < 4; ++d) {
                const int dx = d < 2 ? 1 : -1, dy = (d & 1) == 0 ? 1 : -1;
                const int east = dx > 0 ? 0 : 2, north = dy > 0 ? 1 : 3;
                if ((plain & (1 << east)) == 0 || (plain & (1 << north)) == 0) continue;
                const GridCoord corner{cell.x + dx, cell.y + dy};
                if (!InWindow(corner)) continue;
                const auto cs = Slot(corner);
                if (!slots_[cs].built || slots_[cs].settled == phase) continue;
                const auto halfX = Next(cell, east), halfY = Next(cell, north);
                if (phase == Region::Frontier &&
                    (!slots_[cs].eligible || !slots_[Slot(halfX)].eligible || !slots_[Slot(halfY)].eligible))
                    continue;
                if (EdgeAt(map, halfX, north) != EdgeKind::Open || EdgeAt(map, halfY, east) != EdgeKind::Open) continue;
                Reach(cs, phase, distance + Diagonal, slot.walk + Diagonal, slot.metres + Diagonal, slot.openings, cap);
            }
        }
    }

    float Value(const Topology& map, int s, GridCoord cell, int dir) const {
        const auto neighbour = Next(cell, dir);
        const auto& slot = slots_[s];
        if (InWindow(neighbour)) {
            const auto& other = slots_[Slot(neighbour)];
            if (other.settled == slot.settled) {
                const auto cost = slot.edges[dir];
                return cost.costKnown && cost.cost != Infinity ? other.distance + Orthogonal + cost.cost : Infinity;
            }
        }
        return slot.settled == Region::Frontier && slot.frontierSeed
            ? FrontierRemainder(map, cell, neighbour) : Infinity;
    }

    int BestDir(const Topology& map, int s, GridCoord cell) const {
        float best = Infinity;
        int bestDir = -1;
        std::array<float, 4> values{};
        for (int dir = 0; dir < 4; ++dir) {
            values[dir] = Value(map, s, cell, dir);
            if (values[dir] < best - Tie) {
                best = values[dir];
                bestDir = dir;
            }
        }
        const auto previous = previous_[s];
        if (bestDir >= 0 && previous.dir >= 0 && previous.cell == cell && values[previous.dir] <= best + Tie)
            return previous.dir;
        return bestDir;
    }
};

} // namespace frontrooms::migration::wayfinding
