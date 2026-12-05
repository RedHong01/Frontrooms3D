#pragma once

#include "FrontRoomsMapCarve.hpp"

#include <functional>

namespace frontrooms::migration {

struct PlanningCoordLess final {
    bool operator()(GridCoord a, GridCoord b) const { return a.x != b.x ? a.x < b.x : a.y < b.y; }
};

using PlanningChunks = std::set<GridCoord, PlanningCoordLess>;

struct PlanningChunkRecord final {
    std::int32_t revision = 0;
    std::int32_t tier = 0;  // Zero uses the floor's entering tier.
    bool built = false, failed = false;
    std::optional<float> droppedAt;

    bool Gone(float now, float shiftAfter) const {
        return !built && !failed && (!droppedAt || now - *droppedAt >= shiftAfter);
    }
};

using PlanningChunkRecords = std::map<GridCoord, PlanningChunkRecord, PlanningCoordLess>;

struct ReplanAsk final {
    static constexpr std::int32_t BandTop = 64, MinRing = 3, StairShadowCells = 4;
    static constexpr std::array<std::int32_t, 3> Cones{1, 2, 4};
    static constexpr std::array<std::int32_t, 4> StationBandTops{20, 30, 40, 52};

    std::int32_t floorSeed = 0, count = 0;
    GridCoord from, fromChunk;
    std::int32_t ringMin = MinRing;
    std::function<bool(GridCoord)> chunkGone;
    std::int32_t sector = 0, cone = 1, bandTop = BandTop;
    PlanningChunks avoidChunks;
    std::optional<CellRect> keepAway;
    std::int32_t stationBandMin = 10, stationBandMax = 20;

    static constexpr std::int32_t DirectionSector(std::int32_t floorSeed, std::int32_t count) {
        return static_cast<std::int32_t>(MapHash::Hash(floorSeed, count, 0, 263) % 8);
    }

    static ReplanAsk For(std::int32_t seed, std::int32_t count, GridCoord from, std::int32_t buildRadius,
                         std::function<bool(GridCoord)> chunkGone = {}) {
        ReplanAsk ask;
        ask.floorSeed = seed;
        ask.count = count;
        ask.SetFrom(from);
        ask.ringMin = std::max(buildRadius + 1, MinRing);
        ask.chunkGone = std::move(chunkGone);
        ask.sector = DirectionSector(seed, count);
        return ask;
    }

    void SetFrom(GridCoord cell) {
        from = cell;
        fromChunk = MapGenerator::ChunkOf(cell);
    }

    static std::int32_t SectorOf(GridCoord from, GridCoord to) {
        const auto dx = static_cast<std::int64_t>(to.x) - from.x;
        const auto dy = static_cast<std::int64_t>(to.y) - from.y;
        const auto ax = std::abs(dx), ay = std::abs(dy);
        if (ax == 0 && ay == 0) return 0;
        if (ay * 1000 <= ax * 414) return dx > 0 ? 0 : 4;
        if (ax * 1000 <= ay * 414) return dy > 0 ? 2 : 6;
        if (dx > 0) return dy > 0 ? 1 : 7;
        return dy > 0 ? 3 : 5;
    }

    static constexpr std::int32_t SectorGap(std::int32_t a, std::int32_t b) {
        const auto d = (a >= b ? a - b : b - a) % 8;
        return d > 4 ? 8 - d : d;
    }

    std::int32_t SectorDistance(GridCoord cell) const { return SectorGap(SectorOf(from, cell), sector); }

    static std::int32_t Chebyshev(GridCoord a, GridCoord b) {
        return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
    }

    bool ChunkFree(GridCoord chunk) const {
        return (!chunkGone || chunkGone(chunk)) && Chebyshev(chunk, fromChunk) >= ringMin && !avoidChunks.count(chunk);
    }

    bool AllFree(const PlanningChunks& chunks) const {
        return std::all_of(chunks.begin(), chunks.end(), [&](GridCoord c) { return ChunkFree(c); });
    }

    std::uint32_t Pick(GridCoord cell, std::int32_t salt) const {
        return MapHash::Hash(floorSeed, cell.x, cell.y, 269 + salt, count);
    }

    static std::int32_t GapToRect(CellRect r, GridCoord c) {
        return std::max({0, r.x - c.x, c.x - (r.x + r.w - 1), r.y - c.y, c.y - (r.y + r.h - 1)});
    }

    static void ExitPieceChunks(GridCoord exit, bool stair, PlanningChunks& into) {
        constexpr auto hold = 2;
        for (auto dy = -hold; dy <= hold; ++dy) {
            for (auto dx = -hold; dx <= hold; ++dx) into.insert(MapGenerator::ChunkOf({exit.x + dx, exit.y - 1 + dy}));
        }
        into.insert(MapGenerator::ChunkOf(exit));
        if (!stair) return;
        into.insert(MapGenerator::ChunkOf({exit.x, exit.y + 1}));
        for (auto dy = -StairShadowCells; dy <= StairShadowCells + 1; ++dy) {
            for (auto dx = -StairShadowCells; dx <= StairShadowCells; ++dx) {
                into.insert(MapGenerator::ChunkOf({exit.x + dx, exit.y + dy}));
            }
        }
    }

    static void StationPieceChunks(const MapCarve* carve, PlanningChunks& into) {
        if (carve) into.insert(carve->Touched().begin(), carve->Touched().end());
    }

    bool ExitFits(GridCoord exit, bool stair) const {
        if (SectorDistance(exit) > cone) return false;
        if (keepAway && (GapToRect(*keepAway, exit) < 6 || (stair && GapToRect(*keepAway, {exit.x, exit.y + 1}) < 6))) {
            return false;
        }
        PlanningChunks piece;
        ExitPieceChunks(exit, stair, piece);
        return AllFree(piece);
    }

    bool LayoutFree(CellRect station) const {
        for (auto j = station.y - 1; j <= station.y + station.h; ++j) {
            for (auto i = station.x - 1; i <= station.x + station.w; ++i) {
                if (!ChunkFree(MapGenerator::ChunkOf({i, j}))) return false;
            }
        }
        return true;
    }

    bool CarveFree(const MapCarve& carve) const {
        return std::all_of(carve.Touched().begin(), carve.Touched().end(), [&](GridCoord c) { return ChunkFree(c); });
    }
};

// The planner runs against the revisions the player will meet. These records
// let the caller apply the same pre-shifts as the streamer, without moving a
// built chunk, a pinned station chunk, or the current EXIT chunk.
inline std::vector<GridCoord> ShiftDueReplanChunks(PlanningChunkRecords& records, const ReplanAsk& ask,
                                                   float now, float shiftAfter, GridCoord exitChunk,
                                                   const MapCarve* carve) {
    const auto rings = (ask.bandTop + MapConstants::ChunkCells - 1) / MapConstants::ChunkCells;
    std::vector<GridCoord> shifted;
    for (auto& [coord, record] : records) {
        if (!record.droppedAt || !record.Gone(now, shiftAfter) || ReplanAsk::Chebyshev(coord, ask.fromChunk) > rings
            || coord == exitChunk || (carve && carve->IsPinned(coord))) continue;
        ++record.revision;
        record.droppedAt.reset();
        shifted.push_back(coord);
    }
    return shifted;
}

}  // namespace frontrooms::migration
