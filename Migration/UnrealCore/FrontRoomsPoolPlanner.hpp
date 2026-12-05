#pragma once

#include "FrontRoomsPoolCache.hpp"
#include "FrontRoomsPoolPlanIdentity.hpp"
#include "FrontRoomsPoolValidation.hpp"

#include <bit>
#include <limits>
#include <memory>
#include <utility>

namespace frontrooms::migration::pool {

inline constexpr std::int32_t PoolFloor = 3;
inline constexpr std::int32_t PoolBandMin = 10;
inline constexpr std::int32_t PoolBandMax = 40;

enum class PoolCandidateStatus : std::uint8_t {
    HoldsStart, BuildFailed, EntranceUnreachable, EntranceOutsideBand, Invalid, Accepted
};

struct PoolCandidateAttempt final {
    GridCoord originChunk;
    PoolCandidateStatus status = PoolCandidateStatus::BuildFailed;
    std::int32_t stepsToEntrance = -1;
    std::string reason;
    std::vector<std::string> validationErrors;
};

struct PoolPlan final {
    PoolRecipe recipe;
    PoolInitialEdges edges;
    PoolRepairResult repairs;
    std::shared_ptr<const PoolCacheOverlay> overlay;
    GridCoord originChunk, entranceOutside, entranceIn, front, exit;
    std::int32_t seed = 0, floorSeed = 0;
    std::int32_t walkToEntrance = 0, walkInsideToFront = 0, exitDistance = 0;
    std::uint32_t identity = 0;
    WalkTree insideWalk;
    std::vector<std::string> warnings;
};

struct PoolPlanSearch final {
    std::optional<PoolPlan> plan;
    std::vector<PoolCandidateAttempt> attempts;
    std::string error;
};

inline std::array<GridCoord, 8> PoolOriginCandidates(std::int32_t seed, GridCoord doorChunk) {
    constexpr int saltOrigin = 241;
    std::array<GridCoord, 8> candidates{};
    std::size_t index = 0;
    for (int y = doorChunk.y + 1; y <= doorChunk.y + 2; ++y)
        for (int x = doorChunk.x - 2; x <= doorChunk.x + 1; ++x)
            candidates[index++] = {x, y};
    std::sort(candidates.begin(), candidates.end(), [&](GridCoord a, GridCoord b) {
        const auto ha = MapHash::Hash(seed, a.x, a.y, saltOrigin), hb = MapHash::Hash(seed, b.x, b.y, saltOrigin);
        if (ha != hb) return ha < hb;
        return a.x != b.x ? a.x < b.x : a.y < b.y;
    });
    return candidates;
}

inline bool PoolBlockHoldsStart(GridCoord origin, GridCoord doorChunk, CellRect area) {
    const bool hasArea = area.w > 0 && area.h > 0;
    const auto limit = [](std::int64_t n) {
        return static_cast<std::int32_t>(std::clamp<std::int64_t>(n, std::numeric_limits<std::int32_t>::min(),
            std::numeric_limits<std::int32_t>::max()));
    };
    const auto lo = MapGenerator::ChunkOf({limit(static_cast<std::int64_t>(area.x) - 1), limit(static_cast<std::int64_t>(area.y) - 1)});
    const auto hi = MapGenerator::ChunkOf({limit(static_cast<std::int64_t>(area.x) + area.w),
        limit(static_cast<std::int64_t>(area.y) + area.h)});
    for (const auto offset : recipe_detail::ChunkSteps) {
        const GridCoord chunk{origin.x + offset.x, origin.y + offset.y};
        if (chunk == doorChunk) return true;
        if (hasArea && chunk.x >= lo.x && chunk.x <= hi.x && chunk.y >= lo.y && chunk.y <= hi.y) return true;
    }
    return false;
}

namespace pool_planner_detail {

inline constexpr std::uint64_t Key(GridCoord p) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.x)) << 32) | static_cast<std::uint32_t>(p.y);
}

using Distances = std::unordered_map<std::uint64_t, std::int32_t>;

// The Unity exterior walk does not stop on finding the target. Completing all
// depths changes which chunks remain built before the rejected/accepted plan.
template <typename Cache>
Distances WalkDistances(Cache& cache, CellRect area, GridCoord door, std::optional<GridCoord> avoid,
    std::int32_t maxSteps, bool glass = false) {
    Distances result;
    if (area.Contains(door.x, door.y) || (avoid && door == *avoid)) return result;
    std::vector<GridCoord> queue{door};
    result.emplace(Key(door), 0);
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const auto cell = queue[i];
        const auto distance = result.at(Key(cell));
        if (distance >= maxSteps) continue;
        for (const auto step : WalkSteps) {
            const GridCoord next{cell.x + step.x, cell.y + step.y};
            const auto key = Key(next);
            if (result.contains(key) || area.Contains(next.x, next.y) || (avoid && next == *avoid)) continue;
            const auto edge = cache.Edge(cell, next);
            if (edge == EdgeKind::Wall || (!glass && edge == EdgeKind::Window)) continue;
            result.emplace(key, distance + 1);
            queue.push_back(next);
        }
    }
    return result;
}

inline std::uint32_t Hash(const PoolPlan& plan) {
    PlanIdentity hash;
    hash.Mix(static_cast<std::uint32_t>(plan.seed));
    hash.Mix(static_cast<std::uint32_t>(plan.originChunk.x));
    hash.Mix(static_cast<std::uint32_t>(plan.originChunk.y));
    for (const auto& room : plan.recipe.rooms) {
        for (const auto ch : room.id) hash.Mix(static_cast<unsigned char>(ch));
        hash.Mix(static_cast<std::uint32_t>(room.origin.x));
        hash.Mix(static_cast<std::uint32_t>(room.origin.y));
    }
    for (const auto& edge : plan.edges.ordered)
        if (edge.kind != EdgeKind::Wall) hash.MixEdge(edge.a, edge.a.x < edge.b.x, edge.kind);
    return hash.Value();
}

inline std::string MissingModules(std::span<const PoolRecipeModule> recipes, std::span<const PoolEdgeModule> modules) {
    std::string result;
    for (const auto id : recipe_detail::ModuleIds) {
        const bool hasRecipe = std::any_of(recipes.begin(), recipes.end(), [id](const auto& m) { return m.id == id; });
        const bool hasModule = std::any_of(modules.begin(), modules.end(), [id](const auto& m) { return m.module.id == id; });
        if (hasRecipe && hasModule) continue;
        if (!result.empty()) result += ", ";
        result += id;
    }
    return result;
}

inline std::optional<PoolPlan> Build(std::int32_t seed, std::int32_t floorSeed, GridCoord originChunk,
    std::span<const PoolRecipeModule> recipes, std::span<const PoolEdgeModule> modules, const PoolRecipeOptions& options) {
    auto recipe = BuildPoolRecipe(seed, originChunk, recipes, options);
    if (!recipe) return std::nullopt;
    auto edges = BuildPoolInitialEdges(*recipe, modules);
    if (!edges) return std::nullopt;
    auto repairs = RepairPoolEdges(*recipe, modules, *edges);
    if (!repairs) return std::nullopt;
    auto overlay = PoolCacheOverlay::Build(*recipe, *edges, modules);
    if (!overlay) return std::nullopt;

    constexpr auto n = MapConstants::ChunkCells;
    const GridCoord origin{originChunk.x * n, originChunk.y * n};
    const auto cell = [&](int x, int y) { return GridCoord{origin.x + x, origin.y + y}; };
    PoolPlan plan;
    plan.recipe = std::move(*recipe);
    plan.edges = std::move(*edges);
    plan.repairs = std::move(*repairs);
    plan.overlay = std::move(overlay);
    plan.originChunk = originChunk;
    plan.entranceOutside = cell(1, -1);
    plan.entranceIn = cell(1, 0);
    plan.front = cell(14, 27);
    plan.exit = cell(14, 28);
    plan.seed = seed;
    plan.floorSeed = floorSeed;
    plan.identity = Hash(plan);
    return plan;
}

inline void Accept(PoolPlan& plan, std::int32_t steps, std::span<const PoolEdgeModule> modules, std::vector<std::string> warnings) {
    using pool_validation_detail::ResolveRooms;
    using pool_repair_detail::TerrainAt;
    const auto rooms = ResolveRooms(plan.recipe, modules);
    plan.insideWalk = WalkTree::Search(plan.entranceIn, [&](GridCoord a, GridCoord b) {
        const auto ra = plan.edges.RoomIndex(a), rb = plan.edges.RoomIndex(b);
        if (ra < 0 || rb < 0) return false;
        const auto* edge = plan.edges.Find(a, b);
        return edge && CanStep(TerrainAt(rooms[ra], a), TerrainAt(rooms[rb], b), edge->kind, {b.x - a.x, b.y - a.y});
    });
    const auto inside = plan.insideWalk.PathTo(plan.front);
    plan.walkToEntrance = steps;
    plan.walkInsideToFront = inside ? static_cast<std::int32_t>(inside->size() - 1) : 0;
    plan.exitDistance = steps + 1 + plan.walkInsideToFront + 1;
    plan.warnings = std::move(warnings);
}

} // namespace pool_planner_detail

// FrontRoomsPoolPlanner.Plan. The accepted overlay remains in the cache; a
// rejected overlay must be cleared before the next candidate is considered.
template <typename Cache>
PoolPlanSearch PlanPoolRoute(Cache& cache, std::span<const PoolRecipeModule> recipes, std::span<const PoolEdgeModule> modules,
    CellRect startArea, GridCoord door, std::int32_t floorSeed, const PoolRecipeOptions& options = {}) {
    using namespace pool_planner_detail;
    PoolPlanSearch result;
    if (const auto missing = MissingModules(recipes, modules); !missing.empty()) {
        result.error = "pool modules missing: " + missing;
        return result;
    }
    cache.ClearPool();
    const auto seed = cache.Seed();
    const auto doorChunk = MapGenerator::ChunkOf(door);

    for (const auto origin : PoolOriginCandidates(seed, doorChunk)) {
        PoolCandidateAttempt attempt;
        attempt.originChunk = origin;
        if (PoolBlockHoldsStart(origin, doorChunk, startArea)) {
            attempt.status = PoolCandidateStatus::HoldsStart;
            attempt.reason = "holds the start door or area";
            result.attempts.push_back(std::move(attempt));
            continue;
        }

        const auto before = cache.BuiltCoords();
        auto candidate = Build(seed, floorSeed, origin, recipes, modules, options);
        if (!candidate) {
            attempt.reason = "pool rooms or overlay could not be built";
            result.attempts.push_back(std::move(attempt));
            continue;
        }

        cache.SetPool(candidate->overlay);
        const auto distances = WalkDistances(cache, startArea, door, candidate->exit, PoolBandMax);
        const auto found = distances.find(Key(candidate->entranceOutside));
        const auto steps = found == distances.end() ? -1 : found->second;
        attempt.stepsToEntrance = steps;
        if (steps < PoolBandMin || steps > PoolBandMax) {
            cache.ClearPool();
            attempt.status = steps < 0 ? PoolCandidateStatus::EntranceUnreachable : PoolCandidateStatus::EntranceOutsideBand;
            attempt.reason = steps < 0 ? "entrance not reached within " + std::to_string(PoolBandMax) + " cells"
                : "entrance " + std::to_string(steps) + " cells from the door";
            result.attempts.push_back(std::move(attempt));
            continue;
        }

        auto validation = ValidatePoolPlan(candidate->recipe, candidate->edges, modules, candidate->entranceIn,
            candidate->front, candidate->exit, [&](GridCoord a, GridCoord b) { return cache.Edge(a, b); });
        if (!validation.errors.empty()) {
            cache.ClearPool();
            attempt.status = PoolCandidateStatus::Invalid;
            attempt.reason = std::to_string(validation.errors.size()) + " check(s) failed, first: " + validation.errors.front();
            attempt.validationErrors = std::move(validation.errors);
            result.attempts.push_back(std::move(attempt));
            continue;
        }

        for (const auto coord : before) cache.Drop(coord);
        Accept(*candidate, steps, modules, std::move(validation.warnings));
        attempt.status = PoolCandidateStatus::Accepted;
        result.attempts.push_back(std::move(attempt));
        result.plan = std::move(candidate);
        return result;
    }

    cache.ClearPool();
    result.error = "no block fits:";
    for (const auto& attempt : result.attempts)
        result.error += " chunk " + pool_validation_detail::CellName(attempt.originChunk) + ": " + attempt.reason + ";";
    return result;
}

struct PoolSceneSeedAttempt final {
    std::int32_t seed = 0;
    std::vector<PoolCandidateAttempt> variantA, variantB;
};

struct PoolSceneSeedSearch final {
    std::optional<std::pair<PoolPlan, PoolPlan>> variants;
    std::vector<PoolSceneSeedAttempt> attempts;
    std::string error;
};

// Scene 4 checks a fresh tier-three cache for each of A then B, reusing that
// seed only when both are accepted. A failed A must not probe B.
template <typename MakeCache>
PoolSceneSeedSearch FindScene4PoolSeed(MakeCache&& makeCache, std::span<const PoolRecipeModule> recipes,
    std::span<const PoolEdgeModule> modules, std::int32_t requestedSeed, CellRect startArea = {4, 4, 1, 1},
    GridCoord door = {4, 5}) {
    constexpr std::uint32_t seedTries = 24;
    PoolSceneSeedSearch result;
    std::string lastError;
    for (std::uint32_t k = 0; k < seedTries; ++k) {
        const auto seed = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(requestedSeed) + k);
        auto cacheA = makeCache(seed, PoolFloor);
        auto a = PlanPoolRoute(cacheA, recipes, modules, startArea, door, seed, PoolRecipeOptions::Variant(0));
        auto& record = result.attempts.emplace_back();
        record.seed = seed;
        record.variantA = std::move(a.attempts);
        if (!a.plan) {
            lastError = std::move(a.error);
            continue;
        }

        auto cacheB = makeCache(seed, PoolFloor);
        auto b = PlanPoolRoute(cacheB, recipes, modules, startArea, door, seed, PoolRecipeOptions::Variant(1));
        record.variantB = std::move(b.attempts);
        if (!b.plan) {
            lastError = std::move(b.error);
            continue;
        }

        result.variants.emplace(std::move(*a.plan), std::move(*b.plan));
        return result;
    }
    result.error = "no pool route in " + std::to_string(seedTries) + " seeds from " +
        std::to_string(requestedSeed) + ": " + lastError;
    return result;
}

} // namespace frontrooms::migration::pool
