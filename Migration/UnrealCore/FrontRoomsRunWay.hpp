#pragma once

#include "FrontRoomsMapGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::run_rooms
{
    // The way a floor asks of the player, in straight lines between cell centres:
    // the arrival door, the station's beacon when there is a station, and the cell before the EXIT.
    // Unity's editor keeps these formulas in double and rounds to float only at a call, its arguments and its result.
    // Two equally good corridors can hang on the last bit, so the formulas here round at the same places.
    class FloorWay
    {
    public:
        FloorWay() = default;

        FloorWay(GridCoord start, std::optional<GridCoord> station, std::optional<GridCoord> exitFront)
        {
            points_.push_back(start);
            if (station && *station != start) points_.push_back(*station);
            if (exitFront && *exitFront != points_.back()) points_.push_back(*exitFront);
        }

        bool Known() const { return points_.size() >= 2; }
        const std::vector<GridCoord>& Points() const { return points_; }

        // Cells from a point to the nearest leg; infinite with no way.
        float Distance(float x, float y) const
        {
            float best = std::numeric_limits<float>::infinity();
            for (std::size_t i = 1; i < points_.size(); ++i)
                best = std::min(best, LegDistance(x, y, points_[i - 1], points_[i]));
            return best;
        }

        float Distance(GridCoord cell) const { return Distance(static_cast<float>(cell.x), static_cast<float>(cell.y)); }

        // A corridor is on the way when its entrance lies within reach of a leg.
        // The value is the most cells it brings the player nearer to the end of such a leg.
        std::optional<float> Gain(GridCoord outside, GridCoord beyond, int reach) const
        {
            std::optional<float> best;
            for (std::size_t i = 1; i < points_.size(); ++i)
            {
                if (LegDistance(static_cast<float>(outside.x), static_cast<float>(outside.y), points_[i - 1], points_[i]) > reach) continue;
                const float gain = Length(points_[i], outside) - Length(points_[i], beyond);
                if (!best || gain > *best) best = gain;
            }
            return best;
        }

        // Lower is better: an entrance near the way first, then the most gained.
        float Score(GridCoord outside, float gain) const { return static_cast<float>(4.0 * Distance(outside) - gain); }

    private:
        static float Length(GridCoord to, GridCoord from)
        {
            const double x = to.x - from.x, y = to.y - from.y;
            return static_cast<float>(std::sqrt(x * x + y * y));
        }

        static float LegDistance(float x, float y, GridCoord a, GridCoord b)
        {
            const double dx = b.x - a.x, dy = b.y - a.y;
            const float squared = static_cast<float>(dx * dx + dy * dy);
            const float along = squared > 0.f ? static_cast<float>(((x - double(a.x)) * dx + (y - double(a.y)) * dy) / squared) : 0.f;
            const float t = std::clamp(along, 0.f, 1.f);
            // Of the two offsets Unity's compiler rounds only the second.
            const double px = a.x + t * dx - x;
            const float py = static_cast<float>(a.y + t * dy - y);
            return static_cast<float>(std::sqrt(px * px + double(py) * py));
        }

        std::vector<GridCoord> points_;
    };
}
