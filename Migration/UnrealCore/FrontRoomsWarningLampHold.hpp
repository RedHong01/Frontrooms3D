#pragma once

#include "FrontRoomsLampTiming.hpp"

#include <optional>

namespace frontrooms::migration::lamps {

// M1's cell-persistent held look. Its timing is applied before the fixture's ambient simulation tick.
struct WarningLampHold final {
    ModuleLamp look = ModuleLamp::Steady;
    float weight = 0.f, source = 0.f, from = 0.f;
    float inSeconds = .3f, outSeconds = 1.2f, delay = 0.f, quiet = 0.f;
    bool active = false, releasing = false;

    void Start(ModuleLamp target, float seconds, bool reduced, std::optional<float> fixtureBase) {
        if (!active) {
            active = true;
            look = target == ModuleLamp::Dim ? ModuleLamp::Dim : ModuleLamp::Steady;
            weight = source = fixtureBase.has_value() ? 0.f : 1.f;
            from = fixtureBase.value_or(0.f);
        }
        inSeconds = std::max(seconds, reduced ? ReducedFlashingEnvelopeSeconds : 1e-3f);
        releasing = false;
        delay = quiet = 0.f;
    }

    void Release(float wait, float seconds) {
        if (!active || releasing) return;
        releasing = true;
        delay = std::max(0.f, wait);
        outSeconds = std::max(1.f, seconds);
        quiet = 0.f;
    }

    void Advance(float dt, const State* fixture) {
        if (!active || dt <= 0.f) return;
        if (!releasing || delay > 0.f) {
            if (releasing) delay -= dt;
            weight = std::min(1.f, weight + dt / inSeconds);
            if (weight >= 1.f) source = 1.f;
            return;
        }
        weight = std::max(0.f, weight - dt / outSeconds);
        source = std::min(1.f, source + dt / outSeconds);
        if (weight > 0.f || source < 1.f) return;
        quiet += dt;
        if (quiet < .7f) return;
        if (fixture && fixture->mode == ModuleLamp::Stutter && fixture->episodeDips != 0) return;
        if (fixture && fixture->mode == ModuleLamp::Failing && (fixture->dropping || fixture->gain != 1.f)) return;
        active = false;
    }
};

// Uses the same ambient RNG/events and limiter while the held lamp shows Steady or Dim.
inline float AdvanceWithWarningHold(State& state, float dt, bool reduced, const WarningLampHold* hold) {
    if (state.steady || !hold || !hold->active || (state.mode != ModuleLamp::Stutter && state.mode != ModuleLamp::Failing))
        return Advance(state, dt, reduced);

    state.clock += dt;
    const float time = state.clock + state.phase;
    const float own = BaseWave(state.mode, time);
    if (state.mode == ModuleLamp::Stutter) Stutter(state, own, reduced);
    else Failing(state, own, reduced, UnityPerlin(time * 1.4f, state.phase) > .72f);
    const float look = BaseWave(hold->look, time);
    const float source = hold->source >= 1.f ? own : Lerp(hold->from, own, hold->source);
    state.level = state.flash.Apply(hold->weight >= 1.f ? look : Lerp(source, look, hold->weight), state.clock);
    return state.level;
}

} // namespace frontrooms::migration::lamps
