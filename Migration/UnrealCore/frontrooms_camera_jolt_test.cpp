#include "FrontRoomsCameraJolt.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace frontrooms::camera_jolt;

int main() {
    constexpr float Frame = 1.f / 60.f;
    const auto noise = [](float x, float y) { return std::sin(x * 2.1f + y * 1.7f + 1.f); };
    const auto run = [&](State& state, float& largest) {
        int frames = 0;
        largest = 0.f;
        while (!state.IsStill() && frames < 600) {
            const Turn turn = state.Tick(Frame, noise);
            largest = std::max({largest, std::abs(turn.down), std::abs(turn.right), std::abs(turn.roll) * 2.f});
            ++frames;
        }
        return frames;
    };

    State state;
    assert(state.IsStill());
    const Turn none = state.Tick(Frame, noise);
    assert(none.down == 0.f && none.right == 0.f && none.roll == 0.f);

    // The last blow on a door: never above its strength, and over in its time.
    float largest = 0.f;
    state.Shake(.6f, .15f);
    int frames = run(state, largest);
    assert(largest <= .6f && largest > .3f && frames >= 9 && frames <= 10);

    // A weaker one while a stronger one runs changes nothing. A stronger one takes over.
    state.Shake(1.f, .3f);
    state.Tick(Frame, noise);
    const float left = state.Strength();
    state.Shake(.3f, 5.f);
    assert(state.Strength() == left);
    state.Shake(1.5f, .3f);
    assert(state.Strength() == 1.5f);
    frames = run(state, largest);
    assert(frames >= 18 && frames <= 19);

    // A kick starts at its full strength and only falls.
    state.Kick(.45f, .16f);
    float before = 1.f;
    for (int i = 0; i != 10; ++i) {
        const Turn turn = state.Tick(Frame, noise);
        assert(turn.down < before && turn.down > 0.f && turn.right == 0.f && turn.roll == 0.f);
        if (i == 0) assert(turn.down == .45f);
        before = turn.down;
    }
    assert(state.Tick(Frame, noise).down == 0.f && state.IsStill());

    // Two kicks add up.
    state.Kick(.25f, .15f);
    state.Kick(.25f, .15f);
    assert(std::abs(state.Tick(Frame, noise).down - .5f) < 1e-6f);
    state.Reset();
    assert(state.IsStill());

    std::cout << "camera jolt ok\n";
    return 0;
}
