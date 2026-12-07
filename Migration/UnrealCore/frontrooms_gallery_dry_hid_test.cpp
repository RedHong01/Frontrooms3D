#include "FrontRoomsGalleryDryHid.hpp"

#include <cstdlib>
#include <iostream>

namespace test = frontrooms::migration::gallery_dry_hid;
using frontrooms::migration::ModuleLamp;

static void Check(bool result, const char* what) {
    if (result) return;
    std::cerr << what << '\n';
    std::exit(1);
}

static bool Same(const test::LampSnapshot& a, const test::LampSnapshot& b) {
    return a.arc.arc == b.arc.arc && a.arc.warm == b.arc.warm && a.arc.cool == b.arc.cool &&
        a.arc.drift == b.arc.drift && a.arc.cycle == b.arc.cycle &&
        a.published.level == b.published.level && a.published.tint == b.published.tint;
}

int main() {
    using enum test::District;
    using enum test::Entry;
    constexpr auto New = test::SourceSignature(true);
    constexpr auto Today = test::SourceSignature(false, 3, true, true);
    static_assert(New.value == 1 && Today.value == 0);
    static_assert(test::SourceSignature(true, 3, true, true).value == 55);
    constexpr test::LampId first{4}, other{11};
    test::Session session;

    auto lamp = test::LampSnapshot{test::hid::Lit(.12f), {1.f, {1.f, .9f, .8f}}};
    auto failing = test::LampSnapshot{test::hid::Lit(-.24f), {.95f, {.9f, 1.f, .95f}}};
    failing.arc.cycle = .2f;
    const auto step = [&](test::District district, test::LampSnapshot& value, float dt,
        ModuleLamp mode = ModuleLamp::Steady) {
        const auto frame = session.TickFor(district, dt);
        if (frame) value.published = test::hid::Advance(value.arc, mode, frame->mains, frame->deltaSeconds);
        return frame;
    };

    session.EnterWorld(Fresh, Well, 100.);
    session.SelectBuild(Well, New);
    Check(!session.Home(Well, true), "Shift Home cannot schedule a dip.");
    Check(session.Home(Well, false), "An active NEW district accepts Home.");
    session.ObserveWorldTime(100.25);
    const auto firstDrop = step(Well, lamp, .25f);
    Check(firstDrop && firstDrop->mains == .6f && lamp.arc.cool == 7.75f &&
        lamp.published.level == .15f, "The active frame advances the original HID drop and quartz leg.");
    Check(session.SaveLamp(Well, first, lamp) && session.SaveLamp(Well, other, failing),
        "Separate fixture IDs save independent states and published output.");
    Check(!session.SaveLamp(Slide, first, lamp), "Inactive and unbuilt districts cannot overwrite a snapshot.");
    session.LeaveWorld();

    session.EnterWorld(ContinueGallery, std::nullopt, 5.);
    session.ObserveWorldTime(5.5);
    const auto asleep = lamp;
    Check(!step(Well, lamp, .5f) && Same(lamp, asleep),
        "Hub advances the absolute clock without aging an inactive district's HID.");
    session.LeaveWorld();
    session.EnterWorld(ContinueGallery, Well, 300.);
    session.SelectBuild(Well, New);
    Check(session.RestoreLamp(Well, first) && Same(*session.RestoreLamp(Well, first), asleep) &&
        session.RestoreLamp(Well, other) && Same(*session.RestoreLamp(Well, other), failing),
        "A return to the unchanged district restores every raw and published field by stable lamp ID.");
    Check(!session.RestoreLamp(Well, {99}) && !session.RestoreLamp(PoolTerrain, first),
        "Missing fixture IDs and other districts never steal a saved state.");
    Check(session.TickFor(Well, 0.f)->mains == .6f, "A rapid return sees the initial absolute cutoff.");
    session.ObserveWorldTime(300.5);
    const auto resumed = step(Well, lamp, .5f);
    Check(resumed && resumed->mains == 1.f && lamp.arc.cool == 7.25f,
        "Time spent away expires the line without catch-up to the sleeping arc.");

    Check(session.Home(Well, false), "A later active Home replaces the deadline.");
    session.LeaveWorld();
    session.EnterWorld(ContinueGallery, Slide, 0.);
    session.SelectBuild(Slide, New);
    Check(session.TickFor(Slide, 0.f)->mains == 1.f && !session.RestoreLamp(Slide, first),
        "A different district starts at normal mains with its own lamp identities.");
    Check(session.Home(Slide, false) && session.TickFor(Slide, 0.f)->mains == .6f,
        "A second district can replace the source's single active dip.");
    session.LeaveWorld();
    session.EnterWorld(ContinueGallery, Well, 2.);
    session.SelectBuild(Well, New);
    Check(session.TickFor(Well, 0.f)->mains == 1.f, "The replaced dip never reappears in its first district.");
    Check(session.Home(Well, false), "The returning NEW district may dip without modifying snapshots.");
    session.SelectBuild(Well, Today);
    Check(!session.Home(Well, false) && !session.RestoreLamp(Well, first) && !session.TickFor(Well, .1f),
        "A real TODAY rebuild forgets the old lamps without advancing a dry HID or accepting Home.");
    session.SelectBuild(Well, New);
    Check(!session.RestoreLamp(Well, first) && session.TickFor(Well, 0.f)->mains == .6f,
        "Rebuilding back to NEW cannot resurrect a fixture but keeps the source's single line deadline.");
    Check(session.SaveLamp(Well, first, lamp), "The refreshed build can save fixture state.");
    session.SelectBuild(Well, test::SourceSignature(true, 1));
    Check(!session.RestoreLamp(Well, first), "An authored geometry ask also rebuilds fixture state.");

    Check(session.SaveLamp(Well, first, lamp), "The active recorded state exists before starting a fresh session.");
    session.EnterWorld(Fresh, Well, 1000.);
    session.SelectBuild(Well, New);
    Check(!session.RestoreLamp(Well, first) && session.TickFor(Well, 0.f)->mains == 1.f,
        "Fresh standalone entries never inherit the previous gallery's fixture state or dip.");
    session.EnterWorld(Fresh, Well, 0.);
    session.SelectBuild(Well, New);
    Check(session.Home(Well, false), "A new session can schedule its own independent dip.");
    session.ObserveWorldTime(1.199);
    session.ObserveWorldTime(1.199);
    session.ObserveWorldTime(1.);
    Check(session.TickFor(Well, 0.f)->mains == .6f,
        "Repeated or stale observations cannot advance the game deadline while paused.");
    session.ObserveWorldTime(1.2);
    Check(session.TickFor(Well, 0.f)->mains == 1.f, "The dip ends exactly at the cutoff.");
    std::cout << "Dry HID Gallery session: active and sleeping clocks, complete per-fixture snapshots, single cutoff, true rebuilds, fresh standalone.\n";
}
