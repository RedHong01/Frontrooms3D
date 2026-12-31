#include "FrontRoomsRelayLens.hpp"

#include <cassert>
#include <iostream>

using namespace frontrooms::migration::relay;

// The standby in the dark, as FrontRoomsRelayRigTests.L5Shed measures it in the original.
int main() {
    constexpr float Frame = 1.f / 60.f;
    for (const bool reduced : {false, true})
        for (const LensMotion motion : {LensMotion::IdleListen, LensMotion::Search}) {
            Lens lens;
            lens.Reset();
            for (int i = 0; i < 120; ++i) lens.Tick(Frame, motion, reduced);
            assert(std::abs(lens.Level() - Lens::Standby) < .002f);

            float up = -1.f, highest = 0.f;
            for (int i = 0; i < 180; ++i) {
                lens.Tick(Frame, motion, reduced, true, true);
                highest = std::max(highest, lens.Level());
                if (up < 0.f && lens.Level() >= Lens::DarkStandby - .002f) up = (i + 1) * Frame;
            }
            assert(std::abs(lens.Level() - Lens::DarkStandby) < .002f && highest <= Lens::DarkStandby + 1e-4f);
            assert(lens.TransitionsInWindow() == 0);

            float down = -1.f;
            for (int i = 0; i < 180; ++i) {
                lens.Tick(Frame, motion, reduced);
                if (down < 0.f && lens.Level() <= Lens::Standby + .002f) down = (i + 1) * Frame;
            }
            assert(up > .75f && up < (reduced ? 2.f : .87f));
            assert(down > .95f && down < (reduced ? 2.2f : 1.07f));
            std::cout << (motion == LensMotion::Search ? "search" : "listen") << (reduced ? ", reduced flashing" : "") << ": up in " << up
                      << " s, back in " << down << " s\n";
        }

    // Every other state keeps its own level.
    for (const auto& [motion, level] : {std::pair{LensMotion::Walk, Lens::WalkLevel}, std::pair{LensMotion::Run, Lens::Full},
             std::pair{LensMotion::BreakDoor, Lens::Full}}) {
        Lens lens;
        lens.Reset();
        for (int i = 0; i < 240; ++i) lens.Tick(Frame, motion, false, true, true);
        assert(std::abs(lens.Level() - level) < .005f);
    }

    // A search that begins in the dark strikes its three attempts from the higher standby and comes back to it.
    Lens lens;
    lens.Reset();
    for (int i = 0; i < 90; ++i) lens.Tick(Frame, LensMotion::Search, false, true, true);
    for (int snap = 0; snap < 3; ++snap) {
        lens.SearchSnap(false);
        for (int i = 0; i < 20; ++i) lens.Tick(Frame, LensMotion::Search, false, true, true);
    }
    for (int i = 0; i < 120; ++i) lens.Tick(Frame, LensMotion::Search, false, true, true);
    assert(std::abs(lens.Level() - Lens::DarkStandby) < .002f);
    std::cout << "FrontRooms relay lens test: PASS\n";
    return 0;
}
