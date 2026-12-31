#include "FrontRoomsRelayPace.hpp"
#include "FrontRoomsRelayPursuit.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string_view>

using namespace frontrooms::migration::relay;

namespace {

constexpr float Dt = 1.f / 60.f;

class Checks final {
public:
    template <typename A, typename B>
    void Equal(std::string_view label, A actual, B expected) {
        ++comparisons;
        if (actual == expected) return;
        Report(label, actual, expected);
    }

    void Near(std::string_view label, float actual, float expected) {
        ++comparisons;
        if (actual == expected) return;
        const float difference = std::abs(actual - expected);
        maxDifference = std::max(maxDifference, difference);
        if (difference <= 1e-6f) return;
        Report(label, actual, expected);
    }

    int failures = 0, comparisons = 0, scenario = -1, frame = -1;
    float maxDifference = 0.f;

private:
    template <typename A, typename B>
    void Report(std::string_view label, A actual, B expected) {
        if (failures++ < 24)
            std::cerr << "scenario " << scenario << " frame " << frame << ' ' << label
                      << " expected " << expected << ", got " << actual << '\n';
    }
};

template <typename T>
T Read(std::istream& stream) {
    T value{};
    stream.read(reinterpret_cast<char*>(&value), sizeof(value));
    return value;
}

bool Yes(std::uint32_t flags, std::uint32_t mask) { return (flags & mask) != 0; }

void BoundaryChecks(Checks& checks) {
    checks.Near("spot fill at 10m, T1", Pursuit::SpotSeconds(10.f, 1.f), .7f);
    checks.Near("spot fill at 10m, T5", Pursuit::SpotSeconds(10.f, .8f), .56f);
    checks.Near("first acquisition <=9m", Pursuit::LockOnHold(false, 9.f), 1.7f);
    checks.Near("first acquisition over 9m", Pursuit::LockOnHold(false, 9.001f), .7f);
    checks.Near("re-acquisition in the same visit", Pursuit::LockOnHold(true, 1.f), .35f);
    WarningMeter warning;
    checks.Equal("W enters stage 2 immediately", warning.Step(18.f, Dt) && warning.Stage() == 2, true);
    checks.Near("no time credited on entry", warning.RunSeconds(), 0.f);
    warning.Step(24.f, 3.1f);
    checks.Equal("exactly 24m remains in stage 2", warning.Stage(), 2);
    warning.Step(24.01f, 1.f);
    checks.Equal("past 24m for 1 second drops to stage 1", warning.Stage(), 1);
    checks.Near("stage-2 timer clears", warning.Stage2Seconds(), 0.f);
    warning.Step(36.01f, 4.f);
    checks.Equal("past 36m after stage-1 dwell", warning.Stage(), 0);

    Pursuit pursuit;
    PursuitFrame input;
    input.motion = PursuitMotion::Listen;
    input.released = input.built = true;
    input.clearTouch = true;
    input.eyeMetres = input.straightMetres = input.flatMetres = 1.2f;
    input.seconds = .25f;
    const auto acquisition = pursuit.BeginFrame(input);
    checks.Equal("touch bypasses warning gate", acquisition.events.acquired && acquisition.lastLockOnTouch, true);
    checks.Equal("a hold is a threat before chase", acquisition.lockedOn && acquisition.LockingOn() && !acquisition.inChase, true);
    input.seconds = 1.7f;
    checks.Equal("chase begins on hold expiry", pursuit.BeginFrame(input).events.chaseStarted, true);
    input.motion = PursuitMotion::Chase;
    input.seconds = .1f;
    input.tier = 5;
    pursuit.ResetVisit();
    checks.Near("chase speed ramps in .6 s", pursuit.BeginFrame(input).chaseSpeedMetres, 4.4f / 6.f);
    checks.Equal("strict catch threshold", pursuit.EndMovement(true, .7f).events.caught, false);
    input.windowStepping = true;
    checks.Near("movement doesn't advance chase while window stepping", pursuit.BeginFrame(input).chaseSpeedMetres, 0.f);
    checks.Equal("catch still checks at end of window movement", pursuit.EndMovement(true, .699f).events.caught, true);
    input.sanctuary = input.exitArea = true;
    checks.Equal("chase ends on exit rather than searching it", pursuit.BeginFrame(input).events.exitApproach, true);
    checks.Equal("exit suppresses touch", pursuit.Read().touching, false);
}

bool Compare(const char* path, Checks& checks) {
    std::ifstream stream(path, std::ios::binary);
    // 0x46525032 is the revision with the encounter pace: a shorter gate, and four sequences in the learning window.
    const auto version = Read<std::uint32_t>(stream);
    const bool paced = version == 0x46525032u;
    if (!paced && version != 0x46525031u) return false;
    const auto scenarioCount = Read<std::int32_t>(stream);
    const auto frameCount = Read<std::int32_t>(stream);
    if (scenarioCount != (paced ? 12 : 8) || frameCount != 360) return false;
    int acquisitions = 0, starts = 0, losses = 0, exits = 0, almosts = 0;
    for (checks.scenario = 0; checks.scenario < scenarioCount; ++checks.scenario) {
        Pursuit pursuit;
        for (checks.frame = 0; checks.frame < frameCount; ++checks.frame) {
            PursuitFrame input;
            input.seconds = Dt;
            input.motion = static_cast<PursuitMotion>(Read<std::int32_t>(stream));
            input.tier = Read<std::int32_t>(stream);
            input.playerFeet = {Read<float>(stream), Read<float>(stream), Read<float>(stream)};
            input.eyeMetres = Read<float>(stream);
            input.straightMetres = Read<float>(stream);
            input.flatMetres = Read<float>(stream);
            input.pathMetres = Read<float>(stream);
            input.chaseFieldMetres = Read<float>(stream);
            input.loseCapSeconds = Read<float>(stream);
            const auto finalDistance = Read<float>(stream);
            const auto flags = Read<std::uint32_t>(stream);
            input.released = input.built = true;
            input.sees = Yes(flags, 1);
            input.clearTouch = Yes(flags, 2);
            input.sanctuary = Yes(flags, 4);
            input.exitArea = Yes(flags, 8);
            input.atSafeDoor = Yes(flags, 16);
            input.fading = Yes(flags, 32);
            input.hardEnd = Yes(flags, 64);
            input.gateOpenForTools = Yes(flags, 128);
            input.fullSightSearch = Yes(flags, 256);
            input.cautiousAlreadyUsed = Yes(flags, 512);
            input.learningWindow = Yes(flags, 2048);
            const PaceRules pace{paced, paced, paced};
            input.gateWarningSeconds = pace.GateWarningSeconds();
            input.gateStage2Seconds = pace.GateStage2Seconds();
            const auto sourceStage = Read<std::int32_t>(stream);
            const auto sourceWarnings = Read<float>(stream);
            const auto sourceStage2 = Read<float>(stream);
            const auto sourceSpot = Read<float>(stream);
            const auto sourceHold = Read<float>(stream);
            const auto sourceLose = Read<float>(stream);
            const auto sourceFar = Read<float>(stream);
            const auto sourceGate = Read<float>(stream);
            const auto sourceAcquireHold = Read<float>(stream);
            const auto sourceChaseDistance = Read<float>(stream);
            const auto sourceGateHolds = Read<std::int32_t>(stream);
            const auto sourceMotion = Read<std::int32_t>(stream);
            const auto events = Read<std::uint32_t>(stream);
            if (!stream) return false;

            pursuit.BeginFrame(input);
            const auto& state = pursuit.EndMovement(Yes(flags, 1024), finalDistance);
            checks.Equal("warning stage", state.warning.Stage(), sourceStage);
            checks.Near("warning run", state.warning.RunSeconds(), sourceWarnings);
            checks.Near("warning stage-2 run", state.warning.Stage2Seconds(), sourceStage2);
            checks.Near("Spotting", state.spotting, sourceSpot);
            checks.Near("lock hold", state.holdSeconds, sourceHold);
            checks.Near("lose meter", state.loseSeconds, sourceLose);
            checks.Near("far unseen", state.farUnseenSeconds, sourceFar);
            checks.Near("last gate hold seconds", state.lastGateHoldSeconds, sourceGate);
            checks.Near("last acquisition hold", state.lastLockOnHoldSeconds, sourceAcquireHold);
            checks.Near("last chase start distance", state.lastChaseStartMetres, sourceChaseDistance);
            checks.Equal("gate holds", state.gateHolds, sourceGateHolds);
            if (sourceMotion != static_cast<int>(PursuitMotion::BreakDoor))
                checks.Equal("motion", static_cast<int>(state.motion), sourceMotion);
            checks.Equal("latched", state.lockedOn, Yes(events, 1));
            checks.Equal("almost stopped", state.almostStopped, Yes(events, 2));
            checks.Equal("acquired", state.events.acquired, Yes(events, 4));
            checks.Equal("chase started", state.events.chaseStarted, Yes(events, 8));
            checks.Equal("almost event", state.events.almost, Yes(events, 16));
            checks.Equal("replan", state.events.replan, Yes(events, 32));
            checks.Equal("lost", state.events.lost != LostPursuit::None, Yes(events, 64));
            checks.Equal("exit", state.events.exitApproach, Yes(events, 128));
            acquisitions += state.events.acquired;
            starts += state.events.chaseStarted;
            losses += state.events.lost != LostPursuit::None;
            exits += state.events.exitApproach;
            almosts += state.events.almost;
        }
    }
    std::cout << scenarioCount << " Unity sequences, " << scenarioCount * frameCount << " frames, " << acquisitions
              << " lock-ons, " << starts << " chase starts, " << losses << " lost chases, " << exits
              << " exits and " << almosts << " almost events\n";
    return stream.peek() == EOF && acquisitions && starts && losses && exits && almosts;
}

} // namespace

int main(int argc, char** argv) {
    Checks checks;
    BoundaryChecks(checks);
    if (argc > 2 || (argc == 2 && !Compare(argv[1], checks))) {
        std::cerr << "Could not read the requested Unity pursuit fixture or cover required transitions.\n";
        return 2;
    }
    std::cout << checks.comparisons << " comparisons, max float delta " << checks.maxDifference
              << ", " << checks.failures << " mismatches\n";
    return checks.failures == 0 ? 0 : 1;
}
