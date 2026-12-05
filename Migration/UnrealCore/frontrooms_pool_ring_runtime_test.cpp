#include "FrontRoomsPoolRingRuntime.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace frontrooms::migration::pool_rings;

namespace {

struct Expected {
    float x, z, age, volume, agitation;
};

bool Near(float a, float b) { return std::abs(a - b) <= 3e-6f; }

void CheckSlot(const Slot& slot, const Expected& expected) {
    assert(Near(slot.x, expected.x) && Near(slot.z, expected.z) && Near(slot.age, expected.age));
    assert(std::abs(slot.volume - expected.volume) <= 1e-8f && Near(slot.agitation, expected.agitation));
    assert(slot.radius == .04f && slot.splashRadius == .008f && slot.splashShare == .25f && slot.waterId == 12);
}

} // namespace

int main() {
    RouteState scene;
    scene.ReplaceWater({{12, 0, 0, 3, 3, .2f}});
    const Position eye{.1f, 1.7f, 1};
    scene.Tick({-.25f, 0, 1}, eye, .25f, 0., false);
    assert(scene.Slots().empty());
    scene.Tick({.1f, 0, 1}, eye, .25f, .25, false);
    assert(scene.Slots().size() == 2);
    CheckSlot(scene.Slots()[0], {.1f, 1, .25f, .00042696f, .8640001f});
    CheckSlot(scene.Slots()[1], {-.1f, 1, .25f, .000362916f, 0});
    scene.Tick({.85f, 0, 1}, eye, .25f, .5, false);
    assert(scene.Slots().size() == 3);
    CheckSlot(scene.Slots()[0], {.1f, 1, .5f, .00042696f, .8640001f});
    CheckSlot(scene.Slots()[1], {.85f, 1.1f, .25f, .00064044f, 1.2f});
    CheckSlot(scene.Slots()[2], {-.1f, 1, .5f, .000362916f, 0});

    // Pinned Unity FrontRoomsWaterRings.Tick including finite echo reach, view ranking and a corner image.
    scene.Tick({.85f, 0, 1}, eye, .65f, .75, false);
    const Expected middle[]{
        {.1f, 1, 1.15f, .00042696f, .8640001f},
        {.85f, 1.1f, .9f, .00064044f, 1.2f},
        {-.1f, 1, 1.15f, .000362916f, 0},
        {.1f, -1, 1.15f, .000362916f, 0},
        {-.85f, 1.1f, .9f, .000544374f, 0},
        {-.1f, -1, 1.15f, .0003084786f, 0}
    };
    assert(scene.Slots().size() == std::size(middle));
    for (std::size_t i = 0; i < std::size(middle); ++i) CheckSlot(scene.Slots()[i], middle[i]);
    const double clock = scene.ClockSeconds();
    scene.Tick({.85f, 0, 1}, eye, .25f, 1.4, true);
    assert(scene.ClockSeconds() == clock && scene.Slots().size() == std::size(middle));
    for (std::size_t i = 0; i < std::size(middle); ++i) {
        auto expected = middle[i];
        expected.volume *= .75f;
        expected.agitation *= .75f;
        CheckSlot(scene.Slots()[i], expected);
    }
    scene.Tick({.85f, 0, 1}, eye, .75f, 1.65, true);
    assert(scene.Slots().empty());
    scene.Tick({1.6f, 0, 1}, eye, .25f, 2.4, false);
    assert(scene.Slots().empty()); // Tick clears the ring reported before thaw.
    scene.Tick({2.35f, 0, 1}, eye, .25f, 2.65, false);
    assert(scene.Slots().size() == 1);
    CheckSlot(scene.Slots()[0], {2.35f, 1.1f, .25f, .00064044f, 1.2f});
    scene.Tick({4, 0, 1}, eye, 6.5f, 2.9, false, 8);
    assert(scene.Slots().size() == 8); // Direct wave and seven of its eight echoes at High.
    CheckSlot(scene.Slots()[0], {2.35f, 1.1f, 6.75f, 9.1491536e-5f, .17142878f});
    scene.Tick({4, 0, 1}, eye, .5f, 9.4, false);
    assert(scene.Slots().empty());

    std::vector<WaterBody> sheets;
    for (int i = 0; i < 14; ++i) {
        const float left = static_cast<float>(i) * 10.f;
        sheets.push_back({i + 1, left, 0, left + 3.f, 3, .2f});
    }
    scene.ReplaceWater(sheets);
    scene.Tick({.1f, 0, 1}, eye, .1f, 10., false);
    assert(scene.SelectedBodies().size() == BodyLimit);
    assert(scene.SelectedBodies().front().id == 1 && scene.SelectedBodies().back().id == 12);
    scene.Tick({131, 0, 1}, eye, .1f, 11.9, false);
    assert(scene.SelectedBodies().front().id == 1);
    scene.Tick({131, 0, 1}, eye, .1f, 12., false);
    assert(scene.SelectedBodies().front().id == 14 && scene.SelectedBodies().back().id == 3);
    assert(scene.Slots().empty());
    scene.Tick({131, 0, 1}, eye, .1f, 12.1, false);
    assert(!scene.Slots().empty() && scene.Slots()[0].waterId == 14);

    const double continuedClock = scene.ClockSeconds();
    scene.ReplaceWater({});
    scene.Tick({131, 0, 1}, eye, .1f, 20., false);
    assert(scene.Slots().empty() && scene.SelectedBodies().empty() && scene.ClockSeconds() == continuedClock);
    std::puts("Scene 4 water slot order, wall/corner echoes, motion fade and twelve-body reselection passed.");
}
