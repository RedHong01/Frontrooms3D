#pragma once

#include "FrontRoomsRelayAcoustics.hpp"

#include <bit>
#include <map>
#include <utility>

namespace frontrooms::migration::relay {

struct Entry final {
    GridCoord cell;
    Point feet;
};

struct PlacementQueries final {
    std::function<bool(GridCoord)> built;
    std::function<AcousticPassage(GridCoord, GridCoord)> passage;
    std::function<Point(GridCoord)> center;
    std::function<bool(GridCoord)> sanctuary;
    std::function<bool(GridCoord)> nearStation;
    std::function<bool(GridCoord)> firstSendProtected;
    std::function<bool(Point)> fitsUnseen;
    std::vector<Entry> entries;
};

struct PlacementRequest final {
    GridCoord playerCell;
    Point playerFeet;
    Point playerForward;
    GridCoord estimateCell;
    Point estimate;
    int errorCells = 0;
    bool firstSend = false;
    bool relaxed = false;
    std::optional<GridCoord> flowAnchor;
    bool useDynamicFlowRoute = false;
    bool keepRoute = false;
    std::function<bool(GridCoord)> sweepRegion;
};

struct Arrival final {
    GridCoord cell;
    Point feet;
    GridCoord goalCell;
    Point goal;
    int steps = 0;
    int stage = -1;
    int rung = 0;
    float warningMetres = Unreachable;
    std::array<int, 3> rungCandidates{};
};

namespace placement_detail {

constexpr GridCoord Steps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

inline GridCoord Add(GridCoord a, GridCoord b) { return {a.x + b.x, a.y + b.y}; }
inline Point Subtract(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline float FlatDot(Point a, Point b) { return a.x * b.x + a.z * b.z; }
inline float Length(Point p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

struct CellOrder {
    bool operator()(GridCoord a, GridCoord b) const {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    }
};

class Walk final {
public:
    struct Visit { GridCoord cell; int steps; std::size_t parent; };

    Walk(const PlacementQueries& world, GridCoord root, int reach, bool throughDoors = true) {
        Append(root, 0, 0);
        for (std::size_t cursor = 0; cursor < order_.size(); ++cursor) {
            const auto v = order_[cursor];
            if (v.steps >= reach) continue;
            for (const auto step : Steps) {
                const auto next = Add(v.cell, step);
                if (byCell_.contains(next) || !world.built(next) || world.sanctuary(next)) continue;
                const auto edge = world.passage(v.cell, next);
                if (edge.kind == EdgeKind::Wall || std::isinf(edge.cost) ||
                    (edge.kind == EdgeKind::Window && edge.cost != 0.f) ||
                    (!throughDoors && edge.kind == EdgeKind::Door && edge.cost >= 9.f)) continue;
                Append(next, v.steps + 1, cursor);
            }
        }
    }

    const std::vector<Visit>& Visits() const { return order_; }
    const Visit* Find(GridCoord cell) const {
        const auto found = byCell_.find(cell);
        return found == byCell_.end() ? nullptr : &order_[found->second];
    }

private:
    std::vector<Visit> order_;
    std::map<GridCoord, std::size_t, CellOrder> byCell_;

    void Append(GridCoord cell, int steps, std::size_t parent) {
        byCell_.emplace(cell, order_.size());
        order_.push_back({cell, steps, parent});
    }
};

inline std::size_t PickIndex(std::uint32_t& rng, std::size_t count) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng % count;
}

inline void BuildField(PathField& field, const PlacementQueries& world, GridCoord root) {
    field.Build(root, {}, world.built, world.passage);
}

inline float WarningAt(const PathField& field, GridCoord cell, Point feet, Point player) {
    return std::min(field.At(cell).metres, 3.f * Length(Subtract(feet, player)));
}

inline GridCoord SnapEstimate(const PlacementQueries& world, GridCoord cell) {
    const auto allowed = [&](GridCoord candidate) { return world.built(candidate) && !world.sanctuary(candidate); };
    if (allowed(cell)) return cell;
    for (int radius = 1; radius <= 4; ++radius) {
        int best = std::numeric_limits<int>::max();
        GridCoord result = cell;
        for (int y = -radius; y <= radius; ++y) {
            for (int x = -radius; x <= radius; ++x) {
                if (std::max(std::abs(x), std::abs(y)) != radius || x * x + y * y >= best) continue;
                const auto at = Add(cell, {x, y});
                if (!allowed(at)) continue;
                result = at;
                best = x * x + y * y;
            }
        }
        if (best != std::numeric_limits<int>::max()) return result;
    }
    return cell;
}

inline void AddEstimateError(Arrival& arrival, const PlacementQueries& world, int error, std::uint32_t& rng) {
    if (error <= 0) return;
    const Walk walk(world, arrival.goalCell, error);
    const auto& visits = walk.Visits();
    if (visits.size() <= 1) return;
    arrival.goalCell = visits[1 + PickIndex(rng, visits.size() - 1)].cell;
    arrival.goal = world.center(arrival.goalCell);
}

inline bool Inside(const PlacementQueries& world, GridCoord cell) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if ((dx || dy) && !world.built(Add(cell, {dx * 3, dy * 3}))) return false;
    return true;
}

inline bool RouteKeepsOff(const Walk& walk, const Walk::Visit& begin, const PathField& player,
                          const PlacementQueries& world, Point feet, float minWarning) {
    const auto& visits = walk.Visits();
    for (auto* at = &begin; at->steps; at = &visits[at->parent])
        if (WarningAt(player, at->cell, world.center(at->cell), feet) < minWarning - .5f) return false;
    return true;
}

inline std::vector<GridCoord> FollowField(const PathField& field, const PlacementQueries& world, GridCoord start) {
    std::vector<GridCoord> route;
    for (auto cell = start; route.size() < 64u;) {
        route.push_back(cell);
        auto next = cell;
        float best = field.At(cell).metres;
        for (const auto step : Steps) {
            const auto candidate = Add(cell, step);
            const auto distance = field.At(candidate).metres;
            const auto passage = world.passage(cell, candidate);
            if (distance < best && passage.kind != EdgeKind::Wall && !std::isinf(passage.cost)) {
                next = candidate;
                best = distance;
            }
        }
        if (next == cell) break;
        cell = next;
    }
    return route;
}

inline std::optional<Arrival> FirstSend(const PlacementQueries& world, const PlacementRequest& request,
                                       const PathField& player, std::uint32_t& rng) {
    PathField flow(PlayerFieldCap);
    if (request.flowAnchor) BuildField(flow, world, *request.flowAnchor);
    const float playerFlow = request.flowAnchor ? flow.At(request.playerCell).metres : Unreachable;
    const auto flowRoute = request.useDynamicFlowRoute && std::isfinite(playerFlow)
        ? FollowField(flow, world, request.playerCell) : std::vector<GridCoord>{};
    const auto behind = [&](Point p) { return FlatDot(Subtract(p, request.playerFeet), request.playerForward) < 0.f; };
    const Walk walk(world, request.playerCell, 20);
    std::array<std::vector<Arrival>, 3> rungs;
    const auto excluded = [&](GridCoord at) {
        if (world.nearStation(at) || world.firstSendProtected(at)) return true;
        for (int y = -2; y <= 2; ++y)
            for (int x = -2; x <= 2; ++x)
                if (world.sanctuary(Add(at, {x, y}))) return true;
        return std::any_of(flowRoute.begin(), flowRoute.end(), [&](GridCoord cell) {
            return std::abs(at.x - cell.x) <= 2 && std::abs(at.y - cell.y) <= 2;
        });
    };
    for (const auto& visit : walk.Visits()) {
        const int steps = visit.steps;
        if ((steps < 6 || (steps > 11 && steps < 14)) || excluded(visit.cell)) continue;
        const auto point = world.center(visit.cell);
        if (!world.fitsUnseen(point)) continue;
        const auto warning = WarningAt(player, visit.cell, point, request.playerFeet);
        const bool farSide = std::isfinite(playerFlow) ? flow.At(visit.cell).metres >= playerFlow + 3.f : behind(point);
        const Arrival arrival{visit.cell, point, request.estimateCell, request.estimate, steps, -1, 0, warning};
        if (steps >= 14) rungs[2].push_back(arrival);
        else if (warning <= 30.f) {
            rungs[1].push_back(arrival);
            if (steps >= 8 && steps <= 10 && farSide) rungs[0].push_back(arrival);
        }
    }
    for (std::size_t k = 0; k < rungs.size(); ++k) {
        if (rungs[k].empty()) continue;
        auto arrival = rungs[k][PickIndex(rng, rungs[k].size())];
        arrival.rung = static_cast<int>(k + 1);
        for (std::size_t i = 0; i < rungs.size(); ++i) arrival.rungCandidates[i] = static_cast<int>(rungs[i].size());
        return arrival;
    }

    // FirstSend's fourth rung uses the original Arrive priorities.
    std::vector<Arrival> entriesBehind, entriesAny, behindPlayer;
    std::optional<Arrival> nearest;
    const auto makeFallback = [&](GridCoord at, Point feet, int steps) {
        return Arrival{at, feet, request.estimateCell, request.estimate, steps, -1, 4,
                       WarningAt(player, at, feet, request.playerFeet)};
    };
    const auto fallbackExcluded = [&](GridCoord at) {
        return world.nearStation(at) || world.sanctuary(at) || (request.useDynamicFlowRoute && world.firstSendProtected(at));
    };
    for (const auto& entry : world.entries) {
        const auto* visit = walk.Find(entry.cell);
        if (!visit || visit->steps < 9 || visit->steps > 15 || fallbackExcluded(entry.cell) ||
            !world.fitsUnseen(entry.feet)) continue;
        const auto arrival = makeFallback(entry.cell, entry.feet, visit->steps);
        entriesAny.push_back(arrival);
        if (behind(entry.feet)) entriesBehind.push_back(arrival);
    }
    for (const auto& visit : walk.Visits()) {
        if (visit.steps < 9 || visit.steps > 15 || fallbackExcluded(visit.cell)) continue;
        const auto point = world.center(visit.cell);
        if (!world.fitsUnseen(point)) continue;
        const auto arrival = makeFallback(visit.cell, point, visit.steps);
        if (!nearest) nearest = arrival;
        if (behind(point)) behindPlayer.push_back(arrival);
    }
    if (!entriesBehind.empty()) return entriesBehind[PickIndex(rng, entriesBehind.size())];
    if (!behindPlayer.empty()) return behindPlayer[PickIndex(rng, behindPlayer.size())];
    if (!entriesAny.empty())
        return *std::min_element(entriesAny.begin(), entriesAny.end(), [](const auto& a, const auto& b) { return a.steps < b.steps; });
    return nearest;
}

}  // namespace placement_detail

inline std::optional<Arrival> ChooseArrival(const PlacementQueries& world, PlacementRequest request, std::uint32_t& rng) {
    using namespace placement_detail;
    const auto estimate = SnapEstimate(world, request.estimateCell);
    if (!world.built(estimate) || world.sanctuary(estimate)) return {};
    if (estimate != request.estimateCell) request.estimate = world.center(estimate);
    request.estimateCell = estimate;

    PathField player(PlayerFieldCap);
    BuildField(player, world, request.playerCell);
    if (request.firstSend) return FirstSend(world, request, player, rng);

    enum : unsigned { EntryBit = 1, Route = 2, Deep = 4, Far = 8, Behind = 16, Near = 32 };
    struct Candidate { Arrival arrival; unsigned flags; bool failed = false; };
    const Walk walk(world, estimate, 20);
    std::map<GridCoord, Point, CellOrder> entries;
    for (const auto& entry : world.entries) entries.try_emplace(entry.cell, entry.feet);
    std::vector<Candidate> candidates;
    const auto warningAtEstimate = WarningAt(player, estimate, request.estimate, request.playerFeet);
    const auto towardEstimate = Subtract(request.estimate, request.playerFeet);
    for (const auto& visit : walk.Visits()) {
        if (visit.steps < (request.relaxed ? 2 : 6) || world.nearStation(visit.cell) || world.sanctuary(visit.cell)) continue;
        if (request.sweepRegion && !request.sweepRegion(visit.cell)) continue;
        const auto entry = entries.find(visit.cell);
        const auto feet = entry == entries.end() ? world.center(visit.cell) : entry->second;
        const auto warning = WarningAt(player, visit.cell, feet, request.playerFeet);
        if (warning < (request.relaxed ? 36.f : 42.f)) continue;
        unsigned flags = 0;
        if (entry != entries.end()) flags |= EntryBit;
        if (request.sweepRegion || RouteKeepsOff(walk, visit, player, world, request.playerFeet, warningAtEstimate)) flags |= Route;
        if (Inside(world, visit.cell)) flags |= Deep;
        if (FlatDot(towardEstimate, towardEstimate) < 1e-4f ||
            FlatDot(Subtract(feet, request.estimate), towardEstimate) > 0.f) flags |= Far;
        const auto offset = Subtract(feet, request.playerFeet);
        const auto offsetSquare = FlatDot(offset, offset), headingSquare = FlatDot(request.playerForward, request.playerForward);
        if (offsetSquare < 1e-6f || headingSquare < 1e-6f ||
            FlatDot(offset, request.playerForward) < .3f * std::sqrt(offsetSquare * headingSquare)) flags |= Behind;
        if (visit.steps >= 8 && visit.steps <= 16) flags |= Near;
        candidates.push_back({{visit.cell, feet, estimate, request.estimate, visit.steps, -1, 0, warning}, flags});
    }

    auto finish = [&](Arrival arrival, int stage) {
        arrival.stage = stage;
        AddEstimateError(arrival, world, request.errorCells, rng);
        return std::optional<Arrival>{arrival};
    };
    if (request.relaxed) {
        std::stable_sort(candidates.begin(), candidates.end(), [&](const auto& a, const auto& b) {
            if (request.keepRoute && (a.flags & Route) != (b.flags & Route)) return (a.flags & Route) > (b.flags & Route);
            const int scoreA = std::popcount(a.flags), scoreB = std::popcount(b.flags);
            return scoreA != scoreB ? scoreA > scoreB : a.arrival.warningMetres > b.arrival.warningMetres;
        });
        for (const auto& item : candidates)
            if (world.fitsUnseen(item.arrival.feet)) return finish(item.arrival, 7);
    } else {
        constexpr unsigned required[] = {63, 62, 60, 56, 48, 32, 0};
        for (int stage = 0; stage < 7; ++stage) {
            const unsigned mask = required[stage] | (request.keepRoute ? Route : 0);
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < candidates.size(); ++i)
                if (!candidates[i].failed && (candidates[i].flags & mask) == mask) pool.push_back(i);
            while (!pool.empty()) {
                const auto j = PickIndex(rng, pool.size());
                auto& item = candidates[pool[j]];
                if (world.fitsUnseen(item.arrival.feet)) return finish(item.arrival, stage);
                item.failed = true;
                pool[j] = pool.back();
                pool.pop_back();
            }
        }
    }
    return {};
}

}  // namespace frontrooms::migration::relay
