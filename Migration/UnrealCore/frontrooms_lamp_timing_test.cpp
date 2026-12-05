#include "FrontRoomsLampTiming.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

void Expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void Near(float actual, float expected, const char* message, float tolerance = 1.0e-6f) {
    Expect(std::abs(actual - expected) <= tolerance, message);
}


template <class T>
T Read(std::istream& input) {
    T value{};
    input.read(reinterpret_cast<char*>(&value), sizeof(value));
    Expect(static_cast<bool>(input), "Unity oracle ended before the expected sample");
    return value;
}


void CheckUnityPerlinOracle(const char* path) {
    std::ifstream input(path, std::ios::binary);
    Expect(input.is_open(), "cannot open the Unity Perlin oracle");
    const int samples = Read<int>(input);
    Expect(samples > 0, "Unity Perlin sample count");
    for (int i = 0; i < samples; ++i) {
        const float x = Read<float>(input);
        const float y = Read<float>(input);
        const float expected = Read<float>(input);
        const float actual = lamps::UnityPerlin(x, y);
        if (std::bit_cast<uint32>(actual) != std::bit_cast<uint32>(expected)) {
            std::cerr << "Perlin sample " << i << " at " << x << ',' << y << " expected "
                << expected << " native " << actual << '\n';
            throw std::runtime_error("Unity Perlin float differs");
        }
    }
    Expect(input.peek() == std::char_traits<char>::eof(), "Unexpected trailing Unity Perlin samples");
    std::cout << "Unity Perlin parity: " << samples << " bit-identical samples\n";
}

void CheckUnityOracle(const char* path) {
    std::ifstream input(path, std::ios::binary);
    Expect(input.is_open(), "cannot open the Unity lamp oracle");
    const int scenarios = Read<int>(input);
    const int frames = Read<int>(input);
    Expect(scenarios > 0 && frames > 0, "Unity oracle sample dimensions");
    int matched = 0;
    int failingDropoutFrames = 0;
    for (int i = 0; i < scenarios; ++i) {
        const int seed = Read<int>(input);
        const GridCoord cell{Read<int>(input), Read<int>(input)};
        for (int mode = 1; mode <= 6; ++mode)
        for (int reduced = 0; reduced <= 1; ++reduced) {
            auto state = lamps::Roll(seed, cell, 1, static_cast<ModuleLamp>(mode));
            Expect(state.rng == Read<uint32>(input), "Unity lamp seed");
            Near(state.phase, Read<float>(input), "Unity lamp phase");
            Near(state.nextEvent, Read<float>(input), "Unity initial lamp event");
            for (int frame = 0; frame < frames; ++frame) {
                state.ambientHold = frame >= 660 && frame < 900;
                const float expectedLevel = Read<float>(input);
                const float expectedGain = Read<float>(input);
                const float expectedNextEvent = Read<float>(input);
                const uint32 expectedRng = Read<uint32>(input);
                const auto expectedDips = Read<std::uint8_t>(input);
                const bool expectedDropout = Read<std::uint8_t>(input) != 0;
                const int expectedHeld = Read<int>(input);
                const float unityNoise = Read<float>(input);
                const float nextClock = state.clock + 1.f / 60.f;
                const float phaseTime = nextClock + state.phase;
                const float level = lamps::Advance(state, 1.f / 60.f, reduced != 0);
                try {
                    if (state.mode == ModuleLamp::Failing) {
                        const float nativeNoise = lamps::UnityPerlin(phaseTime * 1.4f, state.phase);
                        Expect((nativeNoise > .72f) == (unityNoise > .72f), "Unity Failing Perlin threshold");
                    }
                    Near(level, expectedLevel, "Unity lamp level");
                    Near(state.gain, expectedGain, "Unity lamp gain");
                    Near(state.nextEvent, expectedNextEvent, "Unity lamp event", 8.0e-6f);
                    Expect(state.rng == expectedRng, "Unity lamp RNG state");
                    Expect(state.episodeDips == expectedDips, "Unity stutter episode");
                    Expect(state.dropping == expectedDropout, "Unity failing dropout state");
                    Expect(state.flash.held == expectedHeld, "Unity lamp suppressed frames");
                } catch (const std::exception&) {
                    std::cerr << seed << " cell " << cell.x << ',' << cell.y << " mode " << mode
                        << " reduced " << reduced << " frame " << frame << " expected level "
                        << expectedLevel << " native " << level << '\n';
                    throw;
                }
                if (state.dropping) ++failingDropoutFrames;
                ++matched;
            }
        }
    }
    lamps::FlashTrack limiter;
    float clock = 0.f;
    for (int frame = 0; frame < 1800; ++frame) {
        clock += 1.f / 60.f;
        const float level = limiter.Apply((frame / 3) % 2 == 0 ? .95f : .05f, clock);
        Expect(level == Read<float>(input), "Unity flash limiter value");
    }
    Expect(limiter.held == Read<int>(input), "Unity flash limiter blocked frames");
    Expect(input.peek() == std::char_traits<char>::eof(), "Unexpected trailing Unity samples");
    std::cout << "Unity lamp parity: " << matched << " level samples, " << failingDropoutFrames
        << " independent Failing dropout frames, 1800 flash-limiter samples ("
        << limiter.held << " held)\n";
}

void CheckLampModes() {
    const GridCoord cell{-7, 13};
    const auto automatic = lamps::Roll(20388, cell, 5, ModuleLamp::Auto);
    auto stutter = lamps::Roll(20388, cell, 5, ModuleLamp::Stutter);
    auto reduced = stutter;
    Expect(automatic.rng == stutter.rng && automatic.phase == stutter.phase &&
        automatic.nextEvent == stutter.nextEvent, "authored mode preserves the Auto draws");
    int episodes = 0;
    float minimumGain = 1.f;
    float minimumReducedGain = 1.f;
    for (int frame = 0; frame < 4800; ++frame) {
        const auto oldEvent = stutter.nextEvent;
        lamps::Advance(stutter, 1.f / 60.f, false);
        lamps::Advance(reduced, 1.f / 60.f, true);
        if (oldEvent != stutter.nextEvent) ++episodes;
        minimumGain = std::min(minimumGain, stutter.gain);
        minimumReducedGain = std::min(minimumReducedGain, reduced.gain);
        Expect(stutter.nextEvent == reduced.nextEvent && stutter.rng == reduced.rng,
            "reduced stutter preserves schedules and RNG");
    }
    Expect(episodes >= 4 && minimumGain >= .5f && minimumGain < .60f, "normal stutter depth");
    Near(minimumReducedGain, .7f, "reduced stutter depth");

    auto dead = lamps::Roll(2554, {0, 0}, 1, ModuleLamp::Dead);
    auto deadReduced = dead;
    auto deadHeld = dead;
    deadHeld.ambientHold = true;
    int strikeFrames = 0;
    for (int frame = 0; frame < 3000; ++frame) {
        if (lamps::Advance(dead, 1.f / 60.f, false) > 0.f) ++strikeFrames;
        Expect(lamps::Advance(deadReduced, 1.f / 60.f, true) == 0.f, "reduced dead tube remains dark");
        Expect(lamps::Advance(deadHeld, 1.f / 60.f, false) == 0.f, "ambient-held dead tube remains dark");
        Expect(dead.rng == deadReduced.rng && dead.rng == deadHeld.rng, "dead tube samples consume identical RNG");
    }
    Expect(strikeFrames > 0, "normal dead tube can strike");
}

void CheckFlashLimiter() {
    lamps::FlashTrack limited;
    float clock = 0.f;
    for (int i = 0; i < 1800; ++i) {
        clock += 1.f / 60.f;
        limited.Apply((i / 3) % 2 == 0 ? .95f : .05f, clock);
    }
    Expect(limited.held > 0, "fast strobe has held frames");

    lamps::FlashTrack sparse;
    clock = 0.f;
    for (int i = 0; i < 1800; ++i) {
        clock += 1.f / 60.f;
        const float level = std::fmod(clock, .55f) < .12f ? .50f : .97f;
        Expect(sparse.Apply(level, clock) == level, "ambient dips pass the limiter unchanged");
    }
    Expect(sparse.held == 0, "ambient dips never hit the limiter");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        CheckLampModes();
        CheckFlashLimiter();
        if (argc >= 2) CheckUnityOracle(argv[1]);
        if (argc >= 3) CheckUnityPerlinOracle(argv[2]);
        std::cout << "FrontRooms lamp timing checks passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
