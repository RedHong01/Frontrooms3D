#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace frontrooms::migration::pool {

enum class Water : std::uint8_t { Dry, Wet, Ankle, Wade };
enum class Connector : std::uint8_t { None, Stair, Void };
enum class EdgeStyle : std::uint8_t { None, RoundArch, ObsWindow, ClearGlass, Gate };
enum class Ceiling : std::uint8_t { Tile, Grid, GridDeadMissing, Plain, Rig };
enum class LampKit : std::uint8_t { None, Troffer, Flush, Valance, Strip, Rig, StairLights, Niche, Windows };
enum class Upper : std::uint8_t { None, Paint, Block };

inline constexpr float CellMeters = MapConstants::CellSizeMeters;
inline constexpr float StepUpMeters = .30f;
inline constexpr float DarkBaseMeters = -2.52f;

struct CellTerrain final {
    Water water = Water::Dry;
    Connector connector = Connector::None;
    float floorY = 0.f, slopeX = 0.f, slopeZ = 0.f, waterY = 0.f;
    bool beach = false;
    int stairDir = 0, stairRisers = 0;
    float stairFrom = 0.f, stairRise = 0.f, stairRun = 0.f;

    bool HasWater() const { return water == Water::Ankle || water == Water::Wade; }
    bool HasStair() const { return connector == Connector::Stair && stairRisers > 0; }

    float StairDistance(float x, float z) const {
        switch (stairDir) {
        case 0: return z;
        case 1: return x;
        case 2: return CellMeters - z;
        default: return CellMeters - x;
        }
    }

    float FloorAt(float x, float z) const {
        if (HasStair()) {
            const float span = static_cast<float>(stairRisers) * stairRun;
            const float t = span > 1e-4f ? std::clamp((StairDistance(x, z) - stairFrom) / span, 0.f, 1.f) : 1.f;
            return floorY - stairRise * static_cast<float>(stairRisers) * t;
        }
        return floorY + slopeX * (x - CellMeters * .5f) + slopeZ * (z - CellMeters * .5f);
    }

    float EdgeFloor(int dx, int dz) const {
        const float half = CellMeters * .5f;
        const float x = dx > 0 ? CellMeters : dx < 0 ? 0.f : half;
        const float z = dz > 0 ? CellMeters : dz < 0 ? 0.f : half;
        return FloorAt(x, z);
    }

    float LowestFloor() const {
        if (HasStair()) return floorY - stairRise * static_cast<float>(stairRisers);
        return std::min({FloorAt(0.f, 0.f), FloorAt(CellMeters, 0.f), FloorAt(0.f, CellMeters), FloorAt(CellMeters, CellMeters)});
    }

    float HighestFloor() const {
        if (HasStair()) return floorY;
        return std::max({FloorAt(0.f, 0.f), FloorAt(CellMeters, 0.f), FloorAt(0.f, CellMeters), FloorAt(CellMeters, CellMeters)});
    }

    float StepAt(float x, float z) const {
        if (!HasStair()) return FloorAt(x, z);
        const float offset = StairDistance(x, z) - stairFrom;
        if (offset < 0.f) return floorY;
        const int step = stairRun > 1e-4f ? static_cast<int>(std::floor(offset / stairRun)) + 1 : stairRisers;
        return floorY - stairRise * static_cast<float>(std::min(step, stairRisers));
    }
};

struct LandingSpan final {
    float start, end, top;
    bool collides, nosing;
};

// Same descent-axis intervals as FrontRoomsMapWorld.PoolStair. The riser
// geometry is visual; the entry, exit and a single ramp support the capsule.
inline std::vector<LandingSpan> StairTreads(const CellTerrain& cell) {
    std::vector<LandingSpan> spans;
    if (!cell.HasStair()) return spans;
    spans.reserve(static_cast<std::size_t>(cell.stairRisers) + 2);
    const auto tread = [&](float from, float to, float top, bool collides, bool nosing) {
        if (to - from >= .005f) spans.push_back({from, to, top, collides, nosing});
    };
    tread(0.f, cell.stairFrom, cell.floorY, true, true);
    for (int k = 1; k <= cell.stairRisers; ++k) {
        const float step = static_cast<float>(k);
        tread(cell.stairFrom + (step - 1.f) * cell.stairRun, cell.stairFrom + step * cell.stairRun,
            cell.floorY - step * cell.stairRise, false, k < cell.stairRisers);
    }
    const float steps = static_cast<float>(cell.stairRisers);
    tread(cell.stairFrom + steps * cell.stairRun, CellMeters, cell.floorY - steps * cell.stairRise, true, false);
    return spans;
}

struct RampSpan final {
    float start, end, top, bottom;
};

inline RampSpan StairRamp(const CellTerrain& cell) {
    const float steps = static_cast<float>(cell.stairRisers);
    return {cell.stairFrom, cell.stairFrom + steps * cell.stairRun, cell.floorY, cell.floorY - steps * cell.stairRise};
}

inline bool Walkable(EdgeKind edge) {
    return edge == EdgeKind::Open || edge == EdgeKind::Arch || edge == EdgeKind::Door;
}

} // namespace frontrooms::migration::pool
