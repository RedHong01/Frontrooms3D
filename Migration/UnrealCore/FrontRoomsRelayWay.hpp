#pragma once

#include "FrontRoomsRelayAcoustics.hpp"

#include <optional>

namespace frontrooms::migration::relay {

// How far every cell is from the Relay by its own way, through cells and doors. What it does to the place round it (the
// lamps, the black and white squares, the wall arrows) is read from this one distance.
class RelayWay final {
public:
    // Lamps die within Core, fail within Near and begin to flicker within Alert.
    static constexpr float Core = 7.5f, Near = 15.f, Alert = 27.f;
    // How far ahead of a walking Relay the distance leans, and how much farther than it came something must go to end.
    static constexpr float Lead = 15.f, Hysteresis = 1.5f;
    static constexpr float Cap = Alert + Hysteresis + 6.f;

    void Clear() { offset_ = nextOffset_ = Unreachable; ahead_ = false; }
    bool Found() const { return offset_ < Unreachable; }

    // Two roots, its cell and the nearest neighbour, each at its own distance from the cell's middle, so that everything
    // slides with it; and one ahead of a walking Relay, straight on, at the core's edge.
    template <class IsBuilt, class Passage>
    void Build(Point at, bool moving, Point heading, IsBuilt&& built, Passage&& passage) {
        Clear();
        const GridCoord root = CellOf(at);
        if (!built(root)) return;
        const auto open = [&](GridCoord from, GridCoord to) {
            if (!built(to)) return false;
            const EdgeKind edge = passage(from, to).kind;
            return edge != EdgeKind::Wall && edge != EdgeKind::Window;
        };
        const Point middle = Middle(root);
        offset_ = Flat(at, middle);
        own_.Build(root, {}, built, passage);
        const float dx = at.x - middle.x, dz = at.z - middle.z;
        const GridCoord next = std::abs(dx) >= std::abs(dz) ? GridCoord{root.x + (dx >= 0.f ? 1 : -1), root.y}
                                                           : GridCoord{root.x, root.y + (dz >= 0.f ? 1 : -1)};
        if (open(root, next)) {
            nextOffset_ = Flat(at, Middle(next));
            next_.Build(next, {}, built, passage);
        }
        if (!moving || heading.x * heading.x + heading.z * heading.z <= .01f) return;
        const GridCoord step = std::abs(heading.x) >= std::abs(heading.z) ? GridCoord{heading.x >= 0.f ? 1 : -1, 0}
                                                                        : GridCoord{0, heading.z >= 0.f ? 1 : -1};
        constexpr int want = static_cast<int>(Lead / OrthogonalMetres + .5f);
        GridCoord cell = root;
        int cells = 0;
        for (; cells < want; ++cells) {
            const GridCoord on{cell.x + step.x, cell.y + step.y};
            if (!open(cell, on)) break;
            cell = on;
        }
        if (cells == 0) return;
        ahead_ = true;
        aheadFull_ = cells == want;
        root_ = root;
        step_ = step;
        aheadCell_ = cell;
        aheadField_.Build(cell, {}, built, passage);
    }

    // The cell the distance leans to while it walks.
    std::optional<GridCoord> AheadCell() const { return ahead_ ? std::optional<GridCoord>(aheadCell_) : std::nullopt; }

    // Its own way to a cell, in metres. Unreachable: not within Cap, or it is not on the map.
    float Body(GridCoord cell) const {
        float best = Unreachable;
        if (offset_ < Unreachable) best = std::min(best, own_.At(cell).metres + offset_);
        if (nextOffset_ < Unreachable) best = std::min(best, next_.At(cell).metres + nextOffset_);
        return best;
    }

    // The same, leaning ahead of it while it walks. What is drawn from it takes Slide off the lean.
    float Ahead(GridCoord cell, float slide = 0.f) const {
        const float body = Body(cell);
        return ahead_ ? std::min(body, aheadField_.At(cell).metres + Core + .01f - slide) : body;
    }

    // How far the Relay, now at this point, has gone along its heading since the middle of the cell it was built in: the cell
    // ahead changes three metres at a time, this keeps pace with every step. A lean cut short by a wall does not slide.
    float Slide(Point at) const {
        if (!ahead_ || !aheadFull_) return 0.f;
        const Point middle = Middle(root_);
        return std::clamp((at.x - middle.x) * step_.x + (at.z - middle.z) * step_.y, -OrthogonalMetres / 2, OrthogonalMetres / 2);
    }

private:
    static GridCoord CellOf(Point p) {
        return {static_cast<int>(std::floor(p.x / OrthogonalMetres)), static_cast<int>(std::floor(p.z / OrthogonalMetres))};
    }
    static Point Middle(GridCoord cell) {
        return {(cell.x + .5f) * OrthogonalMetres, 0.f, (cell.y + .5f) * OrthogonalMetres};
    }
    static float Flat(Point a, Point b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

    PathField own_{Cap}, next_{Cap}, aheadField_{Cap};
    float offset_ = Unreachable, nextOffset_ = Unreachable;
    bool ahead_ = false, aheadFull_ = false;
    GridCoord aheadCell_, root_, step_;
};

} // namespace frontrooms::migration::relay
