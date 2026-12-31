#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::relay {

/// What the walking body touches. With furniture off only walls, columns, doors and glass count.
struct SteeringProbe final {
    std::function<bool(Point feet, bool furniture)> fits;
    std::function<bool(Point from, Point to, bool furniture)> clear;
    std::function<bool(GridCoord cell)> built;
};

/// FrontRoomsMapHunter's MoveDirect, Steer and PlanDetour. It walks straight if the body fits the whole way, else round
/// the furniture, else through the furniture on a way that still keeps out of the walls. A search beside a desk ends
/// beside the desk.
class RelaySteering final {
public:
    static constexpr float NodeStep = .25f;
    static constexpr int NodesPerCell = 12;
    static constexpr float RecheckSeconds = .25f;

    void Reset() {
        detour_.clear();
        detourIndex_ = 0;
        detourShort_ = unreachable_ = ghosting_ = ghostTouched_ = false;
        leg_.reset();
        planTarget_.reset();
        straightCheck_ = 0.f;
    }

    /// Passing through furniture it found no way round.
    bool Ghosting() const { return ghosting_; }
    int Ghosts() const { return ghosts_; }
    int Detours() const { return detours_; }
    bool OnDetour() const { return detourIndex_ < detour_.size(); }
    const std::vector<Point>& Way() const { return detour_; }

    /// The cell a crossing leg sets out from. A detour may lead through a cell beside it; the leg stays the same one.
    GridCoord LegFrom(GridCoord body, GridCoord next) {
        if (leg_ && leg_->to == next && OnDetour()) return leg_->from;
        leg_ = Leg{body, next};
        return body;
    }

    /// The cell a new route sets out from: on a detour the body may stand beside the leg it is walking.
    GridCoord RouteCell(GridCoord body, std::optional<GridCoord> next) const {
        return leg_ && OnDetour() && next && *next == leg_->to && body != leg_->to ? leg_->from : body;
    }

    /// One step. True on arrival. With enter the leg only has to end inside that cell. A last point that furniture covers
    /// counts as reached once the body stands as close as it can.
    bool Move(Point& feet, Point target, float metres, float seconds, bool last, std::optional<GridCoord> enter,
        const SteeringProbe& probe) {
        target.y = feet.y;
        if (!planTarget_ || FlatSquared(target, *planTarget_) > .25f) Steer(feet, target, last, enter, probe);
        else if (detour_.empty() && (straightCheck_ -= seconds) <= 0.f) Steer(feet, target, last, enter, probe);
        bool onDetour = OnDetour();
        Point aim = onDetour ? detour_[detourIndex_] : target;
        // Doors swing and the player moves furniture: keep checking the leg it is on.
        if (onDetour && (straightCheck_ -= seconds) <= 0.f) {
            straightCheck_ = RecheckSeconds;
            bool replan = !probe.clear(feet, aim, !ghosting_);
            if (ghosting_ && !replan) {
                // Once past what it had to pass through, it walks round the rest again.
                if (!probe.fits(feet, true)) ghostTouched_ = true;
                else if (ghostTouched_) replan = true;
            }
            if (replan) {
                Steer(feet, target, last, enter, probe);
                onDetour = OnDetour();
                aim = onDetour ? detour_[detourIndex_] : target;
            }
        }
        if (unreachable_) {
            // Nothing free near a last point: stop here.
            unreachable_ = false;
            return true;
        }
        aim.y = feet.y;
        const float distance = std::sqrt(FlatSquared(feet, aim));
        if (distance <= metres) feet = aim;
        else {
            feet.x += (aim.x - feet.x) * (metres / distance);
            feet.z += (aim.z - feet.z) * (metres / distance);
        }
        if (onDetour && FlatSquared(feet, aim) < .0004f && ++detourIndex_ >= detour_.size()) {
            detour_.clear();
            detourIndex_ = 0;
            straightCheck_ = 0.f;
            if (ghosting_ && probe.fits(feet, true)) ghosting_ = false;
            // The aim itself is covered: beside it is as close as it gets.
            if (detourShort_ && (last || !enter)) return true;
        }
        return FlatSquared(feet, target) <= .0001f;
    }

private:
    struct Leg final { GridCoord from, to; };
    struct Node final { float cost = std::numeric_limits<float>::max(); int parent = -1; signed char free = 0; bool closed = false; };

    static float FlatSquared(Point a, Point b) {
        const float x = a.x - b.x, z = a.z - b.z;
        return x * x + z * z;
    }

    static GridCoord CellOf(Point p) {
        return {static_cast<int>(std::floor(p.x / MapConstants::CellSizeMeters)),
            static_cast<int>(std::floor(p.z / MapConstants::CellSizeMeters))};
    }

    void Steer(Point feet, Point target, bool last, std::optional<GridCoord> enter, const SteeringProbe& probe) {
        planTarget_ = target;
        detour_.clear();
        detourIndex_ = 0;
        detourShort_ = unreachable_ = false;
        straightCheck_ = RecheckSeconds;
        // Standing inside furniture, after passing through it or when a door swung into it, also means passing through.
        const bool inside = !probe.fits(feet, true);
        if (!inside) {
            ghosting_ = false;
            if (FlatSquared(target, feet) < .0004f || probe.clear(feet, target, true)) return;
            if (PlanDetour(feet, target, enter, true, probe)) {
                ++detours_;
                return;
            }
            if (last) {
                unreachable_ = true;
                return;
            }
            ++ghosts_;
        }
        ghosting_ = true;
        ghostTouched_ = inside;
        if (!probe.clear(feet, target, false)) PlanDetour(feet, target, enter, false, probe);
    }

    /// A* over quarter metres in the cell the body is in and the aim's (or enter), with one cell round them, pulled
    /// straight into a few legs.
    bool PlanDetour(Point feet, Point target, std::optional<GridCoord> enter, bool furniture, const SteeringProbe& probe) {
        const GridCoord from = CellOf(feet);
        GridCoord to = enter.value_or(CellOf(target));
        if (std::abs(from.x - to.x) > 1 || std::abs(from.y - to.y) > 1) to = from;
        const GridCoord low{std::min(from.x, to.x) - 1, std::min(from.y, to.y) - 1};
        const GridCoord high{std::max(from.x, to.x) + 1, std::max(from.y, to.y) + 1};
        const int cols = (high.x - low.x + 1) * NodesPerCell;
        const int rows = (high.y - low.y + 1) * NodesPerCell;
        const Point corner{low.x * MapConstants::CellSizeMeters, feet.y, low.y * MapConstants::CellSizeMeters};
        const auto At = [&](int k) {
            return Point{corner.x + (k % cols + .5f) * NodeStep, feet.y, corner.z + (k / cols + .5f) * NodeStep};
        };
        nodes_.assign(static_cast<std::size_t>(cols * rows), {});
        const auto Free = [&](int k) {
            Node& node = nodes_[k];
            if (node.free == 0) node.free = probe.built(CellOf(At(k))) && probe.fits(At(k), furniture) ? 1 : -1;
            return node.free > 0;
        };
        const auto Goal = [&](int k) { return enter ? CellOf(At(k)) == *enter : FlatSquared(At(k), target) <= .3f * .3f; };

        // Set out from the free node nearest the body.
        const int sx = std::clamp(static_cast<int>(std::floor((feet.x - corner.x) / NodeStep)), 0, cols - 1);
        const int sz = std::clamp(static_cast<int>(std::floor((feet.z - corner.z) / NodeStep)), 0, rows - 1);
        int start = -1;
        float startDistance = std::numeric_limits<float>::max();
        for (int dz = -3; dz <= 3; ++dz)
            for (int dx = -3; dx <= 3; ++dx) {
                const int x = sx + dx, z = sz + dz;
                if (x < 0 || z < 0 || x >= cols || z >= rows) continue;
                const float distance = FlatSquared(At(x + z * cols), feet);
                if (distance < startDistance && Free(x + z * cols)) {
                    start = x + z * cols;
                    startDistance = distance;
                }
            }
        if (start < 0) return false;

        struct Open final { float key; int node; };
        const auto Later = [](Open a, Open b) { return a.key > b.key; };
        std::vector<Open> open;
        const auto Push = [&](int node, float cost) {
            open.push_back({cost + std::sqrt(FlatSquared(At(node), target)), node});
            std::push_heap(open.begin(), open.end(), Later);
        };
        nodes_[start].cost = 0.f;
        Push(start, 0.f);
        int reached = -1, best = start;
        float bestDistance = std::numeric_limits<float>::max();
        while (!open.empty()) {
            std::pop_heap(open.begin(), open.end(), Later);
            const int k = open.back().node;
            open.pop_back();
            if (nodes_[k].closed) continue;
            nodes_[k].closed = true;
            const float distance = FlatSquared(At(k), target);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = k;
            }
            if (Goal(k)) {
                reached = k;
                break;
            }
            const int x = k % cols, z = k / cols;
            for (int dz = -1; dz <= 1; ++dz)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, nz = z + dz, n = nx + nz * cols;
                    if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= cols || nz >= rows) continue;
                    if (nodes_[n].closed || !Free(n)) continue;
                    // No cutting a corner past a blocked node.
                    if (dx != 0 && dz != 0 && (!Free(nx + z * cols) || !Free(x + nz * cols))) continue;
                    const float cost = nodes_[k].cost + (dx != 0 && dz != 0 ? NodeStep * 1.4142f : NodeStep);
                    if (cost >= nodes_[n].cost) continue;
                    nodes_[n].cost = cost;
                    nodes_[n].parent = k;
                    Push(n, cost);
                }
        }
        // A last aim that no node reaches: settle for the closest free spot.
        if (reached < 0) {
            if (enter || best == start) return false;
            reached = best;
            detourShort_ = true;
        }

        std::vector<int> path;
        for (int k = reached; k >= 0; k = nodes_[k].parent) path.push_back(k);
        std::reverse(path.begin(), path.end());
        // Pull it straight: from where it stands, on to the farthest node it can walk to. The body is off the nodes, so its
        // first leg is checked down to the first of them; from one node the next can always be walked.
        Point at = feet;
        for (int i = -1; i < static_cast<int>(path.size()) - 1;) {
            int next = -1;
            for (int j = static_cast<int>(path.size()) - 1; j > i; --j)
                if ((i >= 0 && j == i + 1) || probe.clear(at, At(path[j]), furniture)) {
                    next = j;
                    break;
                }
            if (next < 0) {
                detour_.clear();
                detourShort_ = false;
                return false;
            }
            at = At(path[next]);
            detour_.push_back(at);
            i = next;
        }
        if (!detourShort_ && !enter) {
            if (probe.clear(at, target, furniture)) detour_.push_back(target);
            else detourShort_ = true; // The aim is covered: the node beside it is as close as it gets.
        }
        return true;
    }

    std::vector<Node> nodes_;
    std::vector<Point> detour_;
    std::size_t detourIndex_ = 0;
    std::optional<Leg> leg_;
    std::optional<Point> planTarget_;
    float straightCheck_ = 0.f;
    int ghosts_ = 0;
    int detours_ = 0;
    bool detourShort_ = false;
    bool unreachable_ = false;
    bool ghosting_ = false;
    bool ghostTouched_ = false;
};

} // namespace frontrooms::migration::relay
