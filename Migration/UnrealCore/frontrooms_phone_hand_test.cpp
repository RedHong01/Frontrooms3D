#include "FrontRoomsPhoneHand.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>

using namespace frontrooms::migration::phoneHand;

namespace {
template<class T> T Read(std::istream& in) {
    T value{};
    in.read(reinterpret_cast<char*>(&value), sizeof(value));
    return value;
}
Vector ReadVector(std::istream& in) { return {Read<float>(in), Read<float>(in), Read<float>(in)}; }
bool ReadFlag(std::istream& in) { return Read<std::uint8_t>(in) != 0; }

bool BacklightCases() {
    Backlight light;
    const auto near = [](float current, float expected) { return std::abs(current - expected) < .0001f; };
    bool pass = near(light.Step({.08f, 1.f, true, true}), 0.f);
    pass &= near(light.Step({.07f, 1.f, true, true}), .5f);
    pass &= near(light.Step({.35f, 1.f, true, true}), 1.f);
    pass &= near(light.Step({.05f, 1.f, true, false}), 1.f);
    pass &= near(light.Step({.05f, 1.f, true, false}), .25f);
    pass &= near(light.Step({0.f, .6f, true, false}), 0.f);
    pass &= near(light.Step({0.f, 0.f, false, false}), 0.f);

    Backlight rapid;
    rapid.Step({.016f, .15f, true, true});
    rapid.Step({.08f, .8f, true, true});
    rapid.Step({.05f, .8f, true, false});
    // This re-raise is inside the original 340ms cap, so continue fading from 10% to 2.5%.
    pass &= near(rapid.Step({.02f, 1.f, true, true}), .025f);
    pass &= near(rapid.Step({.22f, 1.f, true, true}), .025f);
    pass &= near(rapid.Step({0.f, 1.f, true, true}), 1.f);
    pass &= near(rapid.Step({.05f, 1.f, true, true, true}), 0.f);
    if (!pass) std::cerr << "Desktop phone backlight trajectory differs.\n";
    else std::cout << "11 desktop backlight checks passed.\n";
    return pass;
}

bool Check(std::istream& in) {
    if (Read<std::uint32_t>(in) != 0x46504831u) return false;
    const auto cases = Read<std::int32_t>(in);
    int failed{}, assertions{}, frames{};
    for (int test = 0; test < cases; ++test) {
        Sway sway;
        const auto frameCount = Read<std::int32_t>(in);
        for (int i = 0; i < frameCount; ++i) {
            SwayInput frame;
            frame.eye = ReadVector(in);
            frame.forward = ReadVector(in);
            frame.up = ReadVector(in);
            frame.yaw = Read<float>(in);
            frame.pitch = Read<float>(in);
            frame.seconds = Read<float>(in);
            frame.glassWidth = Read<float>(in);
            frame.glassHeight = Read<float>(in);
            frame.pixelsPerMetre = Read<float>(in);
            frame.cameraMotion = Read<float>(in);
            frame.drawn = ReadFlag(in);
            frame.panelReady = ReadFlag(in);
            const auto result = sway.Step(frame);
            const auto sourcePosition = ReadVector(in);
            const auto sourceEuler = ReadVector(in);
            const auto sourceGate = Read<float>(in);
            const auto sourceWeight = Read<float>(in);
            const bool sourceRegistered = ReadFlag(in);
            const auto near = [&](const char* field, float actual, float expected, float margin) {
                ++assertions;
                if (std::isfinite(actual) && std::abs(actual - expected) <= margin) return;
                if (++failed <= 16) std::cerr << "case " << test << " frame " << i << ' ' << field << ' ' << actual << " vs " << expected << '\n';
            };
            near("position.x", result.position.x, sourcePosition.x, .000002f);
            near("position.y", result.position.y, sourcePosition.y, .000002f);
            near("position.z", result.position.z, sourcePosition.z, .000002f);
            near("pitch", result.euler.x, sourceEuler.x, .0002f);
            near("yaw", result.euler.y, sourceEuler.y, .0002f);
            near("roll", result.euler.z, sourceEuler.z, .0002f);
            near("sway gate", result.gate, sourceGate, .000001f);
            near("overlay weight", result.registeredWeight, sourceWeight, .000001f);
            near("registered", result.registered ? 1.f : 0.f, sourceRegistered ? 1.f : 0.f, 0.f);
            ++frames;
        }
    }
    std::cout << cases << " camera traces, " << frames << " frames, " << assertions << " checks, " << failed << " differences.\n";
    return in && in.peek() == EOF && failed == 0 && assertions > 0;
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream fixture(argv[1], std::ios::binary);
    return Check(fixture) && BacklightCases() ? 0 : 1;
}
