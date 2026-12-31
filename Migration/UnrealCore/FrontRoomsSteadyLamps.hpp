#pragma once

#include "FrontRoomsLampTiming.hpp"
#include "FrontRoomsWarnLookLamps.hpp"

#include <cstdlib>
#include <map>
#include <utility>

namespace frontrooms::migration::lamps {

// Deals a floor's lamps while only the Relay makes them flicker: steady lamps at their own odds, and decay that is single
// (FrontRoomsMapWorld.SingleDecay). An Auto lamp's Dead is decided once a floor: beside a cell already decided Dead it burns
// Steady instead, and the decision holds through rebuilds, whatever tier a rebuild rolls at. Authored lamps keep their mode.
class SteadyDealer final {
public:
    State Deal(std::int32_t seed, GridCoord cell, int tier, ModuleLamp authored) {
        State lamp = Roll(seed, cell, tier, authored, true);
        if (authored != ModuleLamp::Auto) return lamp;
        lamp.mode = Decide(cell, lamp.mode);
        lamp.level = SteadyLevel(lamp.mode);
        return lamp;
    }

    void Clear() { dead_.clear(); }

private:
    std::map<std::pair<std::int32_t, std::int32_t>, bool> dead_;

    bool IsDead(std::int32_t x, std::int32_t y) const {
        const auto found = dead_.find({x, y});
        return found != dead_.end() && found->second;
    }

    ModuleLamp Decide(GridCoord cell, ModuleLamp rolled) {
        const auto known = dead_.find({cell.x, cell.y});
        if (known != dead_.end() && known->second) return ModuleLamp::Dead;
        if (rolled != ModuleLamp::Dead) return rolled;
        if (known != dead_.end()) return ModuleLamp::Steady;
        const bool alone = !IsDead(cell.x + 1, cell.y) && !IsDead(cell.x - 1, cell.y) &&
            !IsDead(cell.x, cell.y + 1) && !IsDead(cell.x, cell.y - 1);
        dead_[{cell.x, cell.y}] = alone;
        return alone ? ModuleLamp::Dead : ModuleLamp::Steady;
    }
};

// The lamps in the 5 x 5 cells round the EXIT's front cell burn steady for the floor, whatever they were dealt
// (FrontRoomsMapWorld.HoldExitLamps). A cell without a lamp stays without one.
inline bool HeldAtExit(GridCoord cell, GridCoord front) {
    return std::abs(cell.x - front.x) <= 2 && std::abs(cell.y - front.y) <= 2;
}

// What a lamp tells the player now.
enum class LampMeaning : std::uint8_t {
    None,      // No lamp hangs here, or its cell is not loaded.
    Steady,    // Burns at its full level.
    Dim,       // Burns low, for the whole floor.
    Relay,     // Flickers or sinks because the Relay is near, or was a moment ago.
    Out,       // The Relay put it out. Without steady lamps also one dealt Dead.
    Restless,  // Flickers by itself, as lamps do only without steady lamps.
};

// The state of one lamp: the kind it was dealt, what it means, and how bright it is now (0 to 1).
struct LampNow final {
    ModuleLamp kind = ModuleLamp::Off;
    LampMeaning meaning = LampMeaning::None;
    float level = 0.f;
};

// `level` is the light the lamp throws, every gain in it; `bulb` is what the Relay does to it, or null; `warned`: a warning
// burst dips it now (never with steady lamps).
inline LampNow ReadLamp(const State& lamp, float level, const WarnBulb* bulb, bool warned) {
    const bool dead = lamp.mode == ModuleLamp::Dead;
    LampNow now{lamp.mode, LampMeaning::Steady, level};
    if ((bulb && bulb->Out()) || (dead && !lamp.steady) || lamp.mode == ModuleLamp::Off) now.meaning = LampMeaning::Out;
    else if ((bulb && bulb->Felt()) || warned) now.meaning = LampMeaning::Relay;
    else if (dead || lamp.mode == ModuleLamp::Dim) now.meaning = LampMeaning::Dim;
    else if (!lamp.steady && lamp.mode != ModuleLamp::Steady) now.meaning = LampMeaning::Restless;
    return now;
}

} // namespace frontrooms::migration::lamps
