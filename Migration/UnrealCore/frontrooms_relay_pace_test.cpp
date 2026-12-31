#include "FrontRoomsPaceGoldens.hpp"
#include "FrontRoomsSweepGoldens.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

namespace {

void Expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void WindowChecks() {
    LearningWindow window;
    Expect(!window.Tick(300.f, 2) && !window.HasOpened(), "time before the first placement does not count");
    Expect(window.Open() && !window.Open(), "the window opens once a run");
    Expect(!window.Tick(1.f, 1) && !window.Tick(1.f, 2) && window.Episodes() == 1, "one warning is one episode, however far it rises");
    Expect(!window.Tick(1.f, 0) && window.Tick(1.f, 1) && window.ClosedBy() == LearningWindow::Closed::Episodes, "the second warning closes it");
    Expect(!window.Open() && !window.IsOpen(), "a closed window stays closed");

    LearningWindow timed;
    timed.Open();
    Expect(!timed.Tick(239.f, 0) && timed.Tick(1.f, 0) && timed.ClosedBy() == LearningWindow::Closed::Seconds, "240 s close it too");
}

void NumberChecks() {
    const PaceRules old{}, now{true, true, true};
    constexpr float relax[]{70.f, 60.f, 55.f, 50.f, 45.f}, quiet[]{150.f, 135.f, 120.f, 105.f, 90.f};
    for (int tier = 1; tier <= 5; ++tier) {
        Expect(now.Numbers().At(tier).relaxSeconds == relax[tier - 1] && now.Numbers().At(tier).drySpellSeconds == quiet[tier - 1],
            "the paced tiers rest 70 to 45 s and sweep after 150 to 90 s of quiet");
        Expect(old.Numbers().At(tier).relaxSeconds == Rules{}.At(tier).relaxSeconds, "the switch off keeps the older rests");
    }
    Expect(now.FirstSendSeconds() == 60.f && old.FirstSendSeconds() == 180.f, "the first send");

    const auto ordinary = SweepRules::Of(true, 0, false), nearest = SweepRules::Of(true, 2, true), before = SweepRules::Of(false, 0, false);
    Expect(ordinary.nearest == 0 && ordinary.bands[0].minWarning == 14.f && ordinary.bands[0].maxWarning == 22.f, "paced sweeps pass at 14 to 22 m");
    Expect(before.bands[0].minWarning == 21.f && before.bands[0].maxWarning == 30.f, "older sweeps pass at 21 to 30 m");
    Expect(SweepRules::Of(true, 0, true).nearest == 1 && nearest.nearest == 2, "each step and the window bring the first band nearer, two at most");
}

// A quiet visit steps the next sweep nearer and costs no rest; one that is noticed resets both.
void GuaranteeChecks() {
    Director director;
    RunPace pace;
    pace.Begin(director, {true, true, false});
    director.SetTier(3);
    director.Arm();
    const auto visit = [&](bool noticed) {
        int seconds = 0;
        while (director.Read().phase != Phase::Pending && seconds++ < 400) director.Tick(1.f);
        Expect(director.Read().phase == Phase::Pending && director.Read().pending->cause == Cause::Sweep, "quiet sends a sweep");
        director.ResolvePending(true);
        director.SetOnMap(true);
        if (noticed) director.NotePerceived(Noticed::Seen);
        director.Tick(1.f);
        director.SetOnMap(false);
        director.NotifyAway(AwayReason::GiveUp);
        return seconds;
    };
    visit(false);
    Expect(director.SweepStep() == 1 && director.Read().phase == Phase::BuildUp, "nobody noticed: the next sweep is nearer, with no rest first");
    visit(false);
    visit(false);
    Expect(director.SweepStep() == Director::CloserSteps, "two steps at most");
    visit(true);
    Expect(director.SweepStep() == 0 && director.Read().phase == Phase::Relax, "noticed: it starts over, with a rest");
}

void WayChecks() {
    // Ten cells in a row, a shut door between the fourth and the fifth.
    const auto built = [](GridCoord cell) { return cell.y == 0 && cell.x >= 0 && cell.x < 10; };
    const auto passage = [&](GridCoord a, GridCoord b) -> AcousticPassage {
        if (!built(a) || !built(b)) return {};
        return std::min(a.x, b.x) == 3 ? AcousticPassage{EdgeKind::Door, ShutOpening} : AcousticPassage{EdgeKind::Open, 0.f};
    };
    RelayWay way;
    Expect(!way.Found() && way.Body({0, 0}) == Unreachable, "no Relay, no way");
    way.Build({1.5f, 0.f, 1.5f}, false, {1.f, 0.f, 0.f}, built, passage);
    Expect(way.Body({0, 0}) == 0.f && way.Body({3, 0}) == 9.f && way.Body({4, 0}) == 21.f, "a shut door costs 9 m of way");
    Expect(way.Ahead({4, 0}) == 21.f && !way.AheadCell(), "it leans nowhere while it stands");
    way.Build({1.5f, 0.f, 1.5f}, true, {1.f, 0.f, 0.f}, built, passage);
    Expect(way.AheadCell() == std::optional<GridCoord>({5, 0}) && std::abs(way.Ahead({5, 0}) - 7.51f) < 1e-4f, "walking, it leans five cells ahead");
    Expect(way.Body({5, 0}) == 24.f, "its own way does not lean");

    run_rooms::PlainCorridor room;
    room.cells = {{2, 0}, {3, 0}};
    room.beyond = {4, 0};
    Expect(!RunGuard(&room, {6, 0}) && RunGuard(&room, {5, 0}) && !RunGuard(nullptr, {2, 0}), "a call within two cells of the room is a call into it");
    const RunGuard guard(&room, {2, 0});
    Expect(guard.Shuts({4, 0}, {3, 0}) && guard.Shuts({3, 0}, {4, 0}) && !guard.Shuts({2, 0}, {3, 0}), "only the goal door is shut");
    Expect(guard.Holds({4, 0}) && guard.Holds({2, 0}) && !guard.Holds({1, 0}), "nobody arrives in the room or just beyond it");
}

bool Same(const std::string& folder, const char* name, const std::vector<std::string>& lines) {
    std::ifstream golden(folder + "/" + name);
    const auto result = rule_goldens::Compare(name, golden, lines);
    std::cout << name << ": " << result.records << " records, " << result.different << " different from Unity's\n";
    for (const auto& line : result.first) std::cout << "  " << line << '\n';
    return result.Passed();
}

} // namespace

// With a folder of Unity's exports it also plays the paced runs and the walks round the Run! rooms against them.
int main(int argc, char** argv) {
    try {
        WindowChecks();
        NumberChecks();
        GuaranteeChecks();
        WayChecks();
        if (argc > 1) {
            std::ifstream guards(std::string(argv[1]) + "/guards.txt");
            const bool pace = Same(argv[1], "pace.txt", rule_goldens::PlayPace());
            if (!Same(argv[1], "guards.txt", rule_goldens::PlayGuards(guards)) || !pace) return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Relay pace checks passed\n";
}
