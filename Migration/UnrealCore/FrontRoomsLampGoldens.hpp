#pragma once

#include "FrontRoomsRuleGoldens.hpp"
#include "FrontRoomsSteadyLamps.hpp"
#include "FrontRoomsWarnLamps.hpp"
#include "FrontRoomsWarningLampHold.hpp"

#include <bit>
#include <map>
#include <span>

// The lamps' rules with steady lamps on, written as Unity's FrontRoomsUnrealRuleGoldens.Lamps wrote them: line for line.
namespace frontrooms::migration::lamp_goldens {

using rule_goldens::Digest;
using rule_goldens::Line;

inline constexpr float Frame = 1.f / 60.f;

inline std::int32_t Bits(float value) { return std::bit_cast<std::int32_t>(value); }
inline std::int32_t Thousandths(float value) { return static_cast<std::int32_t>(std::floor(value * 1000.0 + .5)); }

// lamps-odds.txt: the first of the 2^24 rolls that gives each kind after steady, by tier.
inline std::vector<std::string> Odds() {
    std::vector<std::string> lines;
    for (int tier = 1; tier <= 5; ++tier) {
        std::array<std::int32_t, 4> from{};
        for (int kind = 1; kind <= 4; ++kind) {
            std::int32_t low = 0, high = 1 << 24;
            while (low < high) {
                const auto middle = (low + high) / 2;
                if (static_cast<int>(lamps::AutoMode(static_cast<float>(middle) / 16777216.f, tier, true)) - 1 >= kind) high = middle;
                else low = middle + 1;
            }
            from[static_cast<std::size_t>(kind - 1)] = low;
        }
        lines.push_back(Line(tier, from[0], from[1], from[2], from[3]));
    }
    return lines;
}

inline void DealChunk(lamps::SteadyDealer& floor, std::int32_t seed, const ChunkSnapshot& chunk, Digest& digest, std::array<int, 7>* count) {
    for (int y = 0; y < MapConstants::ChunkCells; ++y)
        for (int x = 0; x < MapConstants::ChunkCells; ++x) {
            const auto authored = chunk.lamp[static_cast<std::size_t>(y * MapConstants::ChunkCells + x)];
            lamps::State lamp;
            lamp.mode = ModuleLamp::Off;
            lamp.rng = 0;
            lamp.phase = 0.f;
            if (authored != ModuleLamp::Off) lamp = floor.Deal(seed, MapGenerator::Cell(chunk.coord, x, y), chunk.tier, authored);
            digest.Add(lamp.mode, lamp.rng, Bits(lamp.phase));
            if (count) ++(*count)[static_cast<std::size_t>(lamp.mode)];
        }
}

// lamps-kinds.txt: 5 x 5 chunks dealt at every tier, then the middle 3 x 3 back at the next one.
inline std::vector<std::string> Kinds(MapSettings settings, const std::vector<RoomModuleData>& modules, std::int32_t seed) {
    std::vector<std::string> lines;
    settings.seed = seed;
    settings.doorRooms = true;
    for (int tier = 1; tier <= 5; ++tier) {
        MapGenerator generator(settings, modules);
        lamps::SteadyDealer floor;
        std::array<int, 7> count{};
        Digest dealt, again;
        for (int y = -2; y <= 2; ++y)
            for (int x = -2; x <= 2; ++x) DealChunk(floor, seed, generator.Generate({x, y}, 0, tier), dealt, &count);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) DealChunk(floor, seed, generator.Generate({x, y}, 1, tier % 5 + 1), again, nullptr);
        lines.push_back(Line(seed, tier, count[1], count[2], count[3], count[4], count[5], count[6]) + " " + dealt.Text() + " " + again.Text());
    }
    return lines;
}

// lamps-bands.txt: every floor band at every strength over 33 x 33 cells.
inline std::vector<std::string> Bands() {
    std::vector<std::string> lines;
    for (const auto seed : rule_goldens::OfficialSeeds(100)) {
        Digest digest;
        std::array<std::array<int, 7>, 4> count{};
        for (int band = 0; band <= static_cast<int>(FloorBand::Approach); ++band)
            for (int strength = 0; strength <= static_cast<int>(FloorBandStrength::Strong); ++strength)
                for (int y = -16; y <= 16; ++y)
                    for (int x = -16; x <= 16; ++x) {
                        const auto mode = FloorBandLampMode(seed, {x, y}, static_cast<FloorBand>(band), static_cast<FloorBandStrength>(strength), true);
                        digest.Add(mode);
                        if (band == static_cast<int>(FloorBand::Pressure))
                            ++count[static_cast<std::size_t>(strength)][static_cast<std::size_t>(mode)];
                    }
        lines.push_back(Line(seed, count[1][5], count[1][6], count[2][5], count[2][6], count[3][5], count[3][6]) + " " + digest.Text());
    }
    return lines;
}

// lamps-level.txt: a lamp of every kind over a minute, held for a warning or not.
inline std::vector<std::string> Levels() {
    std::vector<std::string> lines;
    for (int kind = static_cast<int>(ModuleLamp::Steady); kind <= static_cast<int>(ModuleLamp::Off); ++kind)
        for (const bool held : {false, true})
            for (const bool reduced : {false, true}) {
                auto lamp = lamps::Roll(20656951, {0, 0}, 1, static_cast<ModuleLamp>(kind), true);
                const auto rng = lamp.rng;
                lamps::WarningLampHold hold;
                if (held) hold.Start(ModuleLamp::Steady, .3f, reduced, lamp.level);
                float lowest = 1.f, highest = 0.f;
                for (int frame = 0; frame < 3600; ++frame) {
                    hold.Advance(Frame, &lamp);
                    const float level = lamps::AdvanceWithWarningHold(lamp, Frame, reduced, &hold);
                    lowest = std::min(lowest, level);
                    highest = std::max(highest, level);
                    if (frame % 600 != 599) continue;
                    lines.push_back(Line(kind, held, reduced, (frame + 1) / 60, Thousandths(lowest), Thousandths(highest), lamp.rng != rng));
                    lowest = 1.f;
                    highest = 0.f;
                }
            }
    return lines;
}

// The metres of the Relay's way to a lens, in millimetres, at a frame of a script; -1 while it is away.
inline int NearWay(int script, int lens, int frame) {
    static constexpr int Stands[]{500, 5000, 7500, 7501, 9000, 9001, 11000, 14999, 15000, 16500, 16501, 19000, 21000, 24000, 26999, 27000, 28500, 28501, 35000, -1};
    switch (script) {
    case 0: return Stands[lens];
    case 1: return std::abs(40000 - frame * 100 / 3) + 500 * lens;
    case 2: return 1000 * lens + (frame < 480 ? 40000 - frame * 250 / 3 : frame < 720 ? 0 : (frame - 720) * 250 / 3);
    case 3: {
        const int period = 240 + 30 * lens, reach = 900 + 100 * lens, edge = lens % 3 == 0 ? 7500 : lens % 3 == 1 ? 15000 : 27000;
        return edge - reach + std::abs(2 * (frame % period) - period) * 2 * reach / period;
    }
    case 4: {
        const int part = frame / (300 + 20 * lens);
        if (part % 2 == 1) return -1;
        const int near_ = (part / 2 + lens) % 4;
        return near_ == 0 ? 12000 : near_ == 1 ? 5000 : near_ == 2 ? 20000 : 9500;
    }
    default: {
        const auto draw = MapHash::Hash(lens, frame / (45 + 5 * lens), 0, 17);
        return draw % 5u == 0u ? -1 : static_cast<int>(draw >> 8) % 36000;
    }
    }
}

inline constexpr int NearLenses = 20, NearScripts = 6, NearFrames = 2400;

// lamps-near.txt: twenty lenses through six scripts of the Relay's way, forty seconds each. `watch`, if given, sees every frame.
inline std::vector<std::string> Near(const std::function<void(int script, bool reduced, int lens, int frame, const lamps::WarnBulb&)>& watch = {}) {
    std::vector<std::string> lines;
    for (int script = 0; script < NearScripts; ++script)
        for (const bool reduced : {false, true})
            for (int lens = 0; lens < NearLenses; ++lens) {
                const GridCoord cell{37 * lens - 350, 211 - 53 * lens};
                lamps::WarnBulb bulb(cell, static_cast<float>(3000 * cell.x + 1500) * .001f,
                    static_cast<float>(3000 * cell.y + 1500 + (lens % 3 - 1) * 600) * .001f);
                float clock = 10.f * static_cast<float>(lens);
                Digest digest;
                int lowest = 1000, begun = 0, playing = -1;
                for (int frame = 0; frame < NearFrames; ++frame) {
                    const int way = NearWay(script, lens, frame);
                    clock += Frame;
                    bulb.Tick(way < 0 ? relay::Unreachable : static_cast<float>(way) * .001f, clock, Frame, reduced);
                    const int before = playing;
                    playing = bulb.Playing();
                    if (before < 0 && playing >= 0) ++begun;
                    lowest = std::min(lowest, Thousandths(bulb.LensShare()));
                    digest.Add(bulb.Ring(), playing, Bits(bulb.LensShare()), Bits(bulb.LightShare()), bulb.Rested(clock));
                    if (watch) watch(script, reduced, lens, frame, bulb);
                    if (frame % 600 != 599) continue;
                    lines.push_back(Line(script, reduced, lens, (frame + 1) / 60, bulb.Ring(), playing, Thousandths(bulb.LensShare()),
                        Thousandths(bulb.LightShare()), lowest, begun) + " " + digest.Text());
                    lowest = 1000;
                    begun = 0;
                }
            }
    return lines;
}

// lamps-bursts.txt: the room's warnings while each lamp answers by itself, on the map its '#' lines carry.
inline std::vector<std::string> Bursts(std::istream& golden) {
    struct MapCell {
        GridCoord zone;
        std::optional<ModuleLamp> lamp;
        std::optional<CellRect> room;
        std::array<EdgeKind, 4> edge;
    };
    static constexpr std::array<GridCoord, 4> Steps{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    std::map<std::pair<int, int>, MapCell> cells;
    struct Row { GridCoord player, other, relay; };
    std::vector<Row> rows;
    for (std::string line; std::getline(golden, line);) {
        std::istringstream in(line);
        std::string mark, what;
        in >> mark >> what;
        if (mark != "#") continue;
        if (what == "row") {
            int number;
            Row row;
            in >> number >> row.player.x >> row.player.y >> row.other.x >> row.other.y >> row.relay.x >> row.relay.y;
            if (in) rows.push_back(row);
        } else if (what == "cell") {
            int x, y, lamp;
            MapCell cell;
            CellRect room;
            std::array<int, 4> edge;
            in >> x >> y >> cell.zone.x >> cell.zone.y >> lamp >> room.x >> room.y >> room.w >> room.h >> edge[0] >> edge[1] >> edge[2] >> edge[3];
            if (!in) continue;
            if (lamp >= 0) cell.lamp = static_cast<ModuleLamp>(lamp);
            if (room.w > 0) cell.room = room;
            for (std::size_t i = 0; i < edge.size(); ++i) cell.edge[i] = static_cast<EdgeKind>(edge[i]);
            cells[{x, y}] = cell;
        }
    }

    const auto find = [&](GridCoord c) {
        const auto found = cells.find({c.x, c.y});
        return found == cells.end() ? nullptr : &found->second;
    };
    lamps::WarningLampMap map;
    map.built = [&](GridCoord c) { return find(c) != nullptr; };
    map.edge = [&](GridCoord a, GridCoord b) {
        const auto* from = find(a);
        for (std::size_t i = 0; from && i < Steps.size(); ++i)
            if (GridCoord{a.x + Steps[i].x, a.y + Steps[i].y} == b) return from->edge[i];
        return EdgeKind::Wall;
    };
    map.zone = [&](GridCoord c) { const auto* at = find(c); return at ? at->zone : GridCoord{}; };
    map.room = [&](GridCoord c) { const auto* at = find(c); return at ? at->room : std::nullopt; };
    map.center = [](GridCoord c) {
        return relay::Point{(static_cast<float>(c.x) + .5f) * MapConstants::CellSizeMeters, 0.f, (static_cast<float>(c.y) + .5f) * MapConstants::CellSizeMeters};
    };
    map.lamp = [&](GridCoord c) { const auto* at = find(c); return at ? at->lamp : std::nullopt; };

    std::vector<std::string> lines;
    for (std::size_t row = 0; row < rows.size(); ++row) {
        const auto [player, other, relay] = rows[row];
        lamps::WarnLamps warning(20656951 + static_cast<std::int32_t>(row), true);
        Digest digest;
        for (int frame = 0; frame < 1500; ++frame) {
            const int stage = frame < 15 || (frame >= 720 && frame < 815) ? 0 : frame < 270 || frame >= 815 ? 1 : 2;
            const bool reduced = row == 1 || (row == 4 && frame >= 620);
            const auto& events = warning.Tick(Frame, stage, frame >= 400 && frame < 540, reduced, frame >= 300 && frame < 600 ? other : player, relay, map);
            if (events.burst) {
                const auto at = events.burst->center;
                digest.Add(-1, events.burst->lampCount, Thousandths(at.x), Thousandths(at.y), Thousandths(at.z));
                for (const auto c : warning.Live()) digest.Add(c.x, c.y);
            }
            warning.AdvanceOverrides(Frame);
            digest.Add(warning.Bursting(), warning.BurstCount(), warning.AmbientHeld().size() + warning.FlickerHolds() + warning.OverrideCount());
            if (frame % 60 == 59)
                lines.push_back(Line(row, (frame + 1) / 60, stage, warning.BurstCount(), warning.Bursting(), warning.Live().size()) + " " + digest.Text());
        }
    }
    return lines;
}

} // namespace frontrooms::migration::lamp_goldens
