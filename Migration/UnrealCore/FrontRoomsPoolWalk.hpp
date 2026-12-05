#pragma once

#include "FrontRoomsPoolGeometry.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace frontrooms::migration::pool {

inline constexpr std::array<GridCoord, 4> WalkSteps{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

inline bool CanStep(const CellTerrain& from, const CellTerrain& to, EdgeKind edge, GridCoord step) {
    return (std::abs(step.x) + std::abs(step.y) == 1) && Walkable(edge) &&
        to.EdgeFloor(-step.x, -step.y) - from.EdgeFloor(step.x, step.y) <= StepUpMeters + 1e-3f;
}

class WalkTree final {
public:
    template <typename CanTraverse>
    static WalkTree Search(GridCoord start, CanTraverse canTraverse) {
        WalkTree result;
        result.order_.push_back(start);
        result.previous_.emplace(Key(start), start);
        for (std::size_t index = 0; index < result.order_.size(); ++index) {
            const GridCoord from = result.order_[index];
            for (const GridCoord offset : WalkSteps) {
                const GridCoord next{from.x + offset.x, from.y + offset.y};
                if (result.Contains(next) || !canTraverse(from, next)) continue;
                result.previous_.emplace(Key(next), from);
                result.order_.push_back(next);
            }
        }
        return result;
    }

    bool Contains(GridCoord cell) const { return previous_.contains(Key(cell)); }
    const std::vector<GridCoord>& Order() const { return order_; }

    std::optional<std::vector<GridCoord>> PathTo(GridCoord goal) const {
        if (!Contains(goal)) return std::nullopt;
        std::vector<GridCoord> path;
        for (GridCoord at = goal;; at = previous_.at(Key(at))) {
            path.push_back(at);
            if (at == order_.front()) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

private:
    static constexpr std::uint64_t Key(GridCoord cell) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cell.x)) << 32) |
            static_cast<std::uint32_t>(cell.y);
    }

    std::vector<GridCoord> order_;
    std::unordered_map<std::uint64_t, GridCoord> previous_;
};

} // namespace frontrooms::migration::pool
