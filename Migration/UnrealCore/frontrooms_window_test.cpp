#include "FrontRoomsWindow.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void Near(float actual, float expected, const char* message) {
    Check(std::abs(actual - expected) < 1e-5f, message);
}

void CheckGlass() {
    WindowRest window = InitialWindowRest(20656951, {-17, 13}, {-17, 14});
    Check(window.seed == MapHash::Hash(20656951, -134640, 102961, 307), "Unity canonical glass seed");
    Near(window.rotation, MapHash::Unit(window.seed) * 360.f, "Unity glass rotation from seed");
    BeginWindowStrike(window, -2.f, 4.f, -1.f);
    Near(window.impactAcross, -.4835f, "first hit clamps from the left frame");
    Near(window.impactUp, 1.7835f, "first hit clamps from the head");
    Check(window.strikeSide == 1, "negative-side player directs shards into the positive side");

    const auto first = AdvanceWindow(window, WindowTarget::Pane, .35f - 1e-6f, true, true);
    Check(window.stage == 1 && first.eventCount == 1 && first.events[0] == WindowEvent::FirstCrack,
        "a float step can arrive a hair short of the first beat");
    Check(!window.IsOpen() && window.HasProgress(), "cracked glass still blocks the opening");

    WindowRest reload = window;
    BeginWindowStrike(reload, .20f, .61f, 1.f);
    Near(reload.impactAcross, window.impactAcross, "first impact survives a rebuild and a change of sides");
    Near(reload.impactUp, window.impactUp, "first impact height survives");
    Check(reload.strikeSide == -1, "last strike side updates for the shatter");

    const auto completed = AdvanceWindow(reload, WindowTarget::Pane, .75f, true, true);
    Check(completed.eventCount == 3 && completed.events[0] == WindowEvent::SecondCrack &&
        completed.events[1] == WindowEvent::FoilTripped && completed.events[2] == WindowEvent::Shattered,
        "a large step delivers second crack and foil trip before the shatter");
    Check(reload.stage == 3 && reload.IsOpen() && reload.foilTripped && !reload.pried,
        "foiled shatter produces a permanently open broken window");
    Check(AdvanceWindow(reload, WindowTarget::Pane, 1.f, true, true).eventCount == 0,
        "a retired or restarted broken window cannot trigger its foil twice");

    WindowRest largeStep;
    const auto both = AdvanceWindow(largeStep, WindowTarget::Pane, 1.f, false, true);
    Check(both.eventCount == 4 && both.events[0] == WindowEvent::FirstCrack &&
        both.events[1] == WindowEvent::SecondCrack && both.events[2] == WindowEvent::FoilTripped &&
        both.events[3] == WindowEvent::Shattered, "both cracks fire in order across a skipped beat");

    WindowRest zeroProgress;
    BeginWindowStrike(zeroProgress, -.1f, .9f, -1.f);
    BeginWindowStrike(zeroProgress, .2f, 1.3f, 1.f);
    Near(zeroProgress.impactAcross, .2f, "before any actual hold a new strike can choose a new impact");
}

void CheckSash() {
    WindowRest window;
    const auto off = AdvanceWindow(window, WindowTarget::Latch, 4.f, false, false);
    Check(off.eventCount == 0 && window.latchHold == 0.f, "latch disabled by profile");
    AdvanceWindow(window, WindowTarget::Pane, .36f, true, true);
    int commits = 0;
    for (int frame = 1; frame <= 240; ++frame) {
        if (frame == 110) window = WindowRest(window);
        const auto result = AdvanceWindow(window, WindowTarget::FoiledLatch, 1.f / 60.f, true, true);
        if (!result.eventCount) continue;
        Check(frame == 240 && result.eventCount == 2 &&
            result.events[0] == WindowEvent::FoilTripped && result.events[1] == WindowEvent::Pried,
            "source 240-frame pry threshold and event order");
        ++commits;
    }
    Check(commits == 1 && window.IsOpen() && window.pried && window.stage == 1 && window.latchHold == 0.f,
        "pry removes the latch and keeps the cracked glass record");
    Near(window.paneHold, .36f, "prying leaves the glass hold unchanged");
    Check(AdvanceWindow(window, WindowTarget::FoiledLatch, .25f, true, true).eventCount == 0,
        "pried windows cannot trigger again");
}

void CheckControls() {
    WindowInput input;
    Check(input.Step(WindowTarget::Pane, false, false, true, .25f, 0.0) == 0.f,
        "E already held on an old target does not arm a new pane");
    Near(input.Step(WindowTarget::Pane, false, true, true, .25f, .25), .25f,
        "fresh press begins hold");
    input.Release();
    Check(input.Step(WindowTarget::Latch, false, false, true, .25f, .5) == 0.f,
        "detaching the window releases the old press");

    WindowRest window;
    for (int frame = 0; frame < 80; ++frame) {
        const auto step = input.Step(WindowTarget::Pane, true, frame == 0 || frame == 20 || frame == 40,
            false, 1.f / 60.f, static_cast<double>(frame) / 60.0);
        AdvanceWindow(window, WindowTarget::Pane, step, false, false);
        if (frame < 59) Check(!window.IsOpen(), "taps do not skip the elapsed hold");
    }
    Check(window.IsOpen(), "three accepted taps bank enough to break the glass");
    WindowInput pry;
    Near(pry.Step(WindowTarget::Latch, true, true, false, 2.f, 0.0), 1.4f, "same tap share for latch");
    Near(pry.Step(WindowTarget::Latch, true, true, false, 2.f, .1), 0.f, "tap cooldown remains shared");
}

void CheckVault() {
    Check(!WindowVaultEnd(false, false, -.2f, 0.f, 1.f, 0.f), "cannot cross intact glass");
    Check(!WindowVaultEnd(true, false, -.951f, 0.f, 1.f, 0.f), "95 cm approach limit");
    Check(!WindowVaultEnd(true, false, -.2f, .451f, 1.f, 0.f), "45 cm lateral limit");
    Check(!WindowVaultEnd(true, false, -.2f, 0.f, -.5f, 1.f), "must move through the window");
    Check(!WindowVaultEnd(true, false, -.2f, 0.f, .45f, 1.f), "must face mostly into the window");
    Check(!WindowVaultEnd(true, false, -.2f, 0.f, .3f, 0.f), "walking input has a minimum magnitude");
    Near(WindowVaultEnd(true, false, -.95f, .45f, 1.f, 0.f).value(), .75f, "negative-side approach");
    Near(WindowVaultEnd(true, true, .95f, -.45f, -1.f, 0.f).value(), -.75f, "positive-side approach");

    const auto middle = SampleWindowVault(.3f);
    Near(middle.blend, .5f, "smooth crossing midpoint");
    Near(middle.lift, .35f, "sill clearance");
    Near(middle.duck, .55f, "camera ducks under the head");
    Check(!middle.finished, "six tenths of a second to finish");
    const auto finish = SampleWindowVault(.6f);
    Check(finish.finished && finish.blend == 1.f && finish.lift == 0.f && finish.duck == 0.f,
        "landing restores feet and camera height");
}

}  // namespace

int main() {
    try {
        CheckGlass();
        CheckSash();
        CheckControls();
        CheckVault();
        std::cout << "Window glass, sash, taps, and vault checks passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
