#pragma once

#include "FrontRoomsWayfinding.hpp"

namespace frontrooms::migration::wayfinding {

// FrontRoomsWayfinding.BuildPressure and CalmSteps. The distance callback
// reads the Relay's acoustic field, with its own glass costs and door rules.
class PressureRoute final {
public:
    static constexpr float Cap = 45.f, NearMetres = 6.f, Slack = MapConstants::CellSizeMeters;
    static constexpr int NearCells = 2;

    PressureRoute() : cells_(Slots), remembered_(Slots), calmLeast_(Slots), calmStep_(Slots) {
        queue_.reserve(Slots);
        order_.reserve(Slots);
        heap_.reserve(Slots);
    }

    template<class RelayDistance, class Shuttable>
    void Build(const CalmRoute& calm, const Topology& map, GridCoord relay, GridCoord player,
               RelayDistance relayDistance, Shuttable shuttable) {
        if (calm_ != &calm) std::fill(calmLeast_.begin(), calmLeast_.end(), 0.f);
        if (calm_ != &calm || hysteresis_ != calm.HysteresisRevision()) {
            std::fill(remembered_.begin(), remembered_.end(), Remembered{});
            hysteresis_ = calm.HysteresisRevision();
        }
        calm_ = &calm;
        build_ = calm.BuildNumber();
        relay_ = relay;
        reachesPlayer_ = false;
        std::fill(cells_.begin(), cells_.end(), Cell{});
        std::fill(calmStep_.begin(), calmStep_.end(), false);
        queue_.clear();
        order_.clear();
        heap_.clear();

        for (int s = 0; s < Slots; ++s) {
            const auto cell = calm.CellAtSlot(s);
            if (!map.isBuilt(cell)) continue;
            cells_[s].built = true;
            cells_[s].relay = relayDistance(cell);
        }
        if (calm.InWindow(player) && cells_[CalmRoute::Slot(player)].built) {
            AddEligible(calm, map, player);
            SeedDoors(calm, map, player, shuttable);
            Run(calm, map);
            ChooseDirections(calm);
            reachesPlayer_ = cells_[CalmRoute::Slot(player)].direction >= 0;
            if (reachesPlayer_) MarkCalmSteps(calm);
        }
    }

    bool Valid(const CalmRoute& calm) const {
        return calm_ == &calm && build_ == calm.BuildNumber();
    }

    bool ReachesPlayer(const CalmRoute& calm) const {
        return Valid(calm) && reachesPlayer_;
    }

    int Direction(const CalmRoute& calm, GridCoord cell) const {
        return Valid(calm) && calm.InWindow(cell) ? cells_[CalmRoute::Slot(cell)].direction : -1;
    }

    int ChaseDirection(const CalmRoute& calm, GridCoord cell) const {
        const int pressure = ReachesPlayer(calm) ? Direction(calm, cell) : -1;
        return pressure >= 0 ? pressure : calm.At(cell).direction;
    }

    bool StepAllowed(const CalmRoute& calm, GridCoord cell, int dir) const {
        if (!ReachesPlayer(calm) || dir < 0 || !calm.InWindow(cell)) return false;
        const auto slot = CalmRoute::Slot(cell);
        return cells_[slot].direction == dir || (calm.At(cell).direction == dir && calmStep_[slot]);
    }

private:
    static constexpr float Tie = 1e-3f;

    struct Cell {
        std::array<float, 4> crossing{Infinity, Infinity, Infinity, Infinity};
        float distance = Infinity, relay = Infinity, least = 0.f, limit = 0.f;
        int direction = -1, seedDirection = -1;
        bool built = false, eligible = false, settled = false, beyond = false;
    };
    struct Remembered {
        GridCoord cell;
        int dir = -1;
    };
    struct HeapItem {
        int slot;
        float distance;
    };

    const CalmRoute* calm_ = nullptr;
    std::uint64_t build_ = 0, hysteresis_ = 0;
    GridCoord relay_;
    bool reachesPlayer_ = false;
    std::vector<Cell> cells_;
    std::vector<Remembered> remembered_;
    std::vector<float> calmLeast_;
    std::vector<bool> calmStep_;
    std::vector<int> queue_, order_;
    std::vector<HeapItem> heap_;

    int Nearness(GridCoord cell) const {
        return std::max(std::abs(cell.x - relay_.x), std::abs(cell.y - relay_.y));
    }

    float NearCost(GridCoord cell) const { return Nearness(cell) <= NearCells ? NearMetres : 0.f; }

    void AddEligible(const CalmRoute& calm, const Topology& map, GridCoord player) {
        const int source = CalmRoute::Slot(player);
        const float floor = cells_[source].relay - Slack;
        cells_[source].eligible = true;
        queue_.push_back(source);
        for (std::size_t head = 0; head < queue_.size(); ++head) {
            const GridCoord cell = calm.CellAtSlot(queue_[head]);
            for (int k = 0; k < 4; ++k) {
                const GridCoord next = Next(cell, k);
                if (!calm.InWindow(next)) continue;
                const int nextSlot = CalmRoute::Slot(next);
                auto& other = cells_[nextSlot];
                if (!other.built || other.eligible || !(other.relay >= floor) ||
                    map.crossing(cell, next).extraMetres == Infinity) continue;
                other.eligible = true;
                queue_.push_back(nextSlot);
            }
        }
    }

    template<class Shuttable>
    void SeedDoors(const CalmRoute& calm, const Topology& map, GridCoord player, Shuttable shuttable) {
        for (const int s : queue_) {
            const auto cell = calm.CellAtSlot(s);
            auto& here = cells_[s];
            if (here.relay == Infinity || Nearness(cell) < NearCells) continue;
            for (int k = 0; k < 4; ++k) {
                const auto next = Next(cell, k);
                if (next == player || !calm.InWindow(next)) continue;
                auto& other = cells_[CalmRoute::Slot(next)];
                if (!other.built || map.edge(cell, next) != EdgeKind::Door || !shuttable(cell, next) ||
                    map.crossing(cell, next).extraMetres == Infinity || !(other.relay > here.relay + Tie)) continue;
                here.seedDirection = k;
                Reach(s, 0.f, here.relay, here.relay);
                other.beyond = true;
                break;
            }
        }
    }

    void Reach(int s, float distance, float limit, float least) {
        auto& cell = cells_[s];
        if (distance > Cap || distance >= cell.distance - 1e-4f) return;
        cell.distance = distance;
        cell.limit = limit;
        cell.least = least;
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

    void Run(const CalmRoute& calm, const Topology& map) {
        while (!heap_.empty()) {
            const auto [s, distance] = Pop();
            auto& here = cells_[s];
            if (here.settled || distance > here.distance) continue;
            here.settled = true;
            order_.push_back(s);
            const auto cell = calm.CellAtSlot(s);
            const float enter = NearCost(cell);
            for (int k = 0; k < 4; ++k) {
                const auto next = Next(cell, k);
                if (!calm.InWindow(next)) continue;
                const auto nextSlot = CalmRoute::Slot(next);
                auto& other = cells_[nextSlot];
                if (!other.built) continue;
                const float cost = map.crossing(next, cell).extraMetres;
                other.crossing[(k + 2) & 3] = cost;
                if (cost == Infinity || other.settled || !other.eligible || other.beyond ||
                    !(other.relay <= here.limit) || here.least < other.relay - Slack) continue;
                const float step = Orthogonal + cost + enter;
                Reach(nextSlot, distance + step, here.limit, std::min(other.relay, here.least));
            }
        }
    }

    int BestDir(const CalmRoute& calm, int s, GridCoord cell) const {
        const auto& here = cells_[s];
        float best = Infinity;
        int bestDir = -1;
        std::array<float, 4> value{Infinity, Infinity, Infinity, Infinity};
        for (int k = 0; k < 4; ++k) {
            const auto next = Next(cell, k);
            if (!calm.InWindow(next)) continue;
            const auto& other = cells_[CalmRoute::Slot(next)];
            if (!other.settled || here.crossing[k] == Infinity || other.least < here.relay - Slack) continue;
            value[k] = other.distance + Orthogonal + here.crossing[k] + NearCost(next);
            if (value[k] < best - Tie) {
                best = value[k];
                bestDir = k;
            }
        }
        const auto& last = remembered_[s];
        return bestDir >= 0 && last.dir >= 0 && last.cell == cell && value[last.dir] <= best + Tie ? last.dir : bestDir;
    }

    void ChooseDirections(const CalmRoute& calm) {
        for (const int s : order_) {
            const auto cell = calm.CellAtSlot(s);
            auto& here = cells_[s];
            int dir = here.seedDirection;
            if (dir < 0) {
                dir = BestDir(calm, s, cell);
                if (dir < 0) {
                    here.settled = false;
                    continue;
                }
                const auto& other = cells_[CalmRoute::Slot(Next(cell, dir))];
                if (other.direction < 0 || other.least < here.relay - Slack) {
                    here.settled = false;
                    continue;
                }
                here.least = std::min(here.relay, other.least);
            }
            here.direction = dir;
            remembered_[s] = {cell, dir};
        }
    }

    void MarkCalmSteps(const CalmRoute& calm) {
        for (const int s : calm.SettledOrder()) {
            const auto at = calm.CellAtSlot(s);
            const auto route = calm.At(at);
            if (route.region == Region::None) continue;
            float least = cells_[s].relay;
            if (route.direction >= 0) {
                const auto next = Next(at, route.direction);
                if (calm.InWindow(next) && calm.At(next).region != Region::None)
                    least = std::min(least, calmLeast_[CalmRoute::Slot(next)]);
            }
            calmLeast_[s] = least;
            calmStep_[s] = least >= cells_[s].relay - Slack;
        }
    }
};

} // namespace frontrooms::migration::wayfinding
