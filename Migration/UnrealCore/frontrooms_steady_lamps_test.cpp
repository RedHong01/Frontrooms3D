#include "FrontRoomsFloorStation.hpp"
#include "FrontRoomsSteadyLamps.hpp"
#include "FrontRoomsWarnLamps.hpp"
#include "FrontRoomsWarningLampHold.hpp"

#include <cassert>
#include <iostream>

using namespace frontrooms::migration;
using namespace frontrooms::migration::lamps;

static constexpr float Dt = 1.f / 60.f, Away = relay::Unreachable;
static constexpr int Seed = 20261001, Side = 40;

// One lamp near the Relay and the clock it plays on.
struct Played {
    WarnBulb bulb{{3, -7}, 10.5f, -19.5f};
    float clock = 0.f;

    template<class See> void For(float seconds, float way, bool reduced, See&& see) {
        for (int frame = static_cast<int>(seconds * 60.f + .5f); frame > 0; --frame) {
            clock += Dt;
            bulb.Tick(way, clock, Dt, reduced);
            see();
        }
    }
    void For(float seconds, float way) { For(seconds, way, false, [] {}); }
};

static void Odds() {
    const auto share = [](ModuleLamp kind, int tier, bool steady) {
        int count = 0;
        for (int y = 0; y < 100; ++y)
            for (int x = 0; x < 100; ++x) count += Roll(Seed, {x, y}, tier, ModuleLamp::Auto, steady).mode == kind;
        return count / 10000.f;
    };
    const auto about = [](float value, float expected) { return std::abs(value - expected) < .015f; };
    assert(about(share(ModuleLamp::Steady, 1, true), .84f) && about(share(ModuleLamp::Stutter, 1, true), .05f));
    assert(about(share(ModuleLamp::Steady, 5, true), .64f) && about(share(ModuleLamp::Dead, 5, true), .09f));
    assert(about(share(ModuleLamp::Steady, 1, false), .62f) && about(share(ModuleLamp::Dim, 1, false), .03f));
}

static void DeadStandAlone() {
    SteadyDealer floor;
    std::vector<ModuleLamp> first;
    const auto deal = [&](int tier) {
        std::vector<ModuleLamp> kinds;
        for (int y = 0; y < Side; ++y)
            for (int x = 0; x < Side; ++x) kinds.push_back(floor.Deal(Seed, {x, y}, tier, ModuleLamp::Auto).mode);
        for (int y = 0; y < Side; ++y)
            for (int x = 0; x < Side; ++x) {
                if (kinds[y * Side + x] != ModuleLamp::Dead) continue;
                assert(x + 1 == Side || kinds[y * Side + x + 1] != ModuleLamp::Dead);
                assert(y + 1 == Side || kinds[(y + 1) * Side + x] != ModuleLamp::Dead);
            }
        return kinds;
    };
    first = deal(5);
    // Rebuilt at another tier, what was dead stays dead; on a new floor nothing of it is remembered.
    const auto again = deal(1);
    int dead = 0;
    for (std::size_t i = 0; i < first.size(); ++i) {
        if (first[i] != ModuleLamp::Dead) continue;
        ++dead;
        assert(again[i] == ModuleLamp::Dead);
        // An authored lamp keeps its mode beside it.
        const GridCoord beside{static_cast<int>(i) % Side + 1, static_cast<int>(i) / Side};
        assert(floor.Deal(Seed, beside, 5, ModuleLamp::Dead).mode == ModuleLamp::Dead);
    }
    assert(dead > 50);
    floor.Clear();
    assert(deal(5) == first);
}

static void NothingFlickersByItself() {
    assert(SteadyLevel(ModuleLamp::Dead) == .42f && SteadyLevel(ModuleLamp::Off) == 0.f);
    for (int mode = static_cast<int>(ModuleLamp::Steady); mode <= static_cast<int>(ModuleLamp::Off); ++mode) {
        const auto kind = static_cast<ModuleLamp>(mode);
        auto lamp = Roll(Seed, {1, 2}, 3, kind, true), older = Roll(Seed, {1, 2}, 3, kind);
        WarningLampHold hold;
        hold.Start(ModuleLamp::Dim, .3f, false, lamp.level);
        const auto rng = lamp.rng;
        bool moved = false;
        for (int frame = 0; frame < 3600; ++frame) {
            hold.Advance(Dt, &lamp);
            assert(AdvanceWithWarningHold(lamp, Dt, false, &hold) == SteadyLevel(kind) && lamp.rng == rng);
            const float before = older.level;
            moved |= Advance(older, Dt, false) != before;
        }
        // Without steady lamps every lamp that hangs has a temper of its own: even a dead one blinks at times.
        assert(moved == (kind != ModuleLamp::Off));
    }
}

static void PressureBurnsDim() {
    int off = 0;
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            assert(FloorBandLampMode(Seed, {x, y}, FloorBand::Pressure, FloorBandStrength::Strong, true) == ModuleLamp::Dim);
            off += FloorBandLampMode(Seed, {x, y}, FloorBand::Pressure, FloorBandStrength::Strong) == ModuleLamp::Off;
            for (const auto band : {FloorBand::None, FloorBand::Mid, FloorBand::Calm, FloorBand::Approach})
                assert(FloorBandLampMode(Seed, {x, y}, band, FloorBandStrength::Strong, true) == FloorBandLampMode(Seed, {x, y}, band));
        }
    assert(std::abs(off - Side * Side / 4) < Side * 2);
}

static void WorseByDistance() {
    float brighter = 1.f;
    for (const float way : {28.f, 24.f, 19.f, 14.f, 9.f}) {
        Played lamp;
        float lowest = 1.f, sum = 0.f;
        lamp.For(5.f, way);
        lamp.For(60.f, way, false, [&] {
            lowest = std::min(lowest, lamp.bulb.LensShare());
            sum += lamp.bulb.LensShare();
            assert(lamp.bulb.LightShare() >= lamp.bulb.LensShare() && !lamp.bulb.Out());
        });
        const float mean = sum / 3600.f;
        if (way > WarnBulb::Way::Alert) {
            assert(lowest == 1.f && lamp.bulb.Ring() == 0 && !lamp.bulb.Felt() && lamp.bulb.Rested(lamp.clock));
        } else {
            assert(lamp.bulb.Ring() == (way <= WarnBulb::Way::Near ? 2 : 1) && lamp.bulb.Felt());
            assert(lowest < .9f && mean < brighter);
            brighter = mean;
        }
    }
}

static void OutAndBack() {
    Played lamp;
    lamp.For(2.f, 7.5f);
    assert(lamp.bulb.Out() && lamp.bulb.LensShare() < .001f && lamp.bulb.LightShare() < .001f);
    // It lets go 1.5 m farther out than it took hold, and three seconds later.
    lamp.For(10.f, 9.f);
    assert(lamp.bulb.Out());
    lamp.For(2.9f, 9.1f);
    assert(lamp.bulb.Out());
    lamp.For(.2f, 9.1f);
    assert(!lamp.bulb.Out() && lamp.bulb.Ring() == 2 && lamp.bulb.Felt());
    lamp.For(20.f, Away);
    assert(lamp.bulb.Ring() == 0 && lamp.bulb.LensShare() > .99f && lamp.bulb.Rested(lamp.clock));
}

static void NothingStaysBehind() {
    for (int n = 0; n < 400; ++n) {
        Played lamp{WarnBulb({n, 7 * n}, 3.f * n + 1.5f, 21.f * n + 1.5f)};
        for (float way = 30.f; way > n % 27; way -= .1f) lamp.For(Dt, way);
        lamp.For(14.f, Away);
        assert(!lamp.bulb.Felt() && lamp.bulb.LensShare() > .99f);
    }
}

static void ReducedFlashingOnlySinks() {
    Played lamp;
    float last = 1.f, way = 40.f;
    const auto step = [&](int direction) {
        const float now = lamp.bulb.LensShare(), change = (now - last) * direction;
        assert(change >= 0.f && change < .017f && lamp.bulb.Playing() == -1);
        last = now;
    };
    while (way > 4.f) lamp.For(Dt, way -= .02f, true, [&] { step(-1); });
    lamp.For(3.f, Away, true, [&] { step(-1); });
    lamp.For(.1f, Away, true, [&] { last = lamp.bulb.LensShare(); });
    lamp.For(20.f, Away, true, [&] { step(1); });
    assert(lamp.bulb.Rested(lamp.clock));
}

static void WhatALampSays() {
    const auto dealt = [](ModuleLamp kind, bool steady) { return Roll(Seed, {1, 2}, 3, kind, steady); };
    const auto says = [&](ModuleLamp kind, bool steady, bool warned = false) { return ReadLamp(dealt(kind, steady), 1.f, nullptr, warned).meaning; };
    assert(LampNow{}.meaning == LampMeaning::None);
    assert(says(ModuleLamp::Failing, true) == LampMeaning::Steady && says(ModuleLamp::Failing, false) == LampMeaning::Restless);
    assert(says(ModuleLamp::Dead, true) == LampMeaning::Dim && says(ModuleLamp::Dead, false) == LampMeaning::Out);
    assert(says(ModuleLamp::Dim, true) == LampMeaning::Dim && says(ModuleLamp::Steady, false, true) == LampMeaning::Relay);
    Played lamp;
    lamp.For(5.f, 20.f);
    const auto near = ReadLamp(dealt(ModuleLamp::Dim, true), .3f, &lamp.bulb, false);
    assert(near.kind == ModuleLamp::Dim && near.meaning == LampMeaning::Relay && near.level == .3f);
    lamp.For(1.f, 5.f);
    assert(ReadLamp(dealt(ModuleLamp::Dim, true), 0.f, &lamp.bulb, false).meaning == LampMeaning::Out);
}

static void WarningsLeaveTheLamps() {
    WarningLampMap map;
    map.built = [](GridCoord cell) { return std::abs(cell.x) < 12 && std::abs(cell.y) < 12; };
    map.edge = [](GridCoord, GridCoord) { return EdgeKind::Open; };
    map.zone = [](GridCoord) { return GridCoord{}; };
    map.room = [](GridCoord) { return std::optional<CellRect>{}; };
    map.center = [](GridCoord cell) { return relay::Point{(cell.x + .5f) * 3.f, 0.f, (cell.y + .5f) * 3.f}; };
    map.lamp = [](GridCoord) { return std::optional{ModuleLamp::Steady}; };
    for (const bool taken : {false, true}) {
        WarnLamps warning(Seed, taken);
        int bursts = 0;
        std::size_t touched = 0;
        for (int frame = 0; frame < 3600; ++frame) {
            const auto& events = warning.Tick(Dt, 1, false, false, {0, 0}, {9, 9}, map);
            if (events.burst) ++bursts;
            if (events.burst) assert(events.burst->lampCount > 0);
            warning.AdvanceOverrides(Dt);
            touched += warning.OverrideCount() + warning.AmbientHeld().size() + warning.FlickerHolds() + events.due.size();
        }
        // The room still warns, and each lamp is left to its own distance.
        assert(bursts > 3 && (touched == 0) == taken);
    }
}

static void SteadyAtTheExit() {
    int held = 0;
    for (int y = 0; y < 20; ++y) for (int x = 0; x < 20; ++x) held += HeldAtExit({x, y}, {10, 9});
    assert(held == 25 && HeldAtExit({12, 7}, {10, 9}) && HeldAtExit({8, 11}, {10, 9}) && !HeldAtExit({13, 9}, {10, 9}));
}

int main() {
    Odds();
    DeadStandAlone();
    NothingFlickersByItself();
    PressureBurnsDim();
    SteadyAtTheExit();
    WorseByDistance();
    OutAndBack();
    NothingStaysBehind();
    ReducedFlashingOnlySinks();
    WhatALampSays();
    WarningsLeaveTheLamps();
    std::cout << "Steady lamps: odds, single decay, levels, bands, distance, death and return, reduced flashing, states and warnings passed\n";
}
