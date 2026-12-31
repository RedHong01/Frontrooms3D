#pragma once

#include "FrontRoomsRelayWay.hpp"
#include "FrontRoomsWayCueTiming.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

// Inside the black and white round the Relay every wall arrow points one step along its way to it.
// FrontRoomsWarnLook says which squares and which way, FrontRoomsWayCueDriver.Toward turns the arrows.
namespace frontrooms::migration::way_cue {

// The black and white squares at rest: whole cells, worked out from where the Relay stood when it last moved StepMetres.
class WarnSquares final {
public:
    static constexpr float Reach = 15.6f, StepMetres = 3.f, HoldSeconds = 4.f, Cap = 30.f;

    void Clear() {
        cells_.clear();
        held_.clear();
        at_.reset();
        aheadCell_.reset();
    }

    bool Contains(GridCoord cell) const { return cells_.count(cell) != 0; }
    std::size_t Size() const { return cells_.size(); }
    template <class Visit> void ForEach(Visit&& visit) const { for (const auto cell : cells_) visit(cell); }

    // Only a step of the Relay, or a change of the map, changes them. A square stays for HoldSeconds after it was last reached.
    template <class IsBuilt, class Passage>
    void Refresh(relay::Point relay, std::optional<GridCoord> ahead, bool mapChanged, float clock, IsBuilt&& built, Passage&& passage) {
        const bool moved = !at_ || Metres(relay, *at_) > StepMetres;
        if (!moved && !mapChanged) return;
        if (moved) {
            at_ = relay;
            aheadCell_ = ahead;
            if (ahead) aheadField_.Build(*ahead, {}, built, passage);
        }
        const GridCoord root = CellOf(*at_);
        if (!built(root)) return;
        field_.Build(root, {}, built, passage);
        const float offset = Metres(*at_, Middle(root));
        const auto open = [&](GridCoord cell, GridCoord side) {
            const GridCoord next{cell.x + side.x, cell.y + side.y};
            return built(cell) && built(next) && passage(cell, next).kind == EdgeKind::Open;
        };

        Cells next;
        constexpr int ring = 7; // Reach in cells, rounded up, and one more.
        const auto take = [&](GridCoord from) {
            for (int y = -ring; y <= ring; ++y)
                for (int x = -ring; x <= ring; ++x) {
                    const GridCoord cell{from.x + x, from.y + y};
                    float metres = field_.At(cell).metres + offset;
                    if (aheadCell_) metres = std::min(metres, aheadField_.At(cell).metres + relay::RelayWay::Core);
                    if (metres < Reach) next.insert(cell);
                }
        };
        take(root);
        if (aheadCell_) take(*aheadCell_);

        // A row of them runs on to a wall it would meet within two squares, so that the edge lies on wall faces.
        Cells more;
        for (const auto cell : next)
            for (const auto side : Sides) {
                GridCoord at = cell;
                int run = 0;
                while (run <= 2 && open(at, side)) {
                    at = {at.x + side.x, at.y + side.y};
                    if (run == 0 && next.count(at)) run = 3;
                    else ++run;
                }
                if (run > 2) continue;
                for (; run > 0; --run) more.insert({cell.x + side.x * run, cell.y + side.y * run});
            }
        next.insert(more.begin(), more.end());

        // No single notch and no single spike.
        const auto openSides = [&](GridCoord cell, bool mine) {
            return std::count_if(Sides.begin(), Sides.end(), [&](GridCoord side) {
                return (!mine || next.count({cell.x + side.x, cell.y + side.y})) && open(cell, side);
            });
        };
        for (int pass = 0; pass < 3; ++pass) {
            Cells notches, spikes;
            for (const auto cell : next)
                for (const auto side : Sides) {
                    const GridCoord beside{cell.x + side.x, cell.y + side.y};
                    if (!next.count(beside) && openSides(beside, true) >= 3) notches.insert(beside);
                }
            next.insert(notches.begin(), notches.end());
            for (const auto cell : next)
                if (cell != root && openSides(cell, false) >= 3 && openSides(cell, true) <= 1) spikes.insert(cell);
            for (const auto cell : spikes) next.erase(cell);
            if (notches.empty() && spikes.empty()) break;
        }

        for (const auto cell : next) held_[cell] = clock + HoldSeconds;
        if (moved) std::erase_if(held_, [&](const auto& item) { return item.second < clock; });
        for (const auto& item : held_) next.insert(item.first);
        cells_ = std::move(next);
    }

private:
    struct Less final {
        bool operator()(GridCoord a, GridCoord b) const { return a.y != b.y ? a.y < b.y : a.x < b.x; }
    };
    using Cells = std::set<GridCoord, Less>;
    static constexpr std::array<GridCoord, 4> Sides{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

    static GridCoord CellOf(relay::Point at) {
        return {static_cast<int>(std::floor(at.x / relay::OrthogonalMetres)), static_cast<int>(std::floor(at.z / relay::OrthogonalMetres))};
    }
    static relay::Point Middle(GridCoord cell) { return {(cell.x + .5f) * relay::OrthogonalMetres, 0.f, (cell.y + .5f) * relay::OrthogonalMetres}; }
    static float Metres(relay::Point a, relay::Point b) {
        const double x = a.x - b.x, z = a.z - b.z;
        return static_cast<float>(std::sqrt(x * x + z * z));
    }

    Cells cells_;
    std::map<GridCoord, float, Less> held_;
    std::optional<relay::Point> at_;
    std::optional<GridCoord> aheadCell_;
    relay::PathField field_{Cap}, aheadField_{Cap};
};

struct TowardArrow final {
    GridCoord cell;
    int direction = -1; // +X, +Z, -X, -Z
};

// The arrows that point at the Relay now: in the squares, and wherever its way, leaning ahead of it, is within Near.
// body and ahead are RelayWay's two distances, open whether one can walk from a cell to the next, last the way a cell
// already points or -1. That way holds while it still leads down, so two equal ways never flicker.
template <class Body, class Ahead, class Open, class Last>
std::vector<TowardArrow> ChooseTowardArrows(GridCoord relay, GridCoord player, const WarnSquares& squares,
    Body&& body, Ahead&& ahead, Open&& open, Last&& last) {
    constexpr int window = wayfinding::Side / 2 - 1;
    constexpr int ring = 7; // The cell it leans to is at most five ahead, and leans two more.
    std::vector<TowardArrow> arrows;
    const auto visit = [&](GridCoord cell) {
        if (cell == relay || std::abs(cell.x - player.x) > window || std::abs(cell.y - player.y) > window) return;
        const float metres = body(cell);
        if (std::isinf(metres)) return;
        double nearest = static_cast<double>(metres) - .01f; // A double in the source too.
        int best = last(cell);
        if (best >= 0) {
            const auto next = wayfinding::Next(cell, best);
            if (body(next) >= nearest || !open(cell, next)) best = -1;
        }
        if (best < 0) {
            for (int dir = 0; dir < 4; ++dir) {
                const auto next = wayfinding::Next(cell, dir);
                const float there = body(next);
                if (there >= nearest || !open(cell, next)) continue;
                nearest = there;
                best = dir;
            }
        }
        if (best >= 0) arrows.push_back({cell, best});
    };
    for (int y = -ring; y <= ring; ++y)
        for (int x = -ring; x <= ring; ++x) {
            const GridCoord cell{relay.x + x, relay.y + y};
            if (!squares.Contains(cell) && ahead(cell) <= relay::RelayWay::Near) visit(cell);
        }
    squares.ForEach(visit);
    return arrows;
}

// The turn itself, a layer over the cue's own machine, which runs on unseen under it. An arrow never changes what it says
// at a turn: it goes back to the print first, where every picture is the same, then out again.
class TowardLayer final {
public:
    static constexpr int Message = 3;
    static constexpr float EverySeconds = .1f; // How often the arrows are chosen.
    static constexpr float OutHertz = 2.f, OutDamping = .6f, BackHertz = 1.2f, SettleTurn = .005f, SettleSpeed = .08f;

    struct Cell final {
        GridCoord cell;
        int direction = -1;
        bool told = false;
        std::uint8_t code = 0;
        float turn = 0.f, speed = 0.f; // 0 the print, 1 the whole arrow
    };

    bool Active() const { return !cells_.empty(); }
    int Size() const { return static_cast<int>(cells_.size()); }
    const Cell* Find(GridCoord cell) const {
        const auto found = cells_.find(wayfinding::CalmRoute::Slot(cell));
        return found != cells_.end() && found->second.cell == cell ? &found->second : nullptr;
    }
    template <class Visit> void ForEach(Visit&& visit) const { for (const auto& item : cells_) visit(item.second); }
    // The way a cell was last told to point, or -1.
    int DirectionOf(GridCoord cell) const {
        const auto* found = Find(cell);
        return found ? found->direction : -1;
    }

    // The arrows told now; every other cell of the layer goes back.
    void Tell(std::span<const TowardArrow> arrows, std::span<const Texel, Slots> own) {
        for (auto& [slot, cell] : cells_) cell.told = false;
        for (const auto& arrow : arrows) {
            const int slot = wayfinding::CalmRoute::Slot(arrow.cell);
            if (cells_.empty()) waited_ = 0.f;
            auto [found, isNew] = cells_.try_emplace(slot);
            Cell& cell = found->second;
            if (isNew) {
                cell.cell = arrow.cell;
                cell.code = own[slot].alpha;
                cell.turn = TurnOf(own[slot]);
            } else if (cell.cell != arrow.cell) continue; // Another cell 192 m away, still on its way back.
            cell.direction = arrow.direction;
            cell.told = true;
        }
        for (auto& [slot, cell] : cells_) if (!cell.told) cell.direction = -1;
    }

    // Every cell is the print again at once: a run's start, a new floor.
    void Drop() { cells_.clear(); }

    // plain: Reduce Motion, no overshoot. It starts once the wall shows K00, as every cue does, or has waited long enough.
    template <class IsBuilt>
    void Tick(float seconds, bool frozen, bool plain, bool wallOnK00, IsBuilt&& built, std::span<const Texel, Slots> own) {
        const float dt = std::clamp(seconds, 0.f, .1f);
        if (!wallOnK00 && waited_ < WallSettleCapSeconds && AtRest()) {
            waited_ += dt;
            return;
        }
        for (auto item = cells_.begin(); item != cells_.end();) {
            Cell& cell = item->second;
            const Texel& under = own[item->first];
            const bool told = cell.direction >= 0 && built(cell.cell);
            const auto code = told ? static_cast<std::uint8_t>(cell.direction + 4 * Message) : under.alpha;
            const bool rest = !told && under.alpha >> 2 == 0;
            const bool same = rest || cell.code == code;
            const float goal = same ? (told ? 1.f : rest ? 0.f : TurnOf(under)) : 0.f;
            if (!frozen) Spring(cell, goal, plain, dt);
            bool given = false;
            if (goal <= 0.f && std::abs(cell.turn) < SettleTurn && std::abs(cell.speed) < SettleSpeed) {
                cell.turn = cell.speed = 0.f;
                if (!same) cell.code = code; // At the print it may say another thing.
                else given = !told;
            } else given = !told && same && std::abs(goal - cell.turn) < .01f && std::abs(cell.speed) < .05f;
            item = given ? cells_.erase(item) : std::next(item);
        }
    }

    // Over the machine's own texels. The turn shows as the nearest of the cue's drawn turns, never a mix of two.
    void Paint(std::span<Texel, Slots> pixels) const {
        for (const auto& [slot, cell] : cells_) {
            const auto state = static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::floor(cell.turn * TurnStates + .5f)), 0, TurnStates));
            pixels[slot] = {state, state, 255, cell.code};
        }
    }

private:
    std::map<int, Cell> cells_; // By slot.
    float waited_ = 0.f;

    static float TurnOf(const Texel& texel) {
        return texel.alpha >> 2 == 0 ? 0.f : std::min(1.f, static_cast<float>(texel.to) / TurnStates);
    }

    bool AtRest() const {
        return std::all_of(cells_.begin(), cells_.end(), [](const auto& item) { return std::abs(item.second.turn) < SettleTurn; });
    }

    // The source computes in double and rounds as it stores.
    static void Spring(Cell& cell, float goal, bool plain, float dt) {
        const bool up = goal > cell.turn && goal > 0.f;
        const double w = static_cast<double>(6.28318548f) * (up ? OutHertz : BackHertz);
        const double damping = up && !plain ? OutDamping : 1.f;
        double left = dt;
        while (left > 0.) {
            const float h = std::min(static_cast<float>(left), 1.f / 240.f);
            left -= h;
            cell.speed = static_cast<float>(cell.speed + (w * w * (static_cast<double>(goal) - cell.turn) - 2. * damping * w * cell.speed) * h);
            cell.turn = static_cast<float>(cell.turn + cell.speed * h);
        }
    }
};

// The way the calm arrows lead from a cell: to their target, or to where it leaves the built map. Empty when they lead nowhere.
template <class IsBuilt>
std::vector<GridCoord> ArrowsWay(const wayfinding::CalmRoute& calm, GridCoord from, IsBuilt&& built) {
    constexpr std::size_t Cells = 64;
    const auto target = calm.Target();
    if (!target || !built(from)) return {};
    std::vector<GridCoord> way{from};
    for (auto cell = from; cell != *target && way.size() < Cells;) {
        const auto at = calm.At(cell);
        if (at.direction < 0) return {};
        const auto next = wayfinding::Next(cell, at.direction);
        if (at.frontierSeed && calm.At(next).region == wayfinding::Region::None) break;
        if (!built(next)) return {};
        way.push_back(cell = next);
    }
    return way;
}

} // namespace frontrooms::migration::way_cue
