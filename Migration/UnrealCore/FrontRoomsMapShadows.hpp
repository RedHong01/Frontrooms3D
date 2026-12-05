#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <unordered_map>
#include <vector>

namespace frontrooms::migration::map_shadows {

using FixtureId = std::uint64_t;

struct Settings final {
    int capacity = 16;
    float radiusMetres = 9.f;
};

struct Sample final {
    FixtureId id;
    GridCoord cell;
    float distanceMetres;
    bool lit;
    bool eligible = true;
    bool forced = false;
    bool hasLight = true;
    bool visited = true;
};

struct Selection final {
    float share = 0.f;
    float strength = 1.f;
    bool wanted = false;
    bool castsShadow = false;
};

struct DirectPower final {
    float bare;
    float shadowed;
};

// URP's LerpWhiteTo(visibility, strength), using two otherwise identical local emitters.
constexpr DirectPower SplitIntensity(float total, float shadowStrength) {
    const float shadowed = total * shadowStrength;
    return {total - shadowed, shadowed};
}

// FrontRoomsMapWorld.ShadowSeen/PickShadows. One id per live fixture instance.
// Include retained but unvisited fixtures with visited=false. Omit destroyed fixtures.
class Picker final {
public:
    Picker() = default;
    Picker(const Picker&) = delete;
    Picker& operator=(const Picker&) = delete;

    void Tick(float seconds, std::span<const Sample> samples, Settings settings = {}) {
        clock_ += seconds;
        candidates_.clear();
        leaving_.clear();
        for (auto& item : states_) {
            item.second.retained = false;
            item.second.visited = false;
            item.second.candidate = false;
        }
        for (const Sample& sample : samples) {
            State& state = states_[sample.id];
            state.retained = true;
            state.hasLight = sample.hasLight;
            state.visited = state.hasLight && sample.visited;
            if (state.forced && !sample.forced && state.hasLight && state.selection.castsShadow) {
                // RefreshForcedShadows hands an active caster back to the nearest pick.
                state.selection.share = 1.f;
                state.selection.wanted = false;
                if (std::find(held_.begin(), held_.end(), &state) == held_.end()) held_.push_back(&state);
            }
            state.forced = sample.forced;
            if (!state.visited) continue;

            state.justLit = sample.lit && !state.lit;
            state.lit = sample.lit;
            if (state.lit) state.litAt = clock_;
            if (state.forced || !state.lit) SetShadow(state, state.forced && state.lit);
            if (!sample.eligible || state.forced || sample.distanceMetres >= settings.radiusMetres ||
                clock_ - state.litAt >= KeepSeconds) continue;

            state.candidate = true;
            const float score = sample.distanceMetres - (state.selection.wanted ? HoldMetres : 0.f);
            candidates_.push_back({&state, sample.cell, score});
        }

        for (State* state : held_) {
            if (state->candidate) continue;
            state->selection.wanted = false;
            if (!state->visited || state->forced || !state->lit) {
                state->selection.share = 0.f;
                if (state->hasLight && !state->forced) SetShadow(*state, false);
                continue;
            }
            leaving_.push_back(state);
        }
        std::stable_sort(candidates_.begin(), candidates_.end(), [](const Candidate& a, const Candidate& b) {
            if (a.score != b.score) return a.score < b.score;
            if (a.cell.x != b.cell.x) return a.cell.x < b.cell.x;
            return a.cell.y < b.cell.y;
        });
        held_.clear();
        const float step = seconds / FadeSeconds;
        int kept = 0;
        int rank = 0;
        for (const Candidate& candidate : candidates_) {
            candidate.state->selection.wanted = rank++ < settings.capacity;
            Advance(*candidate.state, step, settings.capacity, kept);
        }
        for (State* state : leaving_) Advance(*state, step, settings.capacity, kept);
        std::erase_if(states_, [](const auto& item) { return !item.second.retained; });
    }

    // Share and last renderer writes for a retained identity.
    const Selection* Find(FixtureId id) const {
        const auto found = states_.find(id);
        return found == states_.end() ? nullptr : &found->second.selection;
    }

private:
    static constexpr int FadeSlack = 4;
    static constexpr float FadeSeconds = .5f;
    static constexpr float HoldMetres = 1.5f;
    static constexpr float KeepSeconds = .75f;

    struct State final {
        Selection selection;
        float litAt = -std::numeric_limits<float>::infinity();
        bool lit = false;
        bool justLit = false;
        bool forced = false;
        bool retained = false;
        bool hasLight = false;
        bool visited = false;
        bool candidate = false;
    };

    struct Candidate final {
        State* state;
        GridCoord cell;
        float score;
    };

    static void SetShadow(State& state, bool cast, float strength = 1.f) {
        state.selection.castsShadow = cast;
        if (std::abs(state.selection.strength - strength) > 1.e-4f)
            state.selection.strength = strength;
    }

    void Advance(State& state, float step, int capacity, int& kept) {
        Selection& selection = state.selection;
        const float target = selection.wanted ? 1.f : 0.f;
        const float remaining = target - selection.share;
        if (state.justLit || std::abs(remaining) <= step) selection.share = target;
        else selection.share += std::copysign(step, remaining);
        if (selection.share > 0.f && ++kept > capacity + FadeSlack) selection.share = 0.f;

        const bool cast = state.lit && selection.share > 0.f;
        SetShadow(state, cast, cast ? selection.share : 1.f);
        if (selection.share > 0.f || selection.wanted) held_.push_back(&state);
    }

    std::unordered_map<FixtureId, State> states_;
    std::vector<Candidate> candidates_;
    std::vector<State*> held_;
    std::vector<State*> leaving_;
    float clock_ = 0.f;
};

} // namespace frontrooms::migration::map_shadows
