#pragma once

#include "FrontRoomsRelayPlacement.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <iterator>

namespace frontrooms::migration::relay {

inline constexpr int WithdrawReach = 40, WithdrawRepickReach = 20, WithdrawSightTests = 32;
inline constexpr float WithdrawRouteMin = 15.f, WithdrawUnseenMin = 10.f * OrthogonalMetres;
inline constexpr float WithdrawPick = 2.f, WithdrawRetry = .5f, WithdrawTimeout = 20.f, WithdrawBackstop = 25.f;
inline constexpr float WithdrawSeen = 2.f, WithdrawWatched = 6.f, WithdrawWatchedMin = 21.f;

enum class WithdrawSelection { Exit, Seen, Terminal };

struct WithdrawDoor final {
    GridCoord from, to;
};

struct WithdrawRoute final {
    std::vector<GridCoord> cells;
    Point feet;
    AwayReason reason = AwayReason::ExitReached;
    std::optional<WithdrawDoor> open;
};

struct WithdrawQueries final {
    const PlacementQueries& map;
    std::function<bool(GridCoord, GridCoord)> mayOpen;
    std::function<bool(GridCoord)> excluded;
    std::function<bool(GridCoord)> reservedBoundary;
    std::function<bool(Point)> unseen;
};

inline std::optional<WithdrawRoute> PlanWithdraw(const WithdrawQueries& world, const PathField& playerField,
    GridCoord at, Point feet, Point playerFeet, const std::optional<Entry>& arrived, bool usedOpen, WithdrawSelection selection)
{
    using placement_detail::Walk;
    using placement_detail::WarningAt;
    const auto& map = world.map;
    const auto warning = [&](GridCoord cell, Point point) { return WarningAt(playerField, cell, point, playerFeet); };
    const auto pack = [](const Walk& walk, const Walk::Visit& goal, Point point, AwayReason reason,
        std::optional<WithdrawDoor> opening = std::nullopt) {
        WithdrawRoute result{{}, point, reason, opening};
        for (const auto* visit = &goal; visit->steps > 0; visit = &walk.Visits()[visit->parent])
            result.cells.push_back(visit->cell);
        std::reverse(result.cells.begin(), result.cells.end());
        return result;
    };
    const Walk open(map, at, selection == WithdrawSelection::Seen ? WithdrawRepickReach : WithdrawReach, false);

    const auto entryRoutes = [&](const Walk& walk) -> std::optional<WithdrawRoute> {
        const auto route = [&](const Entry& entry) -> std::optional<WithdrawRoute> {
            const auto* goal = walk.Find(entry.cell);
            if (!goal || goal->steps == 0) return std::nullopt;
            std::optional<WithdrawDoor> opening;
            for (auto* visit = goal; visit->steps > 0; visit = &walk.Visits()[visit->parent]) {
                const auto cell = visit->cell;
                if (warning(cell, map.center(cell)) <= WithdrawRouteMin) return std::nullopt;
                for (int y = -1; y <= 1; ++y)
                    for (int x = -1; x <= 1; ++x)
                        if ((x || y) && !map.built({cell.x + x * 4, cell.y + y * 4})) return std::nullopt;
                const auto from = walk.Visits()[visit->parent].cell;
                const auto edge = map.passage(from, cell);
                if (edge.kind != EdgeKind::Door || edge.cost < ShutOpening) continue;
                if (usedOpen || opening || !world.mayOpen(from, cell)) return std::nullopt;
                opening = WithdrawDoor{from, cell};
            }
            return pack(walk, *goal, entry.feet, AwayReason::ExitReached, opening);
        };
        if (arrived)
            if (auto result = route(*arrived)) return result;
        float best = -1.f;
        std::optional<WithdrawRoute> result;
        for (const auto& entry : map.entries) {
            if (world.excluded(entry.cell)) continue;
            const auto w = warning(entry.cell, entry.feet);
            if (w <= best) continue;
            auto candidate = route(entry);
            if (!candidate) continue;
            best = w;
            result = std::move(candidate);
        }
        return result;
    };

    if (selection == WithdrawSelection::Exit) {
        if (auto result = entryRoutes(open)) return result;
        if (!usedOpen)
            if (auto result = entryRoutes(Walk(map, at, WithdrawReach, true))) return result;
        const auto away = placement_detail::Subtract(feet, playerFeet);
        const Walk::Visit* edge = nullptr;
        float furthest = -1.f;
        for (const auto& visit : open.Visits()) {
            if (visit.steps == 0 || world.excluded(visit.cell)) continue;
            const auto p = placement_detail::Subtract(map.center(visit.cell), playerFeet);
            if (placement_detail::FlatDot(p, away) <= 0.f) continue;
            const float distance = placement_detail::FlatDot(p, p);
            if (distance <= furthest) continue;
            const auto exposed = [&](GridCoord step) {
                const auto next = placement_detail::Add(visit.cell, step);
                return !map.built(next) && !world.reservedBoundary(next);
            };
            if (!std::any_of(std::begin(placement_detail::Steps), std::end(placement_detail::Steps), exposed)) continue;
            edge = &visit;
            furthest = distance;
        }
        if (edge) return pack(open, *edge, map.center(edge->cell), AwayReason::BuildEdge);
    }

    const auto minimum = selection == WithdrawSelection::Terminal ? 0.f :
        selection == WithdrawSelection::Seen ? warning(at, feet) + OrthogonalMetres : WithdrawUnseenMin;
    struct Candidate { const Walk::Visit* visit; Point point; float rank; };
    std::vector<Candidate> candidates;
    for (const auto& visit : open.Visits()) {
        if (visit.steps < 2 || world.excluded(visit.cell)) continue;
        const auto point = map.center(visit.cell);
        if (warning(visit.cell, point) < minimum) continue;
        const auto field = playerField.At(visit.cell).metres;
        const auto offset = placement_detail::Subtract(point, playerFeet);
        const auto rank = selection == WithdrawSelection::Seen ? static_cast<float>(visit.steps) :
            -(std::isinf(field) ? 1000.f + std::sqrt(placement_detail::FlatDot(offset, offset)) : field);
        candidates.push_back({&visit, point, rank});
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.rank < b.rank;
    });
    for (std::size_t i = 0; i < candidates.size() && i < WithdrawSightTests; ++i) {
        const auto& candidate = candidates[i];
        if (!world.unseen(candidate.point)) continue;
        return pack(open, *candidate.visit, candidate.point,
            selection == WithdrawSelection::Terminal ? AwayReason::Timeout : AwayReason::ExitReached);
    }
    return std::nullopt;
}

}
