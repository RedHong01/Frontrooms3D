#include "FrontRoomsFirstRoomGoldens.hpp"
#include "FrontRoomsFirstVisitGoldens.hpp"
#include "FrontRoomsGoldenInputs.hpp"
#include "FrontRoomsLampGoldens.hpp"
#include "FrontRoomsPaceGoldens.hpp"
#include "FrontRoomsSweepGoldens.hpp"
#include "FrontRoomsTraceGoldens.hpp"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <functional>
#include <iostream>
#include <thread>

using namespace frontrooms::migration;
using namespace frontrooms::migration::rule_goldens;

namespace {

template<class Work> void InParallel(int count, Work&& work) {
    std::atomic<int> next{0};
    std::vector<std::thread> threads;
    const int most = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, 8);
    for (int thread = 0; thread < std::min(count, most); ++thread)
        threads.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
    for (auto& thread : threads) thread.join();
}

class Folder final {
public:
    explicit Folder(std::string path) : path_(std::move(path)) {}

    std::ifstream Open(const char* name) const { return std::ifstream(path_ + "/" + name); }
    void Compare(const char* name, const std::vector<std::string>& lines) {
        auto golden = Open(name);
        const auto result = rule_goldens::Compare(name, golden, lines);
        std::cout << name << ": " << result.records << " records, " << result.different << " different from Unity's\n";
        for (const auto& line : result.first) std::cout << "  " << line << '\n';
        passed_ &= result.Passed();
    }
    bool Passed() const { return passed_; }

private:
    std::string path_;
    bool passed_ = true;
};

template<class Play> std::vector<std::string> Floors(int count, Play&& play) {
    std::vector<std::vector<std::string>> floors(count);
    InParallel(count, [&](int floor) { floors[floor] = play(floor); });
    std::vector<std::string> lines;
    for (const auto& floor : floors) lines.insert(lines.end(), floor.begin(), floor.end());
    return lines;
}

std::string Beside(const char* source) {
    const auto folder = std::filesystem::path(source).parent_path() / "Goldens" / "c6fbf18f";
    return (std::filesystem::exists(folder) ? folder : std::filesystem::path("Goldens") / "c6fbf18f").string();
}

} // namespace

// Every golden file of a folder, or of this revision's, against the port's rules: no editor needed.
int main(int argc, char** argv) {
    try {
        const std::string path = argc > 1 ? argv[1] : Beside(__FILE__);
        const auto inputs = ReadInputs(path);
        std::cout << "Unity " << inputs.source << '\n';
        Folder folder(path);

        folder.Compare("maps.txt", Maps(inputs.settings, inputs.modules));

        std::vector<Played> runs(PlayedRuns);
        InParallel(PlayedRuns, [&](int run) { runs[run] = PlayRun(inputs.settings, inputs.modules, inputs.stations, run); });
        Played played;
        for (auto& run : runs) Append(played, std::move(run));
        folder.Compare("floors.txt", played.floors);
        folder.Compare("runs.txt", played.runs);

        std::vector<std::string> pace(PaceRun::Runs);
        InParallel(PaceRun::Runs, [&](int run) { pace[run] = PaceRun(run).Play(); });
        folder.Compare("pace.txt", pace);

        auto sweeps = folder.Open("sweeps.txt"), guards = folder.Open("guards.txt");
        const auto ways = PlayWays(inputs.settings, inputs.modules, sweeps);
        folder.Compare("sweeps.txt", ways.sweeps);
        folder.Compare("ways.txt", ways.ways);
        folder.Compare("guards.txt", PlayGuards(guards));
        auto first = folder.Open("first.txt");
        folder.Compare("first.txt", PlayFirstVisits(inputs.settings, inputs.modules, inputs.stations, first));

        const auto seeds = OfficialSeeds(100);
        auto bursts = folder.Open("lamps-bursts.txt");
        folder.Compare("lamps-odds.txt", lamp_goldens::Odds());
        folder.Compare("lamps-kinds.txt", Floors(static_cast<int>(seeds.size()), [&](int seed) {
            return lamp_goldens::Kinds(inputs.settings, inputs.modules, seeds[seed]);
        }));
        folder.Compare("lamps-bands.txt", lamp_goldens::Bands());
        folder.Compare("lamps-level.txt", lamp_goldens::Levels());
        folder.Compare("lamps-near.txt", lamp_goldens::Near());
        folder.Compare("lamps-bursts.txt", lamp_goldens::Bursts(bursts));

        const auto on = [&](auto play) {
            return [&, play](int floor) { return play(inputs.settings, inputs.modules, inputs.stations.start, floor); };
        };
        auto records = folder.Open("records.txt");
        folder.Compare("circuits.txt", Floors(CircuitFloors, on(PlayCircuits)));
        folder.Compare("traces.txt", Floors(TraceFloors, on(PlayTraces)));
        folder.Compare("arrows.txt", Floors(TraceFloors, on(PlayArrows)));
        folder.Compare("records.txt", PlayRecords(records));

        auto rooms = inputs.settings;
        rooms.doorRooms = true;
        std::vector<std::string> room(RoomSeeds);
        InParallel(RoomSeeds, [&](int index) { room[index] = PlayRoom(rooms, inputs.modules, inputs.stations.start, index); });
        folder.Compare("first-room.txt", room);
        const auto halls = SceneSeeds(rooms, inputs.modules, inputs.stations.start);
        auto scenes = folder.Open("first-room-scene.txt");
        folder.Compare("first-room-scene.txt", TakeTurns(Floors(static_cast<int>(halls.size()), [&](int hall) {
            return PlayScenes(rooms, inputs.modules, inputs.stations.start, halls[hall]);
        }), scenes));
        folder.Compare("first-room-desk.txt", PlayDesk());
        if (!folder.Passed()) return 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Rule golden checks passed\n";
}
