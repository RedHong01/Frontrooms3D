#pragma once

#include "FrontRoomsFloorStation.hpp"
#include "FrontRoomsRunRooms.hpp"
#include "FrontRoomsVestibuleSeed.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <istream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

// Plays the runs that Unity's FrontRoomsUnrealRuleGoldens played and writes the same lines, so the two texts compare
// line for line. Integers only: one record is one line, in the columns of its file's header.
namespace frontrooms::migration::rule_goldens {

// FNV-1a over 32-bit integers, low byte first.
class Digest final {
public:
    template<class... Values> void Add(Values... values) { (AddOne(static_cast<std::int32_t>(values)), ...); }

    std::string Text() const {
        char text[17];
        std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(hash_));
        return text;
    }

private:
    void AddOne(std::int32_t value) {
        for (int shift = 0; shift < 32; shift += 8) {
            hash_ ^= static_cast<std::uint8_t>(static_cast<std::uint32_t>(value) >> shift);
            hash_ *= UINT64_C(1099511628211);
        }
    }

    std::uint64_t hash_ = UINT64_C(14695981039346656037);
};

inline void AddChunk(Digest& d, const MapGenerator& generator, const ChunkSnapshot& c) {
    const auto millimetres = [](float metres) { return static_cast<std::int32_t>(std::floor(metres * 1000.0 + .5)); };
    d.Add(c.coord.x, c.coord.y, c.revision, c.tier, c.ownZone.id.x, c.ownZone.id.y, c.ownZone.height, c.ownZone.theme);
    for (int k = 0; k < MapConstants::CellsPerChunk; ++k)
        d.Add(c.zone[k].x, c.zone[k].y, c.height[k], c.east[k], c.north[k], c.lamp[k]);
    for (int k = 0; k < MapConstants::ChunkCells; ++k) d.Add(c.west[k], c.south[k]);
    for (std::size_t k = 0; k < c.pillar.size(); ++k) d.Add(c.pillar[k] ? 1 + static_cast<int>(c.pillarStyle[k]) : 0);
    d.Add(c.hasKey ? 1 : 0);
    if (c.hasKey) d.Add(c.keyCell.x, c.keyCell.y, c.keySiteCell.x, c.keySiteCell.y, c.keySpot ? 1 : 0);
    if (c.hasKey && c.keySpot) d.Add(millimetres(c.keyX), millimetres(c.keyZ), millimetres(c.keyY));
    d.Add(c.rooms.size());
    for (std::size_t r = 0; r < c.rooms.size(); ++r)
        d.Add(c.rooms[r].x, c.rooms[r].y, c.rooms[r].w, c.rooms[r].h, generator.ModuleOf(c, r) ? 1 : 0);
}

template<class... Values> std::string Line(Values... values) {
    std::string text;
    ((text += text.empty() ? "" : " ", text += std::to_string(static_cast<std::int32_t>(values))), ...);
    return text;
}

struct Comparison final {
    std::string name, source;
    int records = 0, different = 0;
    std::vector<std::string> first;

    bool Passed() const { return records > 0 && different == 0; }
};

// Reads the golden's records past its '#' lines and compares them with this port's, in order.
inline Comparison Compare(std::string name, std::istream& golden, const std::vector<std::string>& actual) {
    Comparison result;
    result.name = std::move(name);
    std::vector<std::string> columns;
    std::string line;
    std::size_t next = 0;
    const auto words = [](const std::string& text) {
        std::istringstream in(text);
        std::vector<std::string> list;
        for (std::string word; in >> word;) list.push_back(word);
        return list;
    };
    const auto differs = [&](std::string why) {
        ++result.different;
        if (result.first.size() < 12) result.first.push_back(std::move(why));
    };
    for (int number = 0; std::getline(golden, line); ++number) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '#') {
            const auto parts = words(line);
            if (number == 1 && parts.size() > 2) result.source = parts[2];
            if (number == 2) columns.assign(parts.begin() + 1, parts.end());
            continue;
        }
        ++result.records;
        if (next >= actual.size()) {
            differs("missing: " + line);
            continue;
        }
        const auto& mine = actual[next++];
        if (mine == line) continue;
        const auto a = words(line), b = words(mine);
        std::string why;
        for (std::size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
            const auto theirs = i < a.size() ? a[i] : "-", ours = i < b.size() ? b[i] : "-";
            if (i < 3) why += (i ? " " : "") + theirs;
            if (theirs != ours) why += " | " + (i < columns.size() ? columns[i] : std::to_string(i)) + " " + theirs + " here " + ours;
        }
        differs(std::move(why));
    }
    for (; next < actual.size(); ++next) differs("extra: " + actual[next]);
    return result;
}

inline std::vector<std::int32_t> OfficialSeeds(int count) {
    std::vector<std::int32_t> seeds;
    for (int i = 0; i < count; ++i) seeds.push_back(20261001 + i * 7919);
    return seeds;
}

// maps.txt: a hundred seeds at four revisions and tiers, 5 x 5 chunks each, with the rooms that end at doorways off and on.
inline std::vector<std::string> Maps(MapSettings settings, const std::vector<RoomModuleData>& modules, int seeds = 100) {
    std::vector<std::string> lines;
    constexpr std::array<std::array<int, 2>, 4> Ages{{{0, 1}, {1, 1}, {3, 2}, {7, 5}}};
    for (const bool rooms : {false, true}) {
        for (const auto seed : OfficialSeeds(seeds)) {
            settings.seed = seed;
            settings.doorRooms = rooms;
            for (const auto [revision, tier] : Ages) {
                MapGenerator generator(settings, modules);
                Digest digest;
                for (int y = -2; y <= 2; ++y)
                    for (int x = -2; x <= 2; ++x) AddChunk(digest, generator, generator.Generate({x, y}, revision, tier));
                lines.push_back(Line(seed, revision, tier, rooms) + " " + digest.Text());
            }
        }
    }
    return lines;
}

struct Stations final {
    StartGroupTemplate start;
    FloorStationTemplate waiting, desk;
};

struct Played final {
    std::vector<std::string> floors, runs, chunks;
};

// floors.txt and runs.txt: whole runs from the title's door, every floor planned and begun in the game's order.
// The pose seed and forty official ones, once at tier 1 all the way down and once on a ladder of tiers.
inline constexpr int PlayedSeeds = 41, PlayedRuns = 2 * PlayedSeeds;
inline std::int32_t PlayedSeed(int run) {
    const int r = run % PlayedSeeds;
    return r == 0 ? 20656951 : 20261001 + (r - 1) * 7919;
}

// listChunks also writes every chunk's own digest (run-chunks.txt), to find where a run differs.
inline Played PlayRun(MapSettings settings, const std::vector<RoomModuleData>& modules, const Stations& stations, int number, bool listChunks = false) {
    using namespace run_rooms;
    constexpr int LastFloor = 10, PlayRadius = 4;
    constexpr GridCoord TitleDoor{85, 2};
    constexpr float CellSize = MapConstants::CellSizeMeters;
    const int ladder = number / PlayedSeeds, r = number % PlayedSeeds;
    const auto runSeed = PlayedSeed(number);
    Played played;

    struct Exit { WalkableStairExit stair; bool walkable; int distance, bandMin, bandMax; bool widened, glass, corridor; int candidates; };
    const auto addFloor = [&](int ladder, int runSeed, int floor, int tier, bool gallery, std::int32_t seed, int tries, bool standard, bool placard,
        CellRect area, GridCoord door, const std::optional<Exit>& exit, const StartGroupLayout* layout, int theme, std::uint64_t hash) {
        const Exit none{};
        const auto& e = exit ? *exit : none;
        auto text = Line(ladder, runSeed, floor, tier, gallery, seed, tries, standard, placard, door.x, door.y, area.x, area.y, area.w, area.h,
            exit.has_value(), e.stair.exit.x, e.stair.exit.y, e.walkable, e.distance, e.bandMin, e.bandMax, e.widened, e.glass, e.corridor,
            e.stair.deadEnd, e.candidates, layout != nullptr, layout ? theme : -1, layout ? layout->station.x : 0, layout ? layout->station.y : 0);
        char code[18] = " -";
        if (layout) std::snprintf(code, sizeof(code), " %016llx", static_cast<unsigned long long>(hash));
        played.floors.push_back(text + code);
    };
    const auto inRing = [](CellRect area, GridCoord c) {
        return area.w > 0 && area.h > 0 && c.x >= area.x - 1 && c.x <= area.x + area.w && c.y >= area.y - 1 && c.y <= area.y + area.h;
    };

    settings.seed = runSeed;
    std::optional<Exit> exit;
    for (const bool gallery : {false, true}) {
        MapGenerator generator(settings, modules);
        const auto start = PlanStartGroup(generator, stations.start, TitleDoor, 20, nullptr, gallery);
        exit.reset();
        if (!start) {
            played.floors.push_back(Line(ladder, runSeed, 1, 1, gallery, runSeed, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0) + " -");
            continue;
        }
        const auto& l = start->layout;
        const auto stair = PlanWalkableStairExit(generator, *start);
        WalkableStairExit vestibule{l.front, l.exit, {l.exit.x, l.exit.y + 1}, {l.exit.x, l.exit.y, 1, 1}, false};
        if (!stair) {
            auto carved = generator;
            start->carve.InstallBorders(carved);
            stair_floor_detail::Chunks chunks{carved, &start->carve, 1, {}};
            vestibule.deadEnd = stair_floor_detail::ExitDeadEnd(chunks, vestibule);
        }
        exit = Exit{stair ? *stair : vestibule, stair.has_value(), start->distance, start->distance, start->distance, false, false, false, 1};
        addFloor(ladder, runSeed, 1, 1, gallery, runSeed, 0, false, false, l.strip, l.door, exit, &l, -1, start->hash);
    }

    PlainDeck deck(runSeed, true);
    for (int floor = 2; floor <= LastFloor && exit; ++floor) {
        const int tier = ladder == 0 ? 1 : (floor + 1) / 2;
        const auto area = exit->stair.area;
        const auto door = exit->stair.NextDoor();
        settings.seed = runSeed;
        std::int32_t seed;
        int tries;
        bool standard, placard;
        if (exit->walkable) {
            const auto next = PlanStairFloorSeed(settings, modules, runSeed, floor, exit->stair.exit, tier, true);
            seed = next.seed, tries = next.tries, standard = next.standard, placard = next.placardEast;
        } else {
            const auto next = PlanVestibuleFloorSeed(settings, modules, runSeed, floor, exit->stair.exit, tier, true);
            seed = next.seed, tries = next.tries, standard = next.standard, placard = next.placardWest;
        }

        settings.seed = seed;
        MapGenerator generator(settings, modules);
        PlanningZoneVisits visits;
        const auto band = StairExitBand::ForFloor(floor);
        const auto plan = ChooseStairExit(generator, area, door, tier, band, nullptr, nullptr, nullptr, &visits);
        exit.reset();
        if (plan) exit = Exit{plan->stair, true, plan->distance, plan->band.min, plan->band.max, plan->widened, plan->throughGlass, plan->corridor, plan->candidates};
        std::optional<FloorStationPlan> station;
        if (plan) station = PlanFloorStation(generator, &stations.waiting, &stations.desk, area, door, *plan, 1, true, true, nullptr, nullptr, &visits).plan;
        addFloor(ladder, runSeed, floor, tier, false, seed, tries, standard, placard, area, door, exit,
            station ? &station->layout : nullptr, station ? static_cast<int>(station->theme) : -1, station ? station->hash : 0);

        PlainSiteRules rules;
        rules.optIn = true;
        rules.minFloor = 2;
        const CellRect exitArea = exit ? exit->stair.area : CellRect{};
        rules.blocked = [&](GridCoord c) {
            return inRing(area, c) || inRing(exitArea, c)
                || (station && (station->layout.Protected(c) || inRing(station->layout.station, c)));
        };
        rules.movedKey = [&](GridCoord zone) -> std::optional<GridCoord> {
            MapCarveKeyMove move;
            if (station && station->carve.TryKeyMove(zone, move)) return move.to;
            return {};
        };
        TriggerDeviceBudget budget(seed);
        PlainFloor run(generator, budget, deck, floor, rules);
        const bool open = floor > 2 || r % 4 != 3;
        run.SetFirstSend(open);
        for (const auto& visit : visits.Ordered()) run.MeetZone(visit.zone, tier);

        std::optional<GridCoord> beacon;
        if (station) {
            const auto s = station->layout.station;
            beacon = station->layout.e1In;
            for (const auto& marker : station->module.markers) {
                if (marker.kind != ModuleMarkerKind::StationBeacon) continue;
                beacon = GridCoord{s.x + static_cast<int>(std::floor(marker.x / CellSize)), s.y + static_cast<int>(std::floor(marker.z / CellSize))};
                break;
            }
        }
        run.SetStart(door);
        run.SetReady(true);
        run.BeginWay(FloorWay(door, beacon, exit ? std::optional(exit->stair.front) : std::nullopt));
        run.SetFirstSend(true);

        const auto centre = MapGenerator::ChunkOf(door);
        std::vector<std::pair<float, GridCoord>> chunks;
        for (int y = -PlayRadius; y <= PlayRadius; ++y)
            for (int x = -PlayRadius; x <= PlayRadius; ++x) {
                const GridCoord c{centre.x + x, centre.y + y};
                const auto o = MapGenerator::Cell(c, 0, 0);
                chunks.push_back({run.Way().Known() ? run.Way().Distance(o.x + MapConstants::ChunkCells * .5f, o.y + MapConstants::ChunkCells * .5f) : 0.f, c});
            }
        std::sort(chunks.begin(), chunks.end(), [](const auto& a, const auto& b) {
            return a.first != b.first ? a.first < b.first : a.second.x != b.second.x ? a.second.x < b.second.x : a.second.y < b.second.y;
        });
        for (const auto& [distance, c] : chunks) run.MeetChunk(c, tier);
        const auto* room = run.Room();
        if (room && r % 2 == 0) run.MarkPlayerMet(room->outside, true);

        auto built = generator;
        if (station) station->carve.InstallBorders(built);
        if (room) {
            MapGenerator::BorderOverrides borders;
            AddPlainBorders(*room, borders);
            built.SetRunBorderOverrides(borders);
        }
        Digest digest;
        for (const auto& [distance, c] : chunks) {
            auto chunk = built.Generate(c, 0, tier);
            if (station) station->carve.Apply(built, chunk);
            if (room) ApplyPlainCorridors(built, chunk, std::span<const PlainCorridor>(room, 1));
            AddChunk(digest, built, chunk);
            if (!listChunks) continue;
            Digest own;
            AddChunk(own, built, chunk);
            played.chunks.push_back(Line(ladder, runSeed, floor, c.x, c.y) + " " + own.Text());
        }
        const auto deal = std::find_if(deck.History().begin(), deck.History().end(), [&](const PlainDeal& d) { return d.floor == floor; });
        const bool dealt = deal != deck.History().end();
        const auto& n = run.Counts();
        const PlainCorridor none{};
        const auto& c = room ? *room : none;
        const auto first = room ? room->cells.front() : GridCoord{};
        played.runs.push_back(Line(ladder, runSeed, floor, tier, seed, open, dealt, dealt ? static_cast<int>(deal->raw.kind) : 0, dealt ? deal->raw.cells : 0,
            dealt ? deal->playedCells : 0, dealt ? deal->builtCells : 0, n.onWayPlaced, n.fallbackPlaced, n.beginPlaced, n.offWay, n.waitedForBegin, n.noFit,
            c.zone.x, c.zone.y, c.axis.x, c.axis.y, first.x, first.y, c.outside.x, c.outside.y, c.beyond.x, c.beyond.y,
            run.Way().Points().size(), chunks.size()) + " " + digest.Text());
    }
    return played;
}

inline void Append(Played& all, Played&& run) {
    for (const auto part : {&Played::floors, &Played::runs, &Played::chunks})
        (all.*part).insert((all.*part).end(), std::make_move_iterator((run.*part).begin()), std::make_move_iterator((run.*part).end()));
}

// What a packaged game checks, having no golden files beside it: one seed's two hundred chunks and three runs down to floor
// 10, as one digest of Unity's records. Compiled with fast floating point, each of the three had a floor unlike Unity's.
inline constexpr std::array<int, 3> SelfCheckRuns{13, 54, 71};
inline constexpr char SelfCheckDigest[] = "f5e5e870549cf47c";

inline std::vector<std::string> SelfCheckRecords(MapSettings settings, const std::vector<RoomModuleData>& modules, const Stations& stations) {
    auto lines = Maps(settings, modules, 1);
    settings.doorRooms = true;
    for (const int run : SelfCheckRuns) {
        const auto played = PlayRun(settings, modules, stations, run).runs;
        lines.insert(lines.end(), played.begin(), played.end());
    }
    return lines;
}

// Whether a line of maps.txt or runs.txt is one of those records.
inline bool IsSelfCheckRecord(const std::string& line, bool run) {
    std::istringstream in(line);
    int ladder = 0;
    std::int32_t seed = 0;
    if (run) in >> ladder;
    in >> seed;
    if (!run) return seed == OfficialSeeds(1).front();
    return std::any_of(SelfCheckRuns.begin(), SelfCheckRuns.end(), [&](int number) { return ladder == number / PlayedSeeds && seed == PlayedSeed(number); });
}

inline std::string DigestOf(const std::vector<std::string>& lines) {
    Digest digest;
    for (const auto& line : lines) {
        for (const char letter : line) digest.Add(letter);
        digest.Add('\n');
    }
    return digest.Text();
}

}  // namespace frontrooms::migration::rule_goldens
