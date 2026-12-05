#include "FrontRoomsTitleLampTiming.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace frontrooms::migration;

namespace {

class Trace final {
public:
    explicit Trace(const char* path) : input_(path, std::ios::binary) {
        if (!input_) throw std::runtime_error("Cannot open Unity title lamp trace");
    }

    template<class T>
    T Read() {
        T value{};
        input_.read(reinterpret_cast<char*>(&value), sizeof(value));
        if (!input_) throw std::runtime_error("Truncated Unity title lamp trace");
        return value;
    }

    bool Flag() { return Read<std::uint8_t>() != 0; }

    std::string CaseName() {
        // All short fixture labels fit BinaryWriter's first 7-bit length byte.
        const auto size = Read<std::uint8_t>();
        if (size >= 128) throw std::runtime_error("Invalid Unity fixture label size");
        std::string value(size, '\0');
        input_.read(value.data(), size);
        if (!input_) throw std::runtime_error("Truncated Unity fixture label");
        return value;
    }

private:
    std::ifstream input_;
};

struct Check final {
    std::string name;
    int channel = 0;
    int frame = -1;
    int mismatches = 0;
    float maxDifference = 0.f;
    std::array<int, 7> states{};
    int records = 0;

    void Match(const char* field, float actual, float expected) {
        const float difference = std::abs(actual - expected);
        maxDifference = std::max(maxDifference, difference);
        if (std::isfinite(difference) && difference <= 1.e-5f) return;
        if (mismatches < 16) {
            std::fprintf(stderr, "%s frame %d channel %d %s: got %.9g, expected %.9g\n",
                name.c_str(), frame, channel, field, actual, expected);
        }
        ++mismatches;
    }
};

struct Channel final {
    TitleLampTiming timing;
    float baseline = 0.f;
    bool authoredEnabled = false;
};

void CompareCase(Trace& trace, Check& check) {
    check.name = trace.CaseName();
    check.frame = -1;
    const auto sequence = trace.Read<std::int32_t>();
    TitleLampRoomProfile room;
    room.rule = static_cast<TitleLampRule>(trace.Read<std::int32_t>());
    const int family = trace.Read<std::int32_t>();
    const TitleLampOdds odds{trace.Read<float>(), trace.Read<float>()};
    if (family >= 0) {
        room.vignetteFamily = static_cast<TitleFamily>(family);
        room.vignetteOdds = odds;
    }
    room.vignetteLightCount = trace.Read<std::int32_t>();
    room.ownLamps = trace.Flag();
    room.chase = trace.Flag();
    const int niche = trace.Read<std::int32_t>();
    room.poolDoorReveal = trace.Flag();
    const bool immediate = trace.Flag();
    const int channelCount = trace.Read<std::int32_t>();
    const int frameCount = trace.Read<std::int32_t>();
    if (channelCount <= 0 || channelCount > 16 || frameCount <= 0 || frameCount > 5000)
        throw std::runtime_error("Invalid Unity fixture dimensions");

    std::vector<Channel> channels;
    for (int i = 0; i < channelCount; ++i) {
        check.channel = i;
        const float baseline = trace.Read<float>();
        const bool authoredEnabled = trace.Flag();
        const auto profile = MakeTitleLampProfile(sequence, i, room, i == niche);
        check.Match("flickers", static_cast<float>(profile.flickers), static_cast<float>(trace.Read<std::int32_t>()));
        check.Match("delay", profile.delay, trace.Read<float>());
        check.Match("period", profile.period, trace.Read<float>());
        check.Match("duty", profile.onFraction, trace.Read<float>());
        check.Match("strike phase", profile.flickerPhase, trace.Read<float>());
        check.Match("rise", profile.riseSeconds, trace.Read<float>());
        check.Match("noise phase", profile.noisePhase, trace.Read<float>());
        check.Match("dead", profile.dead ? 1.f : 0.f, trace.Flag() ? 1.f : 0.f);
        check.Match("unstable", profile.unstable ? 1.f : 0.f, trace.Flag() ? 1.f : 0.f);
        channels.push_back({TitleLampTiming(profile), baseline, authoredEnabled});
    }

    float portalGain = 1.f;
    for (int frame = 0; frame < frameCount; ++frame) {
        check.frame = frame;
        const float dt = frame % 8 == 0 ? .047f : 1.f / 60.f;
        const bool seen = frame < 120 || (frame >= 200 && frame < 370);
        const bool dimmed = frame >= 100 && frame < 180;
        portalGain = AdvanceTitleLampPortalGain(portalGain, seen, dt);
        check.channel = -1;
        check.Match("portal gain", portalGain, trace.Read<float>());
        for (int i = 0; i < channelCount; ++i) {
            check.channel = i;
            auto& channel = channels[static_cast<std::size_t>(i)];
            if (frame == 1 && immediate) channel.timing.ActivateImmediately();
            if (frame == 5 || frame == 56) channel.timing.Schedule();
            channel.timing.Tick(dt);
            const TitleLampOutput measured = MeasureTitleLampOutput(
                channel.timing, channel.baseline, channel.authoredEnabled, portalGain, dimmed);
            const auto phase = static_cast<std::uint8_t>(channel.timing.State());
            check.Match("phase", phase, trace.Read<std::uint8_t>());
            check.Match("lens level", measured.lensLevel, trace.Read<float>());
            check.Match("lens active", measured.lensEnabled ? 1.f : 0.f, trace.Flag() ? 1.f : 0.f);
            check.Match("actual lens material emission", measured.lensLevel, trace.Read<float>());
            check.Match("direct intensity", measured.directIntensity, trace.Read<float>());
            check.Match("direct active", measured.directEnabled ? 1.f : 0.f, trace.Flag() ? 1.f : 0.f);
            ++check.states[phase];
            ++check.records;
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("Usage: frontrooms_title_lamp_timing_test path-to-UnityTitleLamps.bin\n", stderr);
        return 2;
    }
    try {
        Trace trace(argv[1]);
        if (trace.Read<std::uint32_t>() != 0x544c5432u) throw std::runtime_error("Unexpected Unity timing fixture version");
        const int cases = trace.Read<std::int32_t>();
        if (cases != 15) throw std::runtime_error("Missing expected Unity timing fixture cases");
        Check check;
        for (int i = 0; i < cases; ++i) CompareCase(trace, check);
        if (check.mismatches != 0) {
            std::fprintf(stderr, "%d title lamp values differ from Unity.\n", check.mismatches);
            return 1;
        }
        for (const auto count : check.states) if (count == 0) throw std::runtime_error("Missing Unity lamp phase");
        std::printf("%d Unity cases, %d channel-frames, all seven phases. Maximum difference %.9g.\n",
            cases, check.records, check.maxDifference);
    } catch (const std::exception& problem) {
        std::fprintf(stderr, "%s\n", problem.what());
        return 1;
    }
}
