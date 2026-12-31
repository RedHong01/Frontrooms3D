#pragma once

#include "FrontRoomsLampPerlin.hpp"
#include "FrontRoomsMapHash.hpp"
#include "FrontRoomsRoomModules.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace frontrooms::migration::lamps {

constexpr float FlashStep = .10f;
constexpr float FlashDark = .80f;
constexpr float FlashWindow = 1.f;
constexpr int FlashMaxTransitions = 6;
constexpr float StutterSlot = .55f;
constexpr float StutterRampMin = .06f, StutterRampMax = .08f;
constexpr float StutterHoldMin = .05f, StutterHoldMax = .15f;
constexpr float StutterFloor = .5f, StutterFloorSpread = .1f;
constexpr float FailingHoldMin = .34f, FailingGap = 1.1f;
constexpr float DeadStrikeGap = 4.f;
constexpr float ReducedAmbientDepth = .7f;
constexpr float ReducedFlashingEnvelopeSeconds = .5f;
constexpr float NegativeInfinity = -std::numeric_limits<float>::infinity();

struct FlashTrack final {
    bool begun = false;
    int direction = 0;
    float pivot = 0.f, extreme = 0.f, low = 0.f, high = 0.f, last = 0.f;
    bool counted = false;
    std::array<float, FlashMaxTransitions> times{};
    int count = 0, head = 0, held = 0;

    // FrontRoomsMapWorld.Limit. Reject a sample before updating tracked turning points.
    float Apply(float value, float clock) {
        if (!begun) {
            begun = true;
            pivot = extreme = low = high = last = value;
            return value;
        }
        auto next = *this;
        if (direction == 0) {
            next.low = std::min(low, value);
            next.high = std::max(high, value);
            if (value - next.low >= FlashStep) {
                next.direction = 1;
                next.pivot = next.low;
                next.extreme = value;
                next.counted = false;
            } else if (next.high - value >= FlashStep) {
                next.direction = -1;
                next.pivot = next.high;
                next.extreme = value;
                next.counted = false;
            }
        } else if (direction > 0) {
            if (value > extreme) next.extreme = value;
            else if (extreme - value >= FlashStep) {
                next.direction = -1;
                next.pivot = extreme;
                next.extreme = value;
                next.counted = false;
            }
        } else {
            if (value < extreme) next.extreme = value;
            else if (value - extreme >= FlashStep) {
                next.direction = 1;
                next.pivot = extreme;
                next.extreme = value;
                next.counted = false;
            }
        }

        const bool change = next.direction != 0 && !next.counted &&
            (next.direction > 0 ? next.extreme - next.pivot >= FlashStep && next.pivot < FlashDark
                                : next.pivot - next.extreme >= FlashStep && next.extreme < FlashDark);
        if (change && count == FlashMaxTransitions && times[head] >= clock - FlashWindow - .001f) {
            ++held;
            return last;
        }

        if (change) {
            next.counted = true;
            if (count < FlashMaxTransitions) {
                next.times[(head + count) % FlashMaxTransitions] = clock;
                ++next.count;
            } else {
                next.times[head] = clock;
                next.head = (head + 1) % FlashMaxTransitions;
            }
        }
        next.last = value;
        *this = next;
        return value;
    }
};

struct State final {
    ModuleLamp mode = ModuleLamp::Off;
    uint32 rng = 0;
    float clock = 0.f, phase = 0.f, nextEvent = 0.f, eventEnd = 0.f;
    float level = 0.f, gain = 1.f;
    std::uint8_t episodeDips = 0;
    float episodeStart = 0.f;
    uint32 episodeSeed = 0;
    bool dropping = false;
    float dropStart = NegativeInfinity, dropEnd = NegativeInfinity;
    bool strikeShown = false, ambientHold = false;
    float lastStrike = NegativeInfinity;
    FlashTrack flash;
    // Dealt by the rule under which only the Relay makes a lamp flicker: it keeps SteadyLevel and plays no event of its own.
    bool steady = false;
};

inline float Rand(uint32& state) {
    // MapHash::Unit uses high bits. Lamp Rand uses the low 24 bits of xorshift32.
    return static_cast<float>(MapHash::Next(state) & 0x00ffffffu) * (1.f / 16777216.f);
}

// The odds of an Auto lamp by tier: steady, stutter, failing, dead; the rest are dim. With steady lamps most of them burn.
inline ModuleLamp AutoMode(float roll, int tier, bool steadyLamps = false) {
    constexpr float rawOdds[5][4] = {
        { .62f, .20f, .10f, .05f }, { .57f, .21f, .12f, .06f }, { .52f, .22f, .14f, .08f },
        { .46f, .24f, .16f, .10f }, { .40f, .25f, .18f, .12f },
    };
    constexpr float steadyOdds[5][4] = {
        { .84f, .05f, .04f, .03f }, { .80f, .06f, .05f, .04f }, { .75f, .08f, .06f, .06f },
        { .70f, .10f, .08f, .07f }, { .64f, .12f, .10f, .09f },
    };
    const auto& odds = (steadyLamps ? steadyOdds : rawOdds)[std::clamp(tier, 1, 5) - 1];
    const float steady = odds[0] + std::max(0.f, odds[1] - .20f) + std::max(0.f, odds[2] - .12f);
    const float stutter = steady + std::min(odds[1], .20f);
    const float failing = stutter + std::min(odds[2], .12f);
    const float dead = failing + odds[3];
    if (roll < steady) return ModuleLamp::Steady;
    if (roll < stutter) return ModuleLamp::Stutter;
    if (roll < failing) return ModuleLamp::Failing;
    if (roll < dead) return ModuleLamp::Dead;
    return ModuleLamp::Dim;
}

inline float BaseWave(ModuleLamp mode, float time) {
    switch (mode) {
    case ModuleLamp::Steady: return .98f + .02f * std::sin(time * 110.f);
    case ModuleLamp::Dim: return .42f + .03f * std::sin(time * 90.f);
    case ModuleLamp::Stutter: return .97f + .03f * std::sin(time * 120.f);
    case ModuleLamp::Failing: {
        const float wave = .5f + .5f * std::sin(time * 3.1f) * (.7f + .3f * std::sin(time * 1.27f));
        return .25f + .45f * wave;
    }
    default: return 0.f;
    }
}

// FrontRoomsMapWorld.SteadyLevel: a lamp without its temper. A dead one burns dim too: only the Relay puts lamps out.
inline float SteadyLevel(ModuleLamp mode) {
    if (mode == ModuleLamp::Off) return 0.f;
    return mode == ModuleLamp::Dead || mode == ModuleLamp::Dim ? .42f : 1.f;
}

inline State Roll(std::int32_t seed, GridCoord cell, int tier, ModuleLamp authored, bool steadyLamps = false) {
    State state;
    state.rng = MapHash::Hash(seed, cell.x, cell.y, 211) | 1u;
    const ModuleLamp rolled = AutoMode(Rand(state.rng), tier, steadyLamps);
    state.mode = authored == ModuleLamp::Auto ? rolled : authored;
    state.phase = Rand(state.rng) * 50.f;
    state.nextEvent = 2.f + Rand(state.rng) * 14.f;
    state.steady = steadyLamps;
    state.level = steadyLamps ? SteadyLevel(state.mode) : BaseWave(state.mode, state.phase);
    return state;
}

inline float Lerp(float a, float b, float t) {
    return a + (b - a) * std::clamp(t, 0.f, 1.f);
}

inline float Smooth01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline float ReducedSag(float t, float until) {
    const float duration = ReducedFlashingEnvelopeSeconds;
    const float down = Smooth01(t / duration);
    const float back = Smooth01((t - std::max(until, duration)) / duration);
    return 1.f - (1.f - ReducedAmbientDepth) * down * (1.f - back);
}

struct Dip final {
    float down, hold, up, depth;
};

inline Dip StutterDip(uint32 episodeSeed, int dip) {
    const auto seed = std::bit_cast<std::int32_t>(episodeSeed);
    return {
        Lerp(StutterRampMin, StutterRampMax, MapHash::Unit(MapHash::Hash(seed, 0, 0, 239))),
        Lerp(StutterHoldMin, StutterHoldMax, MapHash::Unit(MapHash::Hash(seed, 0, 1, 239))),
        Lerp(StutterRampMin, StutterRampMax, MapHash::Unit(MapHash::Hash(seed, 0, 2, 239))),
        StutterFloor + StutterFloorSpread * MapHash::Unit(MapHash::Hash(seed, dip, 3, 239)),
    };
}

inline float StutterGain(State& state, float elapsed, bool reduceFlashing) {
    const int count = state.episodeDips;
    if (reduceFlashing) {
        const Dip last = StutterDip(state.episodeSeed, count - 1);
        const float until = (count - 1) * StutterSlot + last.down + last.hold + last.up;
        if (elapsed >= std::max(until, ReducedFlashingEnvelopeSeconds) + ReducedFlashingEnvelopeSeconds) {
            state.episodeDips = 0;
            return 1.f;
        }
        return ReducedSag(elapsed, until);
    }

    const int index = std::min(static_cast<int>(elapsed / StutterSlot), count - 1);
    const float t = elapsed - index * StutterSlot;
    const Dip dip = StutterDip(state.episodeSeed, index);
    if (t >= dip.down + dip.hold + dip.up) {
        if (index == count - 1) state.episodeDips = 0;
        return 1.f;
    }
    if (t < dip.down) return Lerp(1.f, dip.depth, t / dip.down);
    if (t < dip.down + dip.hold) return dip.depth;
    return Lerp(dip.depth, 1.f, (t - dip.down - dip.hold) / dip.up);
}

inline float Stutter(State& state, float base, bool reduceFlashing) {
    if (state.clock >= state.nextEvent && state.eventEnd <= state.clock) {
        state.eventEnd = state.clock + .15f + Rand(state.rng) * .7f;
        state.nextEvent = state.eventEnd + 5.f + Rand(state.rng) * 15.f;
        state.episodeStart = state.clock;
        state.episodeDips = state.eventEnd - state.clock < .5f ? 2 : 3;
        state.episodeSeed = state.rng;
    }
    state.gain = state.episodeDips == 0 ? 1.f : StutterGain(state, state.clock - state.episodeStart, reduceFlashing);
    return base * state.gain;
}

inline float Failing(State& state, float base, bool reduceFlashing, bool wantsDropout) {
    if (state.dropping) {
        if (!wantsDropout && state.clock - state.dropStart >= FailingHoldMin) {
            state.dropping = false;
            state.dropEnd = state.clock;
        }
    } else if (wantsDropout && state.clock - state.dropEnd >= FailingGap) {
        state.dropping = true;
        state.dropStart = state.clock;
    }

    if (!reduceFlashing) state.gain = state.dropping ? .05f : 1.f;
    else if (state.dropping) state.gain = ReducedSag(state.clock - state.dropStart, std::numeric_limits<float>::infinity());
    else if (state.dropStart == NegativeInfinity) state.gain = 1.f;
    else {
        const float until = state.dropEnd - state.dropStart;
        const float elapsed = state.clock - state.dropStart;
        state.gain = elapsed < std::max(until, ReducedFlashingEnvelopeSeconds) + ReducedFlashingEnvelopeSeconds
            ? ReducedSag(elapsed, until) : 1.f;
    }
    return base * state.gain;
}

inline float DeadBlink(State& state, bool reduceFlashing) {
    if (state.clock >= state.nextEvent && state.eventEnd <= state.clock) {
        state.eventEnd = state.clock + .06f + Rand(state.rng) * .12f;
        state.nextEvent = state.eventEnd + 8.f + Rand(state.rng) * 20.f;
        state.strikeShown = !state.ambientHold && state.clock - state.lastStrike >= DeadStrikeGap;
        if (state.strikeShown) state.lastStrike = state.clock;
    }
    return state.clock < state.eventEnd && !reduceFlashing && state.strikeShown && !state.ambientHold ? .8f : 0.f;
}

// FrontRoomsMapWorld.Level.
inline float Advance(State& state, float deltaSeconds, bool reduceFlashing) {
    state.clock += deltaSeconds;
    if (state.steady) return state.level = SteadyLevel(state.mode);
    const float time = state.clock + state.phase;
    const float base = BaseWave(state.mode, time);
    switch (state.mode) {
    case ModuleLamp::Stutter:
        state.level = state.flash.Apply(Stutter(state, base, reduceFlashing), state.clock);
        break;
    case ModuleLamp::Failing:
        state.level = state.flash.Apply(Failing(state, base, reduceFlashing,
            UnityPerlin(time * 1.4f, state.phase) > .72f), state.clock);
        break;
    case ModuleLamp::Dead:
        state.level = state.flash.Apply(DeadBlink(state, reduceFlashing), state.clock);
        break;
    default:
        state.level = base;
        break;
    }
    return state.level;
}

}  // namespace frontrooms::migration::lamps
