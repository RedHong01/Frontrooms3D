#pragma once

#include "FrontRoomsPoolWallBox.hpp"

#include <array>
#include <cstddef>

namespace frontrooms::migration::sp1_wall_lamps {
namespace Hid = pool_wall_box;

struct LampSpec {
    ModuleLamp mode;
    float drift;
};

// Original SP1 Unity 6000.6.3f1 at 2472238a. Observations in source request order.
// Report SHA256 09255EE99D05C8E146D4D6503C833EDDAB9D666A4652CB28095C1FCDA70FE66E.
inline constexpr std::array Lamps{
    LampSpec{ModuleLamp::Failing,  .1929808557f},
    LampSpec{ModuleLamp::Steady,  -.9315785170f},
    LampSpec{ModuleLamp::Steady,   .3940032125f},
    LampSpec{ModuleLamp::Steady,  -.4927595854f},
    LampSpec{ModuleLamp::Steady,  -.1205310151f},
    LampSpec{ModuleLamp::Stutter, -.1674067229f},
    LampSpec{ModuleLamp::Steady,   .4019989371f},
    LampSpec{ModuleLamp::Steady,   .3312276006f},
    LampSpec{ModuleLamp::Steady,  -.3159380555f},
    LampSpec{ModuleLamp::Steady,  -.3713282943f},
};
inline constexpr float DipLine = .6f;
inline constexpr float DipDuration = 1.2f;

class State {
public:
    bool IsToday() const { return today; }

    bool SelectAssets(bool selectToday) {
        if (today == selectToday) return false;
        today = selectToday;
        if (!today) {
            // Unity rebuilds each bulb at full temperature without clearing the district's line deadline.
            for (std::size_t i = 0; i < Lamps.size(); ++i) {
                arcs[i] = Hid::Lit(Lamps[i].drift);
                outputs[i] = Hid::Advance(arcs[i], Lamps[i].mode, 1.f, 0.f);
            }
        }
        return true;
    }

    bool Home(float now, bool shift) {
        if (today || shift) return false;
        dipUntil = now + DipDuration;
        return true;
    }

    float Mains(float now) const { return now < dipUntil ? DipLine : 1.f; }

    void Tick(float now, float seconds, bool gameModes = true) {
        TickWithMains(Mains(now), seconds, gameModes);
    }

    void TickWithMains(float line, float seconds, bool gameModes) {
        if (today) return;
        for (std::size_t i = 0; i < Lamps.size(); ++i)
            outputs[i] = Hid::Advance(arcs[i], gameModes ? Lamps[i].mode : ModuleLamp::Steady, line, seconds);
    }

    void RestoreArc(std::size_t i, const Hid::HidState& arc, const Hid::HidOutput& published) {
        arcs[i] = arc;
        outputs[i] = published;
    }

    const Hid::HidOutput& Output(std::size_t i) const { return outputs[i]; }
    const Hid::HidState& Arc(std::size_t i) const { return arcs[i]; }

private:
    std::array<Hid::HidState, Lamps.size()> arcs{};
    std::array<Hid::HidOutput, Lamps.size()> outputs{};
    float dipUntil = -1.f;
    bool today = true;
};
} // namespace frontrooms::migration::sp1_wall_lamps
