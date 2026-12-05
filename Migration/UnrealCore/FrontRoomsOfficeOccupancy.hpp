#pragma once

#include "FrontRoomsRoomFurnishing.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace frontrooms::migration::office_layout_detail {

inline constexpr float Cell = .25f, MinAisle = 1.f, Aisle = 1.6f;

// Unity Rect stores an origin and a size. Keep that representation through
// the occupancy tests so the cell-boundary rounding uses the same inputs.
struct Rect {
    float x = 0.f, z = 0.f, w = 0.f, d = 0.f;
    float MaxX() const { return x + w; }
    float MaxZ() const { return z + d; }

    static Rect FromBounds(float x0, float z0, float x1, float z1) { return {x0, z0, x1 - x0, z1 - z0}; }
    static Rect From(RoomFurnishingRect r) { return FromBounds(r.minX, r.minZ, r.maxX, r.maxZ); }
    RoomFurnishingRect Bounds() const { return {x, z, MaxX(), MaxZ()}; }

    bool Overlaps(Rect r) const { return x < r.MaxX() && MaxX() > r.x && z < r.MaxZ() && MaxZ() > r.z; }
};

inline Rect Expand(Rect r, float distance) {
    return {r.x - distance, r.z - distance, r.w + 2.f * distance, r.d + 2.f * distance};
}

inline Rect Union(Rect a, Rect b) {
    return Rect::FromBounds(std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.MaxX(), b.MaxX()), std::max(a.MaxZ(), b.MaxZ()));
}

inline bool Touches(std::span<const Rect> rects, Rect candidate) {
    return std::any_of(rects.begin(), rects.end(), [candidate](auto r) { return r.Overlaps(candidate); });
}

class Occupancy final {
public:
    explicit Occupancy(Rect floor)
        : floor_(floor), width_(std::max(1, int(std::ceil(floor.w / Cell)))),
          depth_(std::max(1, int(std::ceil(floor.d / Cell)))),
          props_(width_ * depth_), reserved_(props_.size()), hard_(props_.size()), open_(props_.size(), 1),
          seen_(props_.size()), trialSeen_(props_.size()), blocked_(props_.size()), queue_(props_.size()) {}

    bool Inside(Rect footprint) const {
        constexpr float epsilon = .001f;
        return footprint.x >= floor_.x - epsilon && footprint.z >= floor_.z - epsilon &&
            footprint.MaxX() <= floor_.MaxX() + epsilon && footprint.MaxZ() <= floor_.MaxZ() + epsilon;
    }

    bool Free(Rect footprint) const { return Inside(footprint) && FreeCells(footprint, true); }

    bool FreeOfProps(Rect footprint) const { return FreeCells(footprint, false); }

    void Reserve(Rect footprint) {
        Visit(Cells(footprint), [&](int index) { reserved_[index] = true; });
    }

    void ReserveHard(Rect footprint) {
        Visit(Cells(footprint), [&](int index) { reserved_[index] = hard_[index] = true; });
    }

    bool HitsProp(Rect area, float tolerance) const {
        return std::any_of(footprints_.begin(), footprints_.end(), [&](const auto& prop) {
            const auto x = std::min(prop.MaxX(), area.MaxX()) - std::max(prop.x, area.x);
            const auto z = std::min(prop.MaxZ(), area.MaxZ()) - std::max(prop.z, area.z);
            return x > tolerance && z > tolerance;
        });
    }

    bool FreeForLate(Rect footprint) const {
        if (!Inside(footprint) || HitsProp(footprint, .005f)) return false;
        const auto x = footprint.x + .13f, z = footprint.z + .13f;
        const auto region = Rect::FromBounds(x, z, std::max(x, footprint.MaxX() - .13f),
            std::max(z, footprint.MaxZ() - .13f));
        auto cells = Cells(region);
        if (cells.maxX <= cells.minX) cells.maxX = std::min(width_, cells.minX + 1);
        if (cells.maxZ <= cells.minZ) cells.maxZ = std::min(depth_, cells.minZ + 1);
        bool free = true;
        Visit(cells, [&](int index) { free &= !hard_[index]; });
        return free;
    }

    void TakeObstacle(Rect footprint) {
        Mark(footprint, Cells(footprint));
        baseValid_ = false;
    }

    std::vector<Rect> Joined(std::span<const Rect> strips) {
        if (strips.size() < 2 || Connected(strips)) return {strips.begin(), strips.end()};
        std::vector<std::uint8_t> done(strips.size());
        std::vector<Rect> largest;
        for (std::size_t i = 0; i < strips.size(); ++i) {
            if (done[i]) continue;
            const auto stamp = ++stamp_;
            Flood(strips[i], trialSeen_, stamp, 0);
            std::vector<Rect> group;
            for (std::size_t j = 0; j < strips.size(); ++j) {
                if (j != i && (done[j] || !Reached(strips[j], trialSeen_, stamp))) continue;
                group.push_back(strips[j]);
                done[j] = true;
            }
            if (group.size() > largest.size()) largest = std::move(group);
        }
        return largest;
    }

    bool TryTake(Rect footprint, std::span<const Rect> strips) {
        const auto range = Cells(footprint);
        if (strips.size() < 2) {
            Mark(footprint, range);
            baseValid_ = false;
            return true;
        }
        EnsureBase(strips);
        const auto trialBlock = ++blockStamp_;
        bool touches = false;
        if (!range.Empty()) Visit(ExpandWalk(range), [&](int index) {
            if (!open_[index]) return;
            blocked_[index] = trialBlock;
            if (seen_[index] == baseStamp_) touches = true;
        });
        if (!touches) {
            if (!baseConnected_) return false;
            Mark(footprint, range);
            return true;
        }

        const auto trial = ++stamp_;
        Flood(strips.front(), trialSeen_, trial, trialBlock);
        if (!AllReached(strips, trialSeen_, trial)) return false;
        Mark(footprint, range);
        seen_.swap(trialSeen_);
        baseStamp_ = trial;
        baseConnected_ = true;
        return true;
    }

private:
    struct Range {
        int minX, minZ, maxX, maxZ;
        bool Empty() const { return maxX <= minX || maxZ <= minZ; }
    };

    Rect floor_;
    int width_, depth_;
    std::vector<std::uint8_t> props_, reserved_, hard_, open_;
    std::vector<Rect> footprints_;
    std::vector<std::uint32_t> seen_, trialSeen_, blocked_;
    std::vector<int> queue_;
    std::uint32_t stamp_ = 0, blockStamp_ = 0, baseStamp_ = 0;
    std::span<const Rect> baseStrips_;
    bool baseValid_ = false, baseConnected_ = false;

    Range Cells(Rect r) const {
        constexpr float epsilon = .001f;
        return {std::max(0, int(std::floor((r.x - floor_.x) / Cell + epsilon))),
            std::max(0, int(std::floor((r.z - floor_.z) / Cell + epsilon))),
            std::min(width_, int(std::ceil((r.MaxX() - floor_.x) / Cell - epsilon))),
            std::min(depth_, int(std::ceil((r.MaxZ() - floor_.z) / Cell - epsilon)))};
    }

    Range ExpandWalk(Range r) const {
        constexpr int radius = int(MinAisle * .5f / Cell);
        return {std::max(0, r.minX - radius), std::max(0, r.minZ - radius),
            std::min(width_, r.maxX + radius), std::min(depth_, r.maxZ + radius)};
    }

    template <class Fn>
    void Visit(Range r, Fn each) const {
        for (int z = r.minZ; z < r.maxZ; ++z)
            for (int x = r.minX; x < r.maxX; ++x) each(z * width_ + x);
    }

    bool FreeCells(Rect footprint, bool withReservations) const {
        bool free = true;
        Visit(Cells(footprint), [&](int index) {
            free = free && !props_[index] && (!withReservations || !reserved_[index]);
        });
        return free;
    }

    void Mark(Rect footprint, Range r) {
        footprints_.push_back(footprint);
        if (r.Empty()) return;
        Visit(r, [&](int i) { props_[i] = true; });
        Visit(ExpandWalk(r), [&](int i) { open_[i] = false; });
    }

    void Flood(Rect start, std::vector<std::uint32_t>& seen, std::uint32_t stamp, std::uint32_t trial) {
        std::size_t head = 0, tail = 0;
        const auto Push = [&](int i) {
            if (!open_[i] || seen[i] == stamp || (trial != 0 && blocked_[i] == trial)) return;
            seen[i] = stamp;
            queue_[tail++] = i;
        };
        Visit(Cells(start), Push);
        while (head < tail) {
            const auto i = queue_[head++];
            const auto x = i % width_;
            if (x + 1 < width_) Push(i + 1);
            if (x > 0) Push(i - 1);
            if (i + width_ < width_ * depth_) Push(i + width_);
            if (i >= width_) Push(i - width_);
        }
    }

    bool Reached(Rect strip, const std::vector<std::uint32_t>& seen, std::uint32_t stamp) const {
        const auto range = Cells(strip);
        if (range.Empty()) return true;
        bool reached = false;
        Visit(range, [&](int index) { reached |= seen[index] == stamp; });
        return reached;
    }

    bool AllReached(std::span<const Rect> strips, const std::vector<std::uint32_t>& seen, std::uint32_t stamp) const {
        return std::all_of(strips.begin() + 1, strips.end(), [&](auto strip) { return Reached(strip, seen, stamp); });
    }

    bool Connected(std::span<const Rect> strips) {
        const auto stamp = ++stamp_;
        Flood(strips.front(), trialSeen_, stamp, 0);
        return AllReached(strips, trialSeen_, stamp);
    }

    void EnsureBase(std::span<const Rect> strips) {
        if (baseValid_ && baseStrips_.data() == strips.data() && baseStrips_.size() == strips.size()) return;
        baseStamp_ = ++stamp_;
        Flood(strips.front(), seen_, baseStamp_, 0);
        baseConnected_ = AllReached(strips, seen_, baseStamp_);
        baseStrips_ = strips;
        baseValid_ = true;
    }
};

}  // namespace frontrooms::migration::office_layout_detail
