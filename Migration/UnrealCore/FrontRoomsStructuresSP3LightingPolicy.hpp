#pragma once

#include "FrontRoomsLampTiming.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration::structures_sp3::lighting {

struct Position {
    float x, y, z; // Source world axes in metres.
};

inline int RoundToEven(float value)
{
    const auto down = static_cast<int>(std::floor(value));
    const float fraction = value - static_cast<float>(down);
    return down + (fraction > .5f || (fraction == .5f && down % 2 != 0));
}

// FrontRoomsStructuresLook.AddLamp. The imported district keeps its source
// position hash even when the host mounts the district at a different origin.
inline uint32 LampSeed(int district, Position position)
{
    return static_cast<uint32>(district) * 7919u ^
        static_cast<uint32>(RoundToEven(position.x * 10.f)) * 73856093u ^
        static_cast<uint32>(RoundToEven(position.y * 10.f)) * 19349663u ^
        static_cast<uint32>(RoundToEven(position.z * 10.f)) * 83492791u;
}

inline lamps::State Roll(Position sourceWorld, bool steadyOnly, int district = 3)
{
    lamps::State state;
    state.rng = MapHash::Mix(LampSeed(district, sourceWorld) ^ 0x51ed27u) | 1u;
    const ModuleLamp draw = lamps::AutoMode(lamps::Rand(state.rng), 1);
    state.mode = steadyOnly ? ModuleLamp::Steady : draw;
    state.phase = lamps::Rand(state.rng) * 50.f;
    state.nextEvent = 2.f + lamps::Rand(state.rng) * 14.f;
    state.level = 1.f;
    return state;
}

inline float RestLevel(ModuleLamp mode, bool gameModes)
{
    if (!gameModes) return 1.f;
    if (mode == ModuleLamp::Dead) return 0.f;
    return mode == ModuleLamp::Dim || mode == ModuleLamp::Failing ? .42f : 1.f;
}

inline float Unit(uint32 bits)
{
    // StructuresLampModes explicitly samples the low bits, unlike map lamps.
    return static_cast<float>(bits & 0x00ffffffu) / 16777216.f;
}

inline lamps::Dip Dip(uint32 episodeSeed, int dip)
{
    const auto seed = std::bit_cast<std::int32_t>(episodeSeed);
    return {
        lamps::Lerp(lamps::StutterRampMin, lamps::StutterRampMax, Unit(MapHash::Hash(seed, 0, 0, 239))),
        lamps::Lerp(lamps::StutterHoldMin, lamps::StutterHoldMax, Unit(MapHash::Hash(seed, 0, 1, 239))),
        lamps::Lerp(lamps::StutterRampMin, lamps::StutterRampMax, Unit(MapHash::Hash(seed, 0, 2, 239))),
        lamps::StutterFloor + lamps::StutterFloorSpread * Unit(MapHash::Hash(seed, dip, 3, 239)),
    };
}

inline float StructuresStutterGain(lamps::State& state, float elapsed, bool reduceFlashing)
{
    const int count = state.episodeDips;
    if (reduceFlashing) {
        const auto last = Dip(state.episodeSeed, count - 1);
        const float until = (count - 1) * lamps::StutterSlot + last.down + last.hold + last.up;
        if (elapsed >= std::max(until, lamps::ReducedFlashingEnvelopeSeconds) + lamps::ReducedFlashingEnvelopeSeconds) {
            state.episodeDips = 0;
            return 1.f;
        }
        return lamps::ReducedSag(elapsed, until);
    }
    const int index = std::min(static_cast<int>(elapsed / lamps::StutterSlot), count - 1);
    const float sample = elapsed - index * lamps::StutterSlot;
    const auto dip = Dip(state.episodeSeed, index);
    if (sample >= dip.down + dip.hold + dip.up) {
        if (index == count - 1) state.episodeDips = 0;
        return 1.f;
    }
    if (sample < dip.down) return lamps::Lerp(1.f, dip.depth, sample / dip.down);
    if (sample < dip.down + dip.hold) return dip.depth;
    return lamps::Lerp(dip.depth, 1.f, (sample - dip.down - dip.hold) / dip.up);
}

inline float Advance(lamps::State& state, float seconds, bool reduceFlashing, bool gameModes)
{
    const float elapsed = std::max(0.f, seconds);
    if (state.mode != ModuleLamp::Stutter) {
        const float value = lamps::Advance(state, elapsed, reduceFlashing);
        state.level = gameModes ? value : 1.f;
        return state.level;
    }
    state.clock += elapsed;
    if (state.clock >= state.nextEvent && state.eventEnd <= state.clock) {
        state.eventEnd = state.clock + .15f + lamps::Rand(state.rng) * .7f;
        state.nextEvent = state.eventEnd + 5.f + lamps::Rand(state.rng) * 15.f;
        state.episodeStart = state.clock;
        state.episodeDips = state.eventEnd - state.clock < .5f ? 2 : 3;
        state.episodeSeed = state.rng;
    }
    if (state.episodeDips != 0) state.gain = StructuresStutterGain(state, state.clock - state.episodeStart, reduceFlashing);
    const float quietOrEpisode = state.episodeDips != 0 ? state.gain : 1.f;
    const float value = state.flash.Apply(lamps::BaseWave(state.mode, state.clock + state.phase) * quietOrEpisode, state.clock);
    state.level = gameModes ? value : 1.f;
    return state.level;
}

inline bool MayShadow(int ordinal, bool outsideShadowOrder)
{
    return !outsideShadowOrder && ordinal % 3 == 0;
}

inline float Budget(float distanceMetres, bool currentDistrict, bool hub, bool view, bool forcedCapture, float scale)
{
    const float level = !currentDistrict && !hub ? 0.f :
        ((view || forcedCapture) && currentDistrict ? 1.f : std::clamp((19.f - distanceMetres) / 3.f, 0.f, 1.f));
    return level * scale;
}

struct Clock {
    float remaining = 0.f;
    bool BudgetDue(float deltaSeconds, bool refresh)
    {
        remaining -= deltaSeconds;
        if (refresh) remaining = 0.f;
        if (remaining > 0.f) return false;
        remaining = .1f;
        return true;
    }
};

struct Spec {
    bool view = false, forcedShadow = false, noShadow = false, outside = false, hasLens = true;
    float scale = 1.f;
};
struct Output {
    float direct = 1.f;
    float lens = 1.f;
    bool visible = true, shadow = false, writeLens = false;
};

struct Fixture {
    lamps::State mode;
    Spec spec;
    int ordinal = 0;
    float budget = 1.f, modeLevel = 1.f, lensLevel = -1.f;
    bool lensDirty = false;
    Output output;

    void RefreshBudget(float distance, bool current, bool forcedCapture)
    {
        budget = Budget(distance, current, false, spec.view, forcedCapture, spec.scale);
        Direct();
        output.shadow = output.visible && !spec.noShadow && !spec.outside &&
            (spec.forcedShadow || (MayShadow(ordinal, spec.outside) && distance < 9.f));
    }

    void TickMode(float seconds, bool current, bool seen, bool calm, bool gameModes)
    {
        output.writeLens = false;
        if (!current) return;
        const float value = Advance(mode, seconds, calm, gameModes);
        if (std::abs(value - modeLevel) < .004f) {
            if (lensDirty && seen) ApplyLens();
            return;
        }
        modeLevel = value;
        Direct();
        const float delta = std::abs(value - lensLevel);
        if (delta < .05f && !((value <= .001f || value >= .999f) && delta > 1.e-4f)) return;
        if (seen) ApplyLens();
        else lensDirty = spec.hasLens;
    }

private:
    void Direct()
    {
        output.direct = budget * modeLevel;
        output.visible = output.direct > .001f;
    }

    void ApplyLens()
    {
        output.lens = modeLevel * spec.scale;
        output.writeLens = spec.hasLens;
        lensLevel = modeLevel;
        lensDirty = false;
    }
};

} // namespace frontrooms::migration::structures_sp3::lighting
