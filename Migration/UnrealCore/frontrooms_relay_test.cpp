#include "FrontRoomsRelayAcoustics.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

namespace {

void Expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void Near(float actual, float expected, const char* message) {
    Expect(actual == expected || std::abs(actual - expected) < .0001f, message);
}

template <class T>
T Read(std::istream& in) {
    T value{};
    in.read(reinterpret_cast<char*>(&value), sizeof(value));
    Expect(static_cast<bool>(in), "Unity relay oracle ended early");
    return value;
}

bool ReadBool(std::istream& in) {
    return Read<std::uint8_t>(in) != 0;
}

void DirectorChecks() {
    Director director;
    director.SetTier(3);
    director.HoldFirstCall(true);
    director.Arm();
    director.Tick(120.f);
    Near(director.Read().relaxRemaining, 59.f, "large ticks clamp to one second");
    for (int i = 0; i < 59; ++i) director.Tick(1.f);
    for (int i = 0; i < 3; ++i) director.Disturb(Disturbance::Slam, {static_cast<float>(i), 0.f, 0.f});
    Expect(director.Read().phase == Phase::BuildUp && director.Read().attention == 56.f &&
        !director.Read().pending, "held opening still accumulates Attention");
    Expect(!director.DeviceTrigger({2.f, 0.f, 3.f}, "station") && director.Read().hasQueuedDevice,
        "held opening queues audible device");
    director.HoldFirstCall(false);
    Expect(director.Read().pending && director.Read().pending->queued, "release sends queued device");
    Expect(director.ResolvePending(true), "accept actual placement");
    director.SetOnMap(true);
    director.NotifyStage(2);
    director.NotifyPlayerPerceivesRelay(true);
    director.NotifyAlmostSeen(true);
    director.Tick(1.f);
    Near(director.Read().pressure, 5.f, "use highest applicable Pressure rate");
    director.NotifyChaseStarted();
    for (int i = 0; i < 4; ++i) director.Tick(1.f);
    Expect(director.Read().lockOns == 0, "short chases don't count against lock-on cap");
    director.Tick(1.f);
    Expect(director.Read().lockOns == 1, "five-second chase counts once");
    director.DeviceTrigger({3.f, 0.f, 4.f}, "queued");
    director.Disarm();
    Expect(director.Read().phase == Phase::Dormant && !director.Read().hasQueuedDevice &&
        !director.Read().onMap && !director.Read().warningFelt && director.Read().tier == 3,
        "parking clears the floor and preserves tier");
    director.Arm();
    Near(director.Read().relaxRemaining, 60.f, "next floor restarts the same arrival grace");
}

void HearingChecks() {
    PathField field;
    auto built = [](GridCoord c) { return c.y == 0 && c.x >= 0 && c.x <= 2; };
    float doorCost = ShutOpening;
    const auto passage = [&doorCost](GridCoord a, GridCoord b) {
        if (a.x == 0 || b.x == 0) return AcousticPassage{EdgeKind::Door, doorCost};
        return AcousticPassage{EdgeKind::Open, 0.f};
    };

    HearingContext input;
    input.listener = {2, 0};
    input.released = true;
    input.loudness = 12.f;
    auto result = MeasureHearing(input, field, built, passage);
    Expect(result.result == Hearing::OutOfRange, "closed opening muffles sound");
    Near(result.route.metres, 15.f, "shut opening path cost");

    input.loudness = Loudness(NoiseKind::Barge);
    result = MeasureHearing(input, field, built, passage);
    Expect(result.result == Hearing::Heard && result.errorCells == 3, "shut opening beyond half-range degrades precision");

    doorCost = AjarOpening;
    input.loudness = 12.f;
    result = MeasureHearing(input, field, built, passage);
    Expect(result.result == Hearing::Heard && result.errorCells == 2, "ajar opening uses its separate attenuation");
    Near(result.route.metres, 10.f, "ajar opening path cost");

    input.otherSideOfOpening = GridCoord{1, 0};
    input.metresFromOpening = .20f;
    result = MeasureHearing(input, field, built, passage);
    Near(result.route.metres, 3.f, "sound at a door roots on both faces");
    input.metresFromOpening = .21f;
    result = MeasureHearing(input, field, built, passage);
    Near(result.route.metres, 10.f, "a step beside a door doesn't root on two faces");

    input.exitFront = GridCoord{1, 0};
    input.metresIntoExit = .051f;
    Expect(MeasureHearing(input, field, built, passage).result == Hearing::Deaf, "sound inside the stairs is excluded");
    input.metresIntoExit = .05f;
    result = MeasureHearing(input, field, built, passage);
    Expect(result.result == Hearing::Heard && result.sourceCell == GridCoord{1, 0} && !result.otherSideOfOpening,
        "EXIT-door noise belongs only to the approach side");

    input.withdrawing = true;
    result = MeasureHearing(input, field, built, passage);
    Near(result.range, 6.f, "withdrawal halves hearing range");
    input.cautiousLookUsed = true;
    Expect(MeasureHearing(input, field, built, passage).result == Hearing::Deaf, "withdrawal only listens once");
    input.chasing = true;
    input.seesPlayer = true;
    Expect(MeasureHearing(input, field, built, passage).result == Hearing::Deaf, "sight suppresses acoustic retarget during chase");
}

void ApplyLine(Director& director, const std::string& line) {
    std::istringstream input(line);
    std::string op;
    input >> op;
    auto integer = [&input] { int value = 0; input >> value; return value; };
    auto number = [&input] { float value = 0.f; input >> value; return value; };
    auto point = [&number] { return Point{number(), 0.f, number()}; };
    if (op == "tier") director.SetTier(integer());
    else if (op == "hold") director.HoldFirstCall(integer() != 0);
    else if (op == "arm") director.Arm();
    else if (op == "tick") {
        const float dt = number();
        const int count = integer();
        for (int i = 0; i < count; ++i) director.Tick(dt);
    } else if (op == "disturb") {
        const auto kind = static_cast<Disturbance>(integer());
        const Point at = point();
        const auto source = static_cast<Source>(integer());
        director.Disturb(kind, at, source, integer() != 0);
    } else if (op == "device") {
        const Point at = point();
        std::string device;
        input >> device;
        director.DeviceTrigger(at, device);
    } else if (op == "resolve") {
        const bool ok = integer() != 0;
        const Point at = point();
        director.ResolvePending(ok, at, integer());
    } else if (op == "release") director.ReleaseQueued();
    else if (op == "onmap") director.SetOnMap(integer() != 0);
    else if (op == "sanctuary") director.SetSanctuary(integer() != 0);
    else if (op == "stage") director.NotifyStage(integer());
    else if (op == "perceive") director.NotifyPlayerPerceivesRelay(integer() != 0);
    else if (op == "almost") director.NotifyAlmostSeen(integer() != 0);
    else if (op == "acquire") director.NotifyTargetAcquired();
    else if (op == "chaseStart") director.NotifyChaseStarted();
    else if (op == "chaseEnd") director.NotifyChaseEnded();
    else if (op == "disarm") director.Disarm();
    else if (op == "giveUp") director.NotifyGaveUp();
    else if (op == "redispatch") {
        const Point at = point();
        director.RedispatchDevice(at, integer() != 0);
    } else if (op == "handoff") {
        const Point at = point();
        director.RequestHandoff(at, integer());
    } else if (op == "away") director.NotifyAway(static_cast<AwayReason>(integer()));
    else throw std::runtime_error("unrecognized Unity oracle operation: " + op);
}

void CheckState(std::istream& oracle, const DirectorState& s, const std::vector<int>& events) {
    Expect(static_cast<int>(s.phase) == Read<int>(oracle), "phase");
    Expect(s.tier == Read<int>(oracle), "tier");
    Expect(s.stage == Read<int>(oracle), "stage");
    Expect(s.redispatches == Read<int>(oracle), "redispatches");
    Expect(s.lockOns == Read<int>(oracle), "lock-on count");
    Expect(s.armed == ReadBool(oracle), "armed");
    Expect(s.onMap == ReadBool(oracle), "on map");
    Expect(s.warningFelt == ReadBool(oracle), "warning");
    Expect(s.firstRunGrace == ReadBool(oracle), "first grace");
    Expect(s.firstCallHeld == ReadBool(oracle), "first call held");
    Expect(s.hasQueuedDevice == ReadBool(oracle), "queued device");
    Near(s.attention, Read<float>(oracle), "Attention");
    Near(s.pressure, Read<float>(oracle), "Pressure");
    Near(s.phaseTime, Read<float>(oracle), "phase time");
    Near(s.pendingTime, Read<float>(oracle), "pending time");
    Near(s.drySpell, Read<float>(oracle), "dry spell");
    Near(s.relaxRemaining, Read<float>(oracle), "relax time");
    Near(s.encounterTime, Read<float>(oracle), "encounter time");
    Expect(s.pending.has_value() == ReadBool(oracle), "pending call");
    if (s.pending) {
        const Call& call = *s.pending;
        Expect(static_cast<int>(call.cause) == Read<int>(oracle), "pending cause");
        Near(call.estimate.x, Read<float>(oracle), "pending x");
        Near(call.estimate.z, Read<float>(oracle), "pending z");
        Expect(call.errorCells == Read<int>(oracle), "pending error cells");
        Expect(call.explicitCall == ReadBool(oracle), "pending explicit call");
        Expect(call.queued == ReadBool(oracle), "pending queued origin");
        Near(call.attention, Read<float>(oracle), "pending Attention");
    }
    Expect(static_cast<int>(events.size()) == Read<int>(oracle), "event count");
    for (int event : events) Expect(event == Read<int>(oracle), "event order and payload");
}

void CheckOracle(const char* scenario, const char* fixture) {
    std::ifstream script(scenario);
    std::ifstream oracle(fixture, std::ios::binary);
    Expect(script.is_open() && oracle.is_open(), "open Unity relay oracle inputs");
    const int steps = Read<int>(oracle);
    int eventsChecked = 0;
    Director director;
    std::vector<int> events;
    director.SetEventSink([&](const Event& event) {
        int detail = event.call ? static_cast<int>(event.call->cause) : 0;
        if (event.kind == EventKind::SendAwayRequested) detail = static_cast<int>(event.reason);
        events.push_back(1000 * static_cast<int>(event.kind) + 100 * static_cast<int>(event.phase) + detail);
    });

    for (int i = 0; i < steps; ++i) {
        std::string line;
        Expect(static_cast<bool>(std::getline(script, line)), "Unity scenario ended early");
        try {
            ApplyLine(director, line);
            CheckState(oracle, director.Read(), events);
        } catch (const std::exception& error) {
            std::cerr << "step " << (i + 1) << " " << line << " parity: ";
            throw std::runtime_error(error.what());
        }
        eventsChecked += static_cast<int>(events.size());
        events.clear();
    }

    const int pathCases = Read<int>(oracle);
    for (int i = 0; i < pathCases; ++i) {
        PathField field(i % 3 == 0 ? 19.f : 90.f);
        const auto built = [](GridCoord cell) {
            return cell.x >= 0 && cell.x < 6 && cell.y >= 0 && cell.y < 6 && (cell.x != 3 || cell.y != 2);
        };
        const auto edge = [scenarioIndex = i % 5](GridCoord a, GridCoord b) {
            const int code = (17 * (a.x + b.x) + 29 * (a.y + b.y) + (a.x != b.x ? 13 : 7) + scenarioIndex * 23) % 17;
            const EdgeKind kind = code < 8 ? EdgeKind::Open : code < 10 ? EdgeKind::Arch :
                code < 13 ? EdgeKind::Door : code < 15 ? EdgeKind::Window : EdgeKind::Wall;
            const float cost = code == 11 ? AjarOpening : code == 12 || code == 14 ? ShutOpening : code < 15 ? 0.f : Unreachable;
            return AcousticPassage{kind, cost};
        };
        field.Build({i % 6, i / 6}, i % 2 == 0 ? std::optional<GridCoord>{{(i + 1) % 6, i / 6}} : std::nullopt, built, edge);
        Expect(field.Visited() == Read<int>(oracle), "Unity path field visited count");
        for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 6; ++x) {
            const Distance distance = field.At({x, y});
            Near(distance.metres, Read<float>(oracle), "Unity hearing distance");
            Near(distance.openingCost, Read<float>(oracle), "Unity hearing opening costs");
        }
    }

    Expect(oracle.peek() == std::char_traits<char>::eof(), "unexpected Relay oracle bytes");
    std::cout << "Unity Relay parity: " << steps << " director state samples, "
        << eventsChecked << " ordered events, " << pathCases * 36 << " hearing cells\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        DirectorChecks();
        HearingChecks();
        if (argc == 3) CheckOracle(argv[1], argv[2]);
        std::cout << "FrontRooms Relay director and hearing checks passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
