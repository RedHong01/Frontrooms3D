#include "FrontRoomsPoolWallBox.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace frontrooms::migration;
using namespace frontrooms::migration::pool_wall_box;

bool Near(float lhs, float rhs) { return std::abs(lhs - rhs) < .00001f; }

int main() {
    // PC_Hall from FrontRoomsPoolModules: 5 × 8 cells, Tall, source soffit and transverse beams.
    constexpr std::array Hall{
        StandIn{StandInKind::Soffit, 7.5f, 1.5f, 0.f, 15.f},
        StandIn{StandInKind::Beam, 7.5f, 6.f, 0.f, 15.f},
        StandIn{StandInKind::Beam, 7.5f, 12.f, 0.f, 15.f},
        StandIn{StandInKind::Beam, 7.5f, 18.f, 0.f, 15.f},
        StandIn{StandInKind::Other, 7.5f, 23.88f, 180.f, 0.f}, // Pace clock
    };
    constexpr Room HallRoom{{-9, 3}, 5, 8, 0.f, MapConstants::CeilingMeters(ZoneHeight::Tall)};
    const auto placements = Plan(HallRoom, Hall, 2554);
    constexpr std::array Stations{4.375f, 9.f, 15.f, 21.125f};
    assert(placements.size() == 8);
    for (std::size_t index = 0; index < Stations.size(); ++index) {
        const auto& left = placements[index];
        const auto& right = placements[index + Stations.size()];
        assert(Near(left.mount[0], .08f) && Near(right.mount[0], 14.92f));
        assert(Near(left.mount[2], Stations[index]) && Near(right.mount[2], Stations[index]));
        assert(Near(left.mount[1], 3.4f) && Near(left.glowCenter[1], 5.398f));
        assert(Near(left.glowScaleXZ, 4.8f));
        assert(left.inward[0] == 1.f && right.inward[0] == -1.f);
        assert(Near(left.up.center[0], .24f) && Near(left.up.center[1], 3.62f));
        assert(Near(left.up.aim[0], .5f) && Near(left.up.aim[1], .8660254f));
        assert(Near(left.bounce.center[0], 1.28f) && Near(left.bounce.center[1], 5.35f));
        assert(left.bounce.aim == (Position{0.f, -1.f, 0.f}));
        assert(left.up.fullOuterConeDegrees == 110.f && left.up.fullInnerConeDegrees == 70.f &&
            left.up.intensity == 7.f && left.up.range == 11.f);
        assert(left.bounce.fullOuterConeDegrees == 170.f && left.bounce.fullInnerConeDegrees == 130.f &&
            left.bounce.intensity == 3.f && left.bounce.range == 8.f);
        assert(left.up.salt == 1 && left.bounce.salt == 3 && right.up.salt == 2 && right.bounce.salt == 4);
        assert(left.cell.x == -9 && right.cell.x == -5 &&
            left.cell.y == HallRoom.origin.y + static_cast<int>(Stations[index] / 3.f));
        assert(left.drift == MapHash::Unit(MapHash::Hash(2554, -36, left.cell.y, 409)) * 2.f - 1.f);
        assert(DefaultMode(2554, left.cell, left.up.salt, 1, ModuleLamp::Off) == ModuleLamp::Steady);
    }

    constexpr std::array Longitudinal{StandIn{StandInKind::Beam, 9.f, 4.f, 0.f, 18.f}};
    const auto wide = Plan({{2, -5}, 6, 4, .25f, 3.8f}, Longitudinal, 7);
    assert(wide.size() == 6 && wide[0].mount == (Position{3.f, .25f + 3.4f, .08f}));
    assert(wide[2].mount[0] == 15.f && Near(wide[3].mount[2], 11.92f));
    assert(Near(wide[0].glowScaleXZ, .72f) && Near(wide[0].bounce.center[1], 3.75f));
    constexpr std::array Rotated{StandIn{StandInKind::Beam, 6.f, 3.f, -270.f, 18.f}};
    assert(ClearBays(12.f, true, Rotated) == (std::vector<float>{2.875f, 9.125f}));
    constexpr std::array Overlap{
        StandIn{StandInKind::Soffit, 4.f, 0.f, 0.f, 2.f},
        StandIn{StandInKind::Beam, 2.f, 0.f, 0.f, 3.f},
        StandIn{StandInKind::Beam, 5.6f, 0.f, 0.f, 0.4f},
    };
    const auto clear = ClearBays(12.f, true, Overlap);
    assert(clear.size() == 1 && Near(clear[0], 8.9f)); // Merge overlap, ignore the two short gaps.
    assert(Plan({{0, 0}, 0, 4, 0.f, 0.f}, {}, 0).empty());

    auto lamp = Lit(-.5f);
    const auto full = Advance(lamp, ModuleLamp::Steady, 1.f, 0.f);
    assert(Near(full.level, 1.f) && Near(full.tint[0], .965f) && Near(full.tint[2], .97f));
    assert(Near(Advance(lamp, ModuleLamp::Dim, 1.f, 0.f).level, .6f));
    assert(Near(Advance(lamp, ModuleLamp::Stutter, .80f, 0.f).level, .384f) && lamp.arc);
    const auto dipped = Advance(lamp, ModuleLamp::Steady, .79f, 1.f);
    assert(!lamp.arc && Near(lamp.cool, 7.f) && Near(dipped.level, .15f) && Near(dipped.tint[2], .55f));
    Advance(lamp, ModuleLamp::Steady, 0.f, 7.f);
    assert(!lamp.arc && lamp.cool == 0.f);
    const auto strike = Advance(lamp, ModuleLamp::Steady, 1.f, 1.f);
    assert(lamp.arc && lamp.warm == 0.f && Near(strike.level, .15f));
    const auto warmed = Advance(lamp, ModuleLamp::Steady, 1.f, 12.f);
    assert(Near(warmed.level, .525f) && Near(warmed.tint[0], .81f * .965f));
    assert(Near(Advance(lamp, ModuleLamp::Steady, 1.f, 12.f).level, 1.f));

    auto failing = Lit(.25f);
    const auto initialCycle = failing.cycle;
    const auto dead = Advance(failing, ModuleLamp::Dead, 0.f, initialCycle);
    assert(dead.level == 0.f && dead.tint == (Color{1.f, 1.f, 1.f}) && failing.cycle == initialCycle);
    Advance(failing, ModuleLamp::Failing, 1.f, initialCycle - 1.f);
    assert(failing.arc && Near(failing.cycle, 1.f));
    const auto cycle = Advance(failing, ModuleLamp::Failing, 1.f, 1.f);
    assert(!failing.arc && Near(failing.cool, 7.f) && Near(cycle.level, .15f) &&
        Near(failing.cycle, CycleAfter(.75f)));
    std::puts("Pool WallBox authored PC_Hall placement and HID pass");
}

