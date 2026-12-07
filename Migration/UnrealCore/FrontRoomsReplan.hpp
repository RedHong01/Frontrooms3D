#pragma once

#include "FrontRoomsFloorStation.hpp"

namespace frontrooms::migration {

enum class ReplanScope : std::uint8_t { Wait, Station, Exit };
enum class ReplanMiss : std::uint8_t {
    None, NoExit, StationPieceNotGone, ExitPieceNotGone, NoExitSite, NothingToMove, OldPieceReached,
    NewExitReached, NoStationModule, KeptExitUnreachable, NoStationFits, NoGain,
};

struct ReplanFloor final {
    std::int32_t floor = 2, tier = 1, buildRadius = 2;
    StairExitPlan exit;
    const FloorStationPlan* station = nullptr;
    const FloorBands* activeBands = nullptr;
    PlanningChunks retiredPressureChunks;
    bool stationKeyTaken = false, exitLocked = false, planWalkableStair = true;

    const MapCarve* StandingCarve() const { return station ? &station->carve : nullptr; }
};

struct ReplanProposal final {
    ReplanAsk ask;
    ReplanScope scope = ReplanScope::Wait;
    ReplanMiss miss = ReplanMiss::None;
    bool moveExit = false, moveStation = false, wasLocked = false;
    StairExitPlan oldExit;
    std::optional<StairExitPlan> exit;
    std::optional<FloorStationPlan> station;
    std::optional<GridCoord> heldChunk;
    FloorStationMiss stationMiss = FloorStationMiss::None;
    std::int32_t exitCone = 0, stationCone = 0, stationBandMax = 0, goalWalkCells = 0;
    float oldMetres = 0, newMetres = 0;
    std::vector<GridCoord> shifted;
    PlanningChunks oldChunks, newChunks;
};

namespace replan_detail {

inline std::function<bool(GridCoord)> Gone(const PlanningChunkRecords& records, float now, float shiftAfter) {
    return [&records, now, shiftAfter](GridCoord coord) {
        const auto found = records.find(coord);
        return found == records.end() || found->second.Gone(now, shiftAfter);
    };
}

inline std::optional<GridCoord> FirstNotGone(const PlanningChunks& chunks, const std::function<bool(GridCoord)>& gone) {
    const auto found = std::find_if(chunks.begin(), chunks.end(), [&](GridCoord cell) { return !gone(cell); });
    return found == chunks.end() ? std::optional<GridCoord>{} : *found;
}

inline PlanningChunks ExitPieceNow(const ReplanFloor& floor) {
    PlanningChunks piece = floor.retiredPressureChunks;
    ReplanAsk::ExitPieceChunks(floor.exit.stair.exit, floor.exit.walkable, piece);
    if (floor.activeBands) {
        for (const auto& [cell, band] : floor.activeBands->cells) {
            if (band == FloorBand::Pressure || band == FloorBand::Approach) piece.insert(MapGenerator::ChunkOf(cell));
        }
    }
    return piece;
}

}  // namespace replan_detail

// Frame A chooses what may move, advances due unbuilt chunk records, then
// tries the EXIT cones with the standing carve still active. Map geometry
// and the old station stay valid while the caller prepares the new shell.
inline ReplanProposal ReplanExitStep(const MapGenerator& generator, const ReplanFloor& floor, std::int32_t count,
                                     GridCoord player, CellRect startArea, float oldMetres,
                                     PlanningChunkRecords& records, float now, float shiftAfter = 30.0f) {
    ReplanProposal proposal;
    proposal.ask = ReplanAsk::For(generator.Seed(), count, player, floor.buildRadius);
    proposal.oldExit = floor.exit;
    proposal.oldMetres = oldMetres;
    proposal.wasLocked = floor.exitLocked;
    if (floor.exit.distance <= 0) {
        proposal.miss = ReplanMiss::NoExit;
        return proposal;
    }

    auto ask = proposal.ask;
    ask.chunkGone = replan_detail::Gone(records, now, shiftAfter);
    const auto exitPiece = replan_detail::ExitPieceNow(floor);
    const auto exitHeld = replan_detail::FirstNotGone(exitPiece, ask.chunkGone);
    const auto standingCarve = floor.StandingCarve();
    if (floor.station && !floor.stationKeyTaken) {
        PlanningChunks stationPiece;
        ReplanAsk::StationPieceChunks(standingCarve, stationPiece);
        proposal.heldChunk = replan_detail::FirstNotGone(stationPiece, ask.chunkGone);
        if (proposal.heldChunk) {
            proposal.miss = ReplanMiss::StationPieceNotGone;
            return proposal;
        }
        proposal.scope = ReplanScope::Station;
        proposal.moveStation = true;
        proposal.moveExit = !exitHeld;
        proposal.oldChunks = std::move(stationPiece);
    } else {
        if (exitHeld) {
            proposal.heldChunk = exitHeld;
            proposal.miss = ReplanMiss::ExitPieceNotGone;
            return proposal;
        }
        proposal.scope = ReplanScope::Exit;
        proposal.moveExit = true;
    }

    proposal.shifted = ShiftDueReplanChunks(records, ask, now, shiftAfter,
        MapGenerator::ChunkOf(floor.exit.stair.exit), standingCarve);
    if (!proposal.moveExit) return proposal;

    ReplanAsk::StationPieceChunks(standingCarve, ask.avoidChunks);
    if (floor.station && !proposal.moveStation) ask.keepAway = floor.station->layout.station;
    for (const auto cone : ReplanAsk::Cones) {
        ask.cone = cone;
        const auto chooser = floor.planWalkableStair ? ChooseStairExit : ChooseVestibuleExit;
        auto candidate = chooser(generator, startArea, player, floor.tier, StairExitBand::ForFloor(floor.floor),
                                 standingCarve, &ask, &records, nullptr);
        if (!candidate) continue;
        proposal.exitCone = cone;
        proposal.exit = std::move(candidate);
        proposal.oldChunks.insert(exitPiece.begin(), exitPiece.end());
        ReplanAsk::ExitPieceChunks(proposal.exit->stair.exit, proposal.exit->walkable, proposal.newChunks);
        return proposal;
    }

    if (proposal.moveStation) proposal.moveExit = false;
    else proposal.miss = ReplanMiss::NoExitSite;
    return proposal;
}

// Frame B rechecks old and new pieces from the player's current cell. The
// returned proposal can be committed only on success, so a failed fit or
// gain test leaves the standing carve and EXIT available to the caller.
inline bool ReplanStationStep(const MapGenerator& generator, const ReplanFloor& floor, ReplanProposal& proposal,
                              GridCoord player, CellRect startArea, const FloorStationTemplate* waiting,
                              const FloorStationTemplate* desk, const PlanningChunkRecords& records,
                              float now, float shiftAfter = 30.0f) {
    constexpr auto keptExitWalk = 128;
    constexpr auto gainMetres = 30.0f;

    proposal.miss = ReplanMiss::None;
    proposal.heldChunk.reset();
    if (proposal.scope == ReplanScope::Wait || (!proposal.moveExit && !proposal.moveStation)
        || (proposal.moveExit && !proposal.exit)) {
        proposal.miss = ReplanMiss::NothingToMove;
        return false;
    }
    proposal.ask.SetFrom(player);
    auto ask = proposal.ask;
    ask.chunkGone = replan_detail::Gone(records, now, shiftAfter);
    if (const auto held = replan_detail::FirstNotGone(proposal.oldChunks, ask.chunkGone)) {
        proposal.heldChunk = held;
        proposal.miss = ReplanMiss::OldPieceReached;
        return false;
    }
    for (const auto chunk : proposal.newChunks) {
        if (ask.ChunkFree(chunk)) continue;
        proposal.heldChunk = chunk;
        proposal.miss = ReplanMiss::NewExitReached;
        return false;
    }

    if (proposal.moveStation) {
        if (!waiting && !desk) {
            proposal.miss = ReplanMiss::NoStationModule;
            return false;
        }
        auto exit = proposal.moveExit ? *proposal.exit : proposal.oldExit;
        if (!proposal.moveExit) {
            auto probe = generator;
            const auto standingCarve = floor.StandingCarve();
            if (standingCarve) standingCarve->InstallBorders(probe);
            stair_floor_detail::Chunks chunks{probe, standingCarve, std::max(1, floor.tier), {}, &records};
            const auto walk = stair_exit_detail::WalkDistances(chunks, startArea, player, keptExitWalk,
                false, exit.stair.area, exit.stair.front);
            const auto n = walk.find(exit.stair.front);
            if (n == walk.end()) {
                proposal.miss = ReplanMiss::KeptExitUnreachable;
                return false;
            }
            exit.distance = n->second + 1;
        }
        for (const auto cone : ReplanAsk::Cones) {
            for (const auto top : ReplanAsk::StationBandTops) {
                ask.cone = cone;
                ask.stationBandMax = top;
                auto result = PlanFloorStation(generator, waiting, desk, startArea, player, exit,
                    floor.tier, false, false, &ask, &records);
                proposal.stationMiss = result.report.miss;
                if (!result.plan) continue;
                proposal.station = std::move(result.plan);
                proposal.stationCone = cone;
                proposal.stationBandMax = top;
                break;
            }
            if (proposal.station) break;
        }
        if (!proposal.station) {
            proposal.miss = ReplanMiss::NoStationFits;
            return false;
        }
        proposal.goalWalkCells = proposal.station->walkCells;
        ReplanAsk::StationPieceChunks(&proposal.station->carve, proposal.newChunks);
    } else {
        proposal.goalWalkCells = proposal.exit->distance;
    }

    proposal.newMetres = proposal.goalWalkCells * MapConstants::CellSizeMeters;
    if (proposal.newMetres + gainMetres > proposal.oldMetres) {
        proposal.station.reset();
        proposal.miss = ReplanMiss::NoGain;
        return false;
    }
    return true;
}

struct RetiredBandModes final {
    std::vector<GridCoord> resetNow;
    PlanningChunks heldChunks;
    std::map<GridCoord, std::vector<GridCoord>, PlanningCoordLess> held;
};

// The mode list records only the cells where a floor band changed the map.
// A chunk the player can revisit without a shift keeps those modes.
inline RetiredBandModes RetireReplannedBands(const std::vector<GridCoord>& modeCells, GridCoord exitFront,
                                            const PlanningChunkRecords& records, float now, float shiftAfter = 30.0f) {
    RetiredBandModes retired;
    const auto gone = replan_detail::Gone(records, now, shiftAfter);
    for (const auto& [coord, record] : records) {
        if (!record.Gone(now, shiftAfter)) retired.heldChunks.insert(coord);
    }
    for (const auto cell : modeCells) {
        if (ReplanAsk::Chebyshev(cell, exitFront) <= 2) continue;
        const auto chunk = MapGenerator::ChunkOf(cell);
        if (gone(chunk)) retired.resetNow.push_back(cell);
        else retired.held[chunk].push_back(cell);
    }
    return retired;
}

}  // namespace frontrooms::migration
