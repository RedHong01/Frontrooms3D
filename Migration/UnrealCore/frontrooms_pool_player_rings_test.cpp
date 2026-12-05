#include "FrontRoomsPoolPlayerRings.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace frontrooms::migration::pool_rings;

namespace {

struct Sample {
    float time, x, y, z;
    bool reduceMotion{};
};

struct Expected {
    std::size_t frame;
    Kind kind;
    int body;
    float x, z, volume, agitation;
};

bool Near(float a, float b) { return std::abs(a - b) <= 2e-6f; }

void Check(const Emission& actual, const Sample& sample, const Expected& expected) {
    assert(actual.kind == expected.kind && actual.waterId == expected.body);
    assert(actual.born == sample.time && actual.point.y == sample.y);
    assert(Near(actual.point.x, expected.x) && Near(actual.point.z, expected.z));
    assert(std::abs(actual.volume - expected.volume) <= 1e-8f && Near(actual.agitation, expected.agitation));
    if (expected.kind == Kind::Footstep) {
        assert(actual.radius == .04f && actual.splashRadius == .008f && actual.splashShare == .25f && actual.life == 7.f);
        assert(Near(actual.strength, expected.volume / 2.965e-4f));
    } else {
        assert(actual.radius == .18f && actual.splashRadius == .02f && actual.splashShare == .04f && actual.life == 6.f);
        assert(Near(actual.strength, expected.volume / 1.010e-2f));
    }
}

// Events recorded by executing the unchanged Unity ReportBody and Spawn using Unity 6000.6.3f1 value types.
void Walk(std::span<const WaterBody> waters, std::span<const Sample> samples, std::span<const Expected> expected) {
    PlayerContact contact;
    std::size_t next = 0;
    for (std::size_t frame = 0; frame < samples.size(); ++frame) {
        const auto& step = samples[frame];
        const auto event = contact.Report({step.x, step.y, step.z}, step.time, waters, step.reduceMotion);
        const bool wanted = next < expected.size() && expected[next].frame == frame;
        assert(event.has_value() == wanted);
        if (wanted) Check(*event, step, expected[next++]);
    }
    assert(next == expected.size());
}

} // namespace

int main() {
    constexpr auto foot = Kind::Footstep;
    constexpr auto wake = Kind::Wade;
    const std::array WalkWater{WaterBody{10, 0, 0, 3, 3, .20f}, WaterBody{20, 3, 0, 7, 3, .75f}};
    const Sample WalkSamples[]{
        {0, -.25f, 0, 1.5f}, {.25f, .1f, 0, 1.5f}, {.5f, .45f, 0, 1.5f}, {.75f, .86f, 0, 1.5f},
        {1, 1.21f, 0, 1.5f}, {1.25f, 1.64f, 0, 1.5f}, {1.5f, 2.02f, 0, 1.5f}, {1.75f, 2.4f, 0, 1.5f},
        {2, 2.77f, 0, 1.5f}, {2.25f, 3.05f, 0, 1.5f}, {2.5f, 3.2f, 0, 1.5f}, {2.75f, 3.39f, 0, 1.5f},
        {3, 3.6f, 0, 1.5f, true}, {3.25f, 3.71f, 0, 1.5f}, {3.5f, 4.02f, 0, 1.5f},
        {3.75f, 6.4f, 0, 1.5f}, {4, 6.46f, 0, 1.5f}
    };
    const Expected WalkEvents[]{
        {1, foot, 10, .1f, 1.5f, .00042696f, .8640001f},
        {3, foot, 10, .86f, 1.6f, .00041679433f, .84342873f},
        {5, foot, 10, 1.64f, 1.4f, .00043712565f, .8845714f},
        {7, foot, 10, 2.4f, 1.6f, .00038629724f, .78171456f},
        {9, wake, 20, 3.23f, 1.5f, .009695999f, .768f},
        {11, wake, 20, 3.5700002f, 1.5f, .0065794303f, .521143f},
        {14, wake, 20, 4.2f, 1.5f, .010734855f, .85028565f}
    };
    Walk(WalkWater, WalkSamples, WalkEvents);

    const std::array EdgeWater{WaterBody{40, -5, 0, 5, 1, 1.f}, WaterBody{41, -5, 1, 5, 2, 1.4f}};
    const Sample EdgeSamples[]{
        {0, 0, .9f, .95f}, {.5f, .75f, .9f, .95f}, {1, 1.5f, .9f, .05f}, {1.5f, 2.25f, .9f, .05f},
        {2, 3, .9f, .05f}, {2.5f, 3.75f, .9f, 1}, {3, 4.5f, 1.46f, 1}, {3.5f, 4.5f, 1.35f, 1},
        {4, 4.5f, 1.38f, 1}, {4.5f, 4.5f, 1.5f, 1}, {5, 4.6f, 1.36f, 1}, {5.5f, 4.6f, 1.1f, 1}
    };
    const Expected EdgeEvents[]{
        {1, foot, 41, .75f, 1.05f, .00038121425f, .7714286f},
        {3, foot, 40, 2.25f, .15f, .00038121425f, .7714286f},
        {5, wake, 41, 3.861536f, 1.1412789f, .020956725f, 1.6f},
        {7, foot, 41, 4.5f, 1, .00042696f, .8640001f},
        {10, foot, 41, 4.6f, 1, .00042696f, .8640001f}
    };
    Walk(EdgeWater, EdgeSamples, EdgeEvents);

    const std::array StackedWater{WaterBody{51, 0, 0, 4, 4, .4f}, WaterBody{52, 0, 0, 4, 4, .8f}};
    const Sample StackedSamples[]{
        {0, 0, 0, 4}, {.25f, 0, 0, 3}, {.5f, 0, .6f, 2.1f}, {.75f, 0, 0, 1.2f}, {1, 4, 0, 1.2f},
        {1.25f, 3.9f, 0, 1.2f}, {1.5f, 3.6f, 0, 1.2f}, {1.75f, 3.4f, 0, 1.2f}, {2, 3.1f, 0, 1.2f}
    };
    const Expected StackedEvents[]{
        {1, foot, 51, 0, 3, .00042696f, .8640001f},
        {2, foot, 51, .1f, 2.1f, .00064044f, 1.2f},
        {5, foot, 51, 3.9f, 1.2f, .00042696f, .8640001f},
        {8, foot, 51, 3.1f, 1.1f, .00030497162f, .6171433f}
    };
    Walk(StackedWater, StackedSamples, StackedEvents);

    const std::array IdleWater{WaterBody{99, -2, -2, 2, 2, .12f}};
    constexpr std::array IdleFrames{14, 28, 44, 60, 75, 90, 107, 121, 140};
    PlayerContact contact;
    std::size_t next = 0;
    for (int frame = 0; frame < 144; ++frame) {
        const Sample still{frame * .125f, .5f, 0, .25f};
        const auto event = contact.Report({still.x, still.y, still.z}, still.time, IdleWater, false);
        const bool wanted = next < IdleFrames.size() && IdleFrames[next] == frame;
        assert(event.has_value() == wanted);
        if (wanted) {
            Check(*event, still, {0, foot, 99, .5f, .25f, 5.337e-5f, .10800001f});
            ++next;
        }
    }
    assert(next == IdleFrames.size());
    contact.ClearContact();
    assert(!contact.Report({.5f, 0, .25f}, 18.f, IdleWater, false));
    std::puts("Scene 4 player water contact matches the Unity trace (182 reports, 25 rings).");
}
