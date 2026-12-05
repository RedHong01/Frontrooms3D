#pragma once

#include "FrontRoomsLampTiming.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace frontrooms::migration::pool_wall_box {

// Pool-plan local Unity axes in metres: X and Z across the plan, Y up.
using Position = std::array<float, 3>;
using Color = std::array<float, 3>;

inline constexpr Color LightColor{.9f, .97f, 1.f};
inline constexpr Color EmissionColor{.9f * 1.65f, .97f * 1.65f, 1.65f};

enum class StandInKind { Other, Beam, Soffit };

struct StandIn final {
    StandInKind kind;
    float x, z, yawDegrees, length;
};

struct Room final {
    GridCoord origin;
    int width, depth;
    float baseY, ceilingY;
};

struct Spotlight final {
    Position center, aim;
    float fullOuterConeDegrees, fullInnerConeDegrees;
    float intensity, range;
    int salt;
};

struct Placement final {
    GridCoord cell;
    Position mount, inward, glowCenter;
    float glowScaleXZ;
    float drift;
    Spotlight up, bounce;
};

inline std::vector<float> ClearBays(float run, bool alongX, std::span<const StandIn> standIns) {
    std::vector<std::array<float, 2>> cuts;
    for (const auto& item : standIns) {
        if (item.kind != StandInKind::Beam && item.kind != StandInKind::Soffit) continue;
        const float halfX = (item.length > 0.f ? item.length : 15.f) * .5f;
        const float halfZ = item.kind == StandInKind::Beam ? .25f : 1.5f;
        const bool turned = std::abs(std::remainder(item.yawDegrees - 90.f, 360.f)) < 45.f ||
            std::abs(std::remainder(item.yawDegrees - 270.f, 360.f)) < 45.f;
        const float half = alongX != turned ? halfX : halfZ;
        if (half > run * .4f) continue;
        const float center = alongX ? item.x : item.z;
        cuts.push_back({std::max(0.f, center - half), std::min(run, center + half)});
    }

    std::vector<float> bays;
    if (cuts.empty()) {
        for (float center = 3.f; center < run - .5f; center += 6.f) bays.push_back(center);
        return bays;
    }
    std::sort(cuts.begin(), cuts.end());
    float from = 0.f;
    for (const auto& cut : cuts) {
        if (cut[0] - from >= 1.2f) bays.push_back((from + cut[0]) * .5f);
        from = std::max(from, cut[1]);
    }
    if (run - from >= 1.2f) bays.push_back((from + run) * .5f);
    return bays;
}

inline std::vector<Placement> Plan(Room room, std::span<const StandIn> standIns, std::int32_t seed) {
    constexpr float cellSize = MapConstants::CellSizeMeters;
    constexpr float inset = .16f * .5f; // FrontRoomsModuleUnits.WallThickness
    constexpr float upCosine = .8660254038f; // cos(30 degrees)
    std::vector<Placement> result;
    if (room.width <= 0 || room.depth <= 0) return result;

    const float width = static_cast<float>(room.width) * cellSize;
    const float depth = static_cast<float>(room.depth) * cellSize;
    const bool alongX = width >= depth;
    const auto bays = ClearBays(alongX ? width : depth, alongX, standIns);
    const float mountY = room.baseY + 3.4f;
    const float throwUp = room.ceilingY - mountY;
    const float glowThrow = std::max(.3f, throwUp);
    result.reserve(bays.size() * 2u);

    // Unity creates the up spot (which owns the glow) before the down spot at each mount.
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.f : -1.f;
        const Position inward{alongX ? 0.f : sign, 0.f, alongX ? sign : 0.f};
        for (float bay : bays) {
            const float x = alongX ? bay : (side == 0 ? inset : width - inset);
            const float z = alongX ? (side == 0 ? inset : depth - inset) : bay;
            const GridCoord cell{
                room.origin.x + std::clamp(static_cast<int>(x / cellSize), 0, room.width - 1),
                room.origin.y + std::clamp(static_cast<int>(z / cellSize), 0, room.depth - 1),
            };
            const auto driftX = std::bit_cast<std::int32_t>(
                static_cast<std::uint32_t>(cell.x) * 4u + static_cast<std::uint32_t>(side));
            const float drift = MapHash::Unit(MapHash::Hash(seed, driftX, cell.y, 409)) * 2.f - 1.f;
            result.push_back({
                cell, {x, mountY, z}, inward, {x, mountY + (glowThrow - .002f), z}, 2.4f * glowThrow, drift,
                {{x + inward[0] * .16f, mountY + .22f, z + inward[2] * .16f},
                    {inward[0] * .5f, upCosine, inward[2] * .5f}, 110.f, 70.f, 7.f, 11.f, 1 + side},
                {{x + inward[0] * 1.2f, mountY + (throwUp - .05f), z + inward[2] * 1.2f},
                    {0.f, -1.f, 0.f}, 170.f, 130.f, 3.f, 8.f, 3 + side},
            });
        }
    }
    return result;
}

// The source fixture reads the lamp in its owner chunk, or Auto if the bay's cell lies outside it.
// A runtime cell override or a custom authored tier must be resolved by the caller.
inline ModuleLamp DefaultMode(std::int32_t seed, GridCoord cell, int salt, int tier, ModuleLamp authored) {
    if (authored == ModuleLamp::Off) return ModuleLamp::Steady;
    if (authored != ModuleLamp::Auto) return authored;
    const auto saltedX = std::bit_cast<std::int32_t>(
        static_cast<std::uint32_t>(cell.x) * 8u + static_cast<std::uint32_t>(salt));
    auto rng = MapHash::Hash(seed, saltedX, cell.y, 211) | 1u;
    return lamps::AutoMode(lamps::Rand(rng), tier);
}

inline constexpr float DropOut = .80f, CoolSeconds = 8.f, WarmSeconds = 24.f;

struct HidState final {
    float warm, cool, drift, cycle;
    bool arc;
};

struct HidOutput final {
    float level;
    Color tint;
};

inline float CycleAfter(float drift) {
    const float position = drift * 7.31f + .37f;
    return 45.f * (.7f + .6f * std::clamp(position - std::floor(position), 0.f, 1.f));
}

inline HidState Lit(float drift) {
    return {1.f, 0.f, std::clamp(drift, -1.f, 1.f), CycleAfter(drift), true};
}

// One independent HID state per spot, using the mount's shared drift. Mains is the lowest
// active Unity-map lamp override; the stock fluorescent waveform does not drive this family.
inline HidOutput Advance(HidState& state, ModuleLamp mode, float mains, float dt) {
    if (mode == ModuleLamp::Dead) return {0.f, {1.f, 1.f, 1.f}};
    dt = std::max(0.f, dt);
    if (state.arc && mains < DropOut) {
        state.arc = false;
        state.cool = CoolSeconds;
        state.warm = 0.f;
    } else if (state.arc && mode == ModuleLamp::Failing && state.warm >= 1.f) {
        state.cycle -= dt;
        if (state.cycle <= 0.f) {
            state.arc = false;
            state.cool = CoolSeconds;
            state.warm = 0.f;
            state.cycle = CycleAfter(state.drift + .5f);
        }
    }
    if (!state.arc) {
        state.cool = std::max(0.f, state.cool - dt);
        if (state.cool <= 0.f && mains >= DropOut) {
            state.arc = true;
            state.warm = 0.f;
        }
    } else if (state.warm < 1.f) {
        state.warm = std::min(1.f, state.warm + dt / WarmSeconds);
    }

    const float warm = state.arc ? lamps::Smooth01(state.warm) : 0.f;
    float output = state.arc ? (.05f + .95f * warm) * std::clamp(mains * mains, 0.f, 1.f) : 0.f;
    if (mode == ModuleLamp::Stutter || mode == ModuleLamp::Dim) output *= .6f;
    const float quartz = (state.arc ? std::clamp((.75f - state.warm) / .15f, 0.f, 1.f) : 1.f) * .15f;
    if (quartz > output) return {quartz, {1.f, .78f, .55f}};

    constexpr Color cold{.62f, .90f, 1.f};
    constexpr Color green{.93f, 1.f, .94f};
    constexpr Color pink{1.f, .94f, .98f};
    const Color& drifted = state.drift < 0.f ? green : pink;
    Color tint{};
    for (std::size_t index = 0; index < tint.size(); ++index)
        tint[index] = lamps::Lerp(cold[index], 1.f, warm) * lamps::Lerp(1.f, drifted[index], std::abs(state.drift));
    return {output, tint};
}

} // namespace frontrooms::migration::pool_wall_box

