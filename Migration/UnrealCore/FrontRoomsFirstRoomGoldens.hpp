#pragma once

#include "FrontRoomsFirstRoom.hpp"
#include "FrontRoomsHallScene.hpp"
#include "FrontRoomsSweepGoldens.hpp"
#include "FrontRoomsTraceGoldens.hpp"

#include <array>
#include <istream>

// Floor 1's first room by the scripts of Unity's FrontRoomsUnrealRuleGoldens.FirstRoom: its one door and the places of the scene behind
// the glass, the scene frame by frame, and rolled play at the desk.
namespace frontrooms::migration::rule_goldens {

inline constexpr int RoomSeeds = 61, SceneFloors = 8, SceneCases = 13, DeskRuns = 60;

inline std::int32_t RoomSeed(int index) { return index == 0 ? 20656951 : OfficialSeeds(index).back(); }

// first-room.txt
inline std::string PlayRoom(MapSettings settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, int index) {
    settings.seed = RoomSeed(index);
    MapGenerator generator(settings, modules);
    auto plan = PlanStartGroup(generator, station, {85, 2}, 20, nullptr, true);
    if (!plan) return Line(settings.seed, 0);
    plan->SetReceptionDoors(true, true);
    plan->carve.InstallBorders(generator);
    const auto& l = plan->layout;
    std::vector<GridCoord> cells{l.e1In, l.e1Out, l.e2In, l.e2Out}, chunks;
    if (l.HasGallery()) for (int i = 0; i < l.galleryLength; ++i) cells.push_back(l.Gallery(i));
    Digest hash;
    for (const auto cell : cells) {
        const auto chunk = MapGenerator::ChunkOf(cell);
        if (std::find(chunks.begin(), chunks.end(), chunk) != chunks.end()) continue;
        chunks.push_back(chunk);
        auto made = generator.Generate(chunk, 0, 1);
        plan->carve.Apply(generator, made);
        AddChunk(hash, generator, made);
    }
    EdgeKind e1{}, e2{};
    plan->carve.TryForced(l.e1In, l.e1Out, e1);
    plan->carve.TryForced(l.e2In, l.e2Out, e2);
    auto text = Line(settings.seed, l.gallerySide, l.galleryRow, l.galleryLength, l.galleryArchSide, static_cast<int>(e1), static_cast<int>(e2)) + " " + hash.Text();
    if (!l.HasGallery()) return text;
    const hall_scene::Places places(l, settings.seed);
    for (const auto at : {places.Pane(), places.On(hall_scene::StandMetres), places.On(hall_scene::StopMetres), places.Phone(),
            places.outside, places.inside, places.line, places.gone})
        text += " " + Line(Millimetres(at.x), Millimetres(at.z));
    return text;
}

struct SceneCase final { bool signedIn, seen, phone; int callStage, callLeg, chase, step; };
inline constexpr std::array<SceneCase, SceneCases> TheSceneCases{{
    {false, true, true, -1, 0, 4200, 0}, {false, false, true, -1, 0, 4200, 1}, {true, true, true, -1, 0, 4400, 2}, {true, false, true, -1, 0, 4200, 2},
    {true, true, true, 2, 0, 4200, 0}, {true, true, true, 2, 3, 4200, 2}, {true, true, true, 3, 0, 4300, 1}, {true, false, true, 3, 0, 4200, 2},
    {true, true, true, 4, 0, 4200, 2}, {true, true, true, 5, 0, 4200, 0}, {true, true, true, 8, 0, 4200, 2}, {true, true, true, 11, 0, 4200, 1},
    {true, true, false, -1, 0, 4200, 2},
}};

// The seeds of first-room-scene.txt: the first official ones whose floor has the hall.
inline std::vector<std::int32_t> SceneSeeds(MapSettings settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station) {
    std::vector<std::int32_t> seeds;
    for (const auto seed : OfficialSeeds(40)) {
        if (static_cast<int>(seeds.size()) == SceneFloors) break;
        settings.seed = seed;
        MapGenerator generator(settings, modules);
        if (const auto plan = PlanStartGroup(generator, station, {85, 2}, 20, nullptr, true); plan && plan->layout.HasGallery()) seeds.push_back(seed);
    }
    return seeds;
}

// One floor of first-room-scene.txt. Its ninth column, the body's turn, goes through TakeTurns first.
inline std::vector<std::string> PlayScenes(MapSettings settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, std::int32_t seed) {
    using namespace hall_scene;
    settings.seed = seed;
    MapGenerator generator(settings, modules);
    const auto plan = PlanStartGroup(generator, station, {85, 2}, 20, nullptr, true);
    std::vector<std::string> lines;
    if (!plan) return lines;
    const auto& l = plan->layout;
    constexpr float Cell = MapConstants::CellSizeMeters;
    for (int index = 0; index < SceneCases; ++index) {
        const auto& given = TheSceneCases[index];
        Input in;
        in.keyTaken = true;
        in.signedIn = given.signedIn;
        in.seen = in.paneInView = given.seen;
        in.phoneStands = given.phone;
        in.chaseSpeed = given.chase / 1000.f;
        in.player = given.seen ? Point{l.station.x * Cell + 9.6f, 0.f, l.station.y * Cell + 10.4f} : Point{(l.e1Out.x + .5f) * Cell, 0.f, (l.e1Out.y + .5f) * Cell};
        lines.push_back(Line(seed, index, -1, given.signedIn, given.seen, given.phone, given.callStage, given.callLeg, given.chase, given.step,
            Millimetres(in.player.x), Millimetres(in.player.z)));
        Scene scene{Places(l, seed)};
        scene.SetClock(37.5f);
        Rolls roll(seed + index);
        Digest hash;
        int last = -1, after = 0;
        bool called = false;
        for (int frame = 0; frame < 20000 && after < 20; ++frame) {
            in.seconds = given.step == 0 ? 1.f / 60.f : given.step == 1 ? 1.f / 30.f : (5 + roll.Roll(36)) / 1000.f;
            const bool over = scene.Now() >= Stage::Done;
            scene.Step(in);
            if (over) ++after;
            if (!called && static_cast<int>(scene.Now()) == given.callStage && (scene.Now() != Stage::Walk || scene.Leg() >= given.callLeg)) {
                called = true;
                scene.Call(in);
            }
            const auto at = scene.Feet();
            const int stage = static_cast<int>(scene.Now());
            const std::array<int, 8> flags{scene.Moving(), scene.Near(), scene.Charged(), scene.HasRung(), scene.Ringing() && given.phone, scene.LineRings(),
                scene.WasSeen(), scene.WasSeenToPhone()};
            hash.Add(stage, scene.Leg(), Millimetres(at.x), Millimetres(at.z));
            for (const int flag : flags) hash.Add(flag);
            if (stage != last || frame % 15 == 0) {
                lines.push_back(Line(seed, index, frame, Millimetres(scene.Clock() - 37.5f), stage, scene.Leg(), Millimetres(at.x), Millimetres(at.z),
                    static_cast<int>(std::floor(scene.Yaw() * 100.0 + .5))) + " " + Line(flags[0], flags[1], flags[2], flags[3], flags[4], flags[5], flags[6], flags[7]));
                last = stage;
            }
            if (after == 20) lines.push_back(Line(seed, index, -2, frame) + " " + hash.Text());
        }
    }
    return lines;
}

// Unity turns the body by quaternions in single precision, this port by its angle: they part by up to a seventh of a degree. Within that the
// port's line takes Unity's value, so that the rest can be compared letter for letter.
inline std::vector<std::string> TakeTurns(std::vector<std::string> lines, std::istream& golden) {
    std::vector<std::string> theirs;
    for (std::string line; std::getline(golden, line);) if (!line.empty() && line[0] != '#') theirs.push_back(line);
    const auto column = [](const std::string& line) {
        std::size_t from = 0;
        for (int skip = 0; skip < 8 && from != std::string::npos; ++skip) from = line.find(' ', from + 1);
        return from == std::string::npos ? std::pair{from, from} : std::pair{from + 1, line.find(' ', from + 1)};
    };
    for (std::size_t i = 0; i < std::min(lines.size(), theirs.size()); ++i) {
        const auto a = column(lines[i]), b = column(theirs[i]);
        if (a.second == std::string::npos || b.second == std::string::npos) continue;
        const int mine = std::stoi(lines[i].substr(a.first)), other = std::stoi(theirs[i].substr(b.first));
        const int apart = std::abs(mine - other) % 36000;
        if (std::min(apart, 36000 - apart) <= 15) lines[i].replace(a.first, a.second - a.first, theirs[i].substr(b.first, b.second - b.first));
    }
    return lines;
}

// The glass of the terminal's monitor, as its kit has it.
inline constexpr first_room::Place TerminalGlass{first_room::TerminalAt.x, first_room::TerminalAt.y + .248f, first_room::TerminalAt.z + .19f};
inline constexpr std::array<first_room::Place, 11> DeskEyes{{
    {10.44f, 1.62f, 9.02f}, {10.44f, 1.62f, 9.76f}, {10.44f, 1.62f, 9.78f}, {11.85f, 1.62f, 8.72f}, {11.95f, 1.62f, 8.9f}, {9.2f, 1.62f, 9.1f},
    {8.91f, 1.62f, 8.4f}, {8.89f, 1.62f, 8.4f}, {10.44f, 1.62f, 7.7f}, {9.6f, 1.62f, 10.4f}, {7.5f, 1.62f, 3.f},
}};

// first-room-desk.txt
inline std::vector<std::string> PlayDesk() {
    using namespace first_room;
    std::vector<std::string> lines;
    auto places = Line(-1, Millimetres(TerminalGlass.x), Millimetres(TerminalGlass.y), Millimetres(TerminalGlass.z));
    for (const auto eye : DeskEyes) places += " " + Line(OnGuardSide(eye.x, eye.z), ReachesReader(eye, TerminalGlass));
    lines.push_back(places);
    for (int run = 0; run < DeskRuns; ++run) {
        const bool raiseSignsIn = run % 4 != 3;
        Desk desk(true, raiseSignsIn);
        int taken = -1, signedIn = -1, key = -1, refused = -1, held = -1, opened = -1, byCap = -1, refusals = 0, holds = 0, opens = 0;
        Rolls roll(run * 977 + 5);
        Digest hash;
        bool raised = false, check = false, coming = false;
        int eye = 0;
        for (int now = 0; now < 1400; ++now) {
            const float dt = (5 + roll.Roll(150)) / 1000.f;
            if (roll.Roll(30) == 0) raised = !raised;
            if (roll.Roll(25) == 0) eye = roll.Roll(static_cast<int>(DeskEyes.size()));
            if (roll.Roll(run % 3 == 0 ? 700 : 160) == 0) check = !check;
            const int act = roll.Roll(60);
            if (act == 0 && desk.PhoneOnDesk()) {
                coming = roll.Roll(2) == 0;
                desk.TakePhone();
                taken = now;
            } else if (act == 1 && key < 0) key = now;
            else if (act == 2 && desk.Pages() == PagesAfter) desk.OpenMemo(PassMemo, key >= 0);
            else if (act == 3 && desk.Pages() == PagesAfter) desk.OpenMemo(UnlockMemo, key >= 0);
            desk.Hold(raised, coming, ReachesReader(DeskEyes[eye], TerminalGlass), dt);
            if (raised) coming = false;
            desk.FloorCheck(check, dt);
            const auto news = desk.TakeNews();
            if (news.signedIn) signedIn = now;
            if (news.refused && ++refusals == 1) refused = now;
            if (news.held && ++holds == 1) held = now;
            if (news.opened) { ++opens; opened = now; }
            if (news.waited) byCap = *news.waited;
            hash.Add(desk.PhoneOnDesk(), desk.SignedIn(), desk.Open(), desk.Waiting(), desk.RaisedByTake(), desk.NeedsRaise(), desk.SignedInByRaise(), desk.Pages(),
                Millimetres(desk.Progress()), desk.Door());
        }
        lines.push_back(Line(run, raiseSignsIn, taken, signedIn, key, refused, held, opened, byCap, desk.SignedInByRaise(), refusals, holds, opens) + " " + hash.Text());
    }
    return lines;
}

} // namespace frontrooms::migration::rule_goldens
