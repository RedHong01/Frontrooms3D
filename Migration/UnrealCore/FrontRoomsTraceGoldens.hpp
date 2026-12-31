#pragma once

#include "FrontRoomsRelayTraces.hpp"
#include "FrontRoomsRunRecords.hpp"
#include "FrontRoomsStartGroup.hpp"
#include "FrontRoomsSweepGoldens.hpp"
#include "FrontRoomsWalkableStair.hpp"
#include "FrontRoomsWayCueToward.hpp"

#include <memory>
#include <set>

// What the Relay leaves behind it, by the scripts of Unity's FrontRoomsUnrealRuleGoldens.Traces: the areas a floor falls into,
// the traces on their walls, the squares round it with the arrows that point at it, and what a player keeps from run to run.
namespace frontrooms::migration::rule_goldens {

inline std::int32_t Millimetres(float metres) { return static_cast<std::int32_t>(std::floor(metres * 1000.0 + .5)); }

// A floor 1 as its data stands once the station is on the map, the chunks round the start marked as built. A chunk is made
// when it is first asked for, as the game's cache makes it.
class Ground final {
public:
    GridCoord low, high;

    Ground(MapSettings settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, std::int32_t seed, bool gallery, int radius)
        : seed_(seed), raw_(Seeded(settings, seed), modules), carved_(raw_), plan_(PlanStartGroup(raw_, station, {85, 2}, 20, nullptr, gallery)) {
        if (!plan_) return;
        const auto stair = PlanWalkableStairExit(raw_, *plan_);
        MoveExit(stair ? stair->exit : plan_->layout.exit, stair.has_value());
        plan_->carve.InstallBorders(carved_);
        const auto centre = MapGenerator::ChunkOf(plan_->layout.door);
        low = {centre.x - radius, centre.y - radius};
        high = {centre.x + radius, centre.y + radius};
        for (int y = low.y; y <= high.y; ++y)
            for (int x = low.x; x <= high.x; ++x) shown_.insert({x, y});
    }
    Ground(const Ground&) = delete;

    bool Ready() const { return plan_.has_value(); }
    int Seed() const { return seed_; }
    std::optional<CellRect> Station() const { return station_ ? std::optional(plan_->layout.station) : std::nullopt; }
    bool Pinned(GridCoord chunk) const { return station_ && plan_->carve.IsPinned(chunk); }

    void Shift(GridCoord chunk) {
        ++revisions_[{chunk.x, chunk.y}];
        chunks_.erase({chunk.x, chunk.y});
    }

    void MoveExit(GridCoord exit, bool stair) {
        exit_ = exit;
        stair_ = stair;
    }

    // The chunks it was cut into, as they were before it.
    std::vector<GridCoord> DropStation() {
        station_ = false;
        const auto touched = plan_->carve.Touched();
        for (const auto chunk : touched) chunks_.erase({chunk.x, chunk.y});
        return touched;
    }

    void Show(GridCoord chunk, bool on) {
        if (on) shown_.insert({chunk.x, chunk.y});
        else shown_.erase({chunk.x, chunk.y});
    }
    bool Shown(GridCoord chunk) const { return shown_.contains({chunk.x, chunk.y}); }

    const ChunkSnapshot& Chunk(GridCoord coord) {
        const auto [found, made] = chunks_.try_emplace({coord.x, coord.y});
        if (made) {
            const auto revision = revisions_.find({coord.x, coord.y});
            auto& generator = station_ ? carved_ : raw_;
            found->second = generator.Generate(coord, revision == revisions_.end() ? 0 : revision->second, 1);
            if (station_) plan_->carve.Apply(generator, found->second);
        }
        return found->second;
    }

    bool Reserved(GridCoord cell) const {
        return plan_->layout.InStrip(cell) || cell == exit_ || (stair_ && cell == GridCoord{exit_.x, exit_.y + 1});
    }
    bool Built(GridCoord cell) const { return !Reserved(cell) && Shown(MapGenerator::ChunkOf(cell)); }
    // The start area, the stairwell, and the EXIT's five by five round the cell in front of it.
    bool NeverTraces(GridCoord cell) const {
        return Reserved(cell) || std::max(std::abs(cell.x - exit_.x), std::abs(cell.y - (exit_.y - 1))) <= 2;
    }

    EdgeKind Edge(GridCoord a, GridCoord b) {
        const bool east = a.y == b.y;
        const GridCoord from = (east ? a.x < b.x : a.y < b.y) ? a : b;
        const auto& chunk = Chunk(MapGenerator::ChunkOf(from));
        const auto origin = MapGenerator::Cell(chunk.coord, 0, 0);
        return (east ? chunk.east : chunk.north)[LocalIndex(from.x - origin.x, from.y - origin.y)];
    }

private:
    using At = std::pair<int, int>;
    std::int32_t seed_;
    MapGenerator raw_, carved_;
    std::optional<StartGroupPlan> plan_;
    std::map<At, ChunkSnapshot> chunks_;
    std::map<At, int> revisions_;
    std::set<At> shown_;
    GridCoord exit_;
    bool stair_ = false, station_ = true;

    static MapSettings Seeded(MapSettings settings, std::int32_t seed) {
        settings.seed = seed;
        return settings;
    }
};

struct TraceLines final { std::vector<std::string> circuits, traces, arrows; };

inline constexpr int CircuitFloors = 41, TraceFloors = 24;
inline std::int32_t CircuitSeed(int floor) { return PlayedSeed(floor); }
inline std::int32_t TraceSeed(int floor) { return PlayedSeed(floor + 1); }

// circuits.txt: the chunks round one start, first as they are and then each one shifted, with the area of every cell.
inline std::vector<std::string> PlayCircuits(const MapSettings& settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, int floor) {
    const auto seed = CircuitSeed(floor);
    const int gallery = floor % 2;
    Ground ground(settings, modules, station, seed, gallery != 0, 3);
    if (!ground.Ready()) return {Line(seed, gallery, 0, 0, -1)};
    std::vector<std::string> lines;
    for (int revision = 0; revision < 2; ++revision)
        for (int y = ground.low.y; y <= ground.high.y; ++y)
            for (int x = ground.low.x; x <= ground.high.x; ++x) {
                if (revision > 0) {
                    if (ground.Pinned({x, y})) continue;
                    ground.Shift({x, y});
                }
                const auto areas = lamp_circuits::Divide(ground.Chunk({x, y}), ground.Station());
                const auto origin = MapGenerator::Cell({x, y}, 0, 0);
                Digest digest;
                for (int j = 0; j < MapConstants::ChunkCells; ++j)
                    for (int i = 0; i < MapConstants::ChunkCells; ++i) digest.Add(areas.KeyOf({origin.x + i, origin.y + j}).Code());
                lines.push_back(Line(seed, gallery, x, y, revision, areas.circuits) + " " + digest.Text());
            }
    return lines;
}

// Walks along the axes in whole 1/1024 m, so that both languages stand it on the same place to the last bit.
class Wanderer final {
public:
    int x = 0, z = 0, playerX = 0, playerZ = 0;
    bool there = true;

    Wanderer(const Ground& ground, Rolls& roll) : ground_(ground), roll_(roll) { Land(); }

    GridCoord Cell() const { return {static_cast<int>(std::floor(x / 3072.)), static_cast<int>(std::floor(z / 3072.))}; }
    static relay::Point Metres(int x, int z) { return {x / 1024.f, 0.f, z / 1024.f}; }

    void Step(int tick) {
        if (!walking_ && left_ == 0) {
            const int what = roll_.Roll(10);
            if (!there) Land();
            there = what < 9;
            if (what < 5) {
                walking_ = true;
                const int dx = roll_.Roll(13) - 6, dy = roll_.Roll(13) - 6;
                const auto to = Within({Cell().x + dx, Cell().y + dy});
                goalX_ = to.x * 3072 + 512 * (1 + roll_.Roll(5));
                goalZ_ = to.y * 3072 + 512 * (1 + roll_.Roll(5));
                constexpr int Paces[]{16, 24, 34, 36, 64};
                pace_ = Paces[roll_.Roll(static_cast<int>(std::size(Paces)))];
            } else left_ = what < 9 ? 32 + roll_.Roll(640) : 64 + roll_.Roll(1200);
        }
        if (walking_) {
            if (x != goalX_) x += std::clamp(goalX_ - x, -pace_, pace_);
            else z += std::clamp(goalZ_ - z, -pace_, pace_);
            walking_ = x != goalX_ || z != goalZ_;
        } else --left_;
        if (tick % 320 != 0) return;
        const int reach = roll_.Roll(3) == 0 ? 3 : 9;
        const int px = roll_.Roll(2 * reach + 1) - reach, pz = roll_.Roll(2 * reach + 1) - reach;
        playerX = (Cell().x + px) * 3072;
        playerX += 256 * roll_.Roll(12);
        playerZ = (Cell().y + pz) * 3072;
        playerZ += 256 * roll_.Roll(12);
    }

private:
    const Ground& ground_;
    Rolls& roll_;
    int goalX_ = 0, goalZ_ = 0, pace_ = 0, left_ = 0;
    bool walking_ = false;

    void Land() {
        const auto cell = Somewhere(roll_, ground_.low, ground_.high);
        x = cell.x * 3072 + 1536;
        z = cell.y * 3072 + 1536;
    }

    GridCoord Within(GridCoord cell) const {
        constexpr int N = MapConstants::ChunkCells;
        return {std::clamp(cell.x, ground_.low.x * N, (ground_.high.x + 1) * N - 1), std::clamp(cell.y, ground_.low.y * N, (ground_.high.y + 1) * N - 1)};
    }
};

// traces.txt: a Relay walks, stands and goes away for ten minutes near a player who jumps about, while chunks come back
// rearranged, the EXIT moves and in the end the station goes.
inline std::vector<std::string> PlayTraces(const MapSettings& settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, int floor) {
    constexpr int Ticks = 38400, Sample = 256;
    constexpr auto Asked = static_cast<relay::TraceEvent::Kind>(6); // One of this script's own: a trace asked for, and whether it came.
    const auto seed = TraceSeed(floor);
    const float dt = floor % 3 == 2 ? 1.f / 60.f : 1.f / 64.f;
    Ground ground(settings, modules, station, seed, floor % 2 == 1, 3);
    if (!ground.Ready()) return {Line(seed, -1)};
    std::vector<std::string> lines;
    relay::TraceMap map{seed, ground.Station(), [&](GridCoord coord) { return &ground.Chunk(coord); },
        [&](GridCoord cell) { return ground.Built(cell); }, [&](GridCoord cell) { return ground.NeverTraces(cell); },
        [&](GridCoord a, GridCoord b) { return ground.Edge(a, b); }, [](GridCoord, GridCoord) { return true; }};
    relay::Traces traces;
    relay::Traces::Events events;
    Rolls roll(seed);
    Wanderer script(ground, roll);
    for (int tick = 0; tick <= Ticks; ++tick) {
        if (tick % 2048 == 2047) {
            const int what = roll.Roll(4), dx = roll.Roll(17) - 8, dy = roll.Roll(17) - 8;
            const GridCoord cell{script.Cell().x + dx, script.Cell().y + dy};
            const auto chunk = MapGenerator::ChunkOf(cell);
            if (what == 0 && !ground.Pinned(chunk)) {
                ground.Shift(chunk);
                traces.ShiftChunk(map, chunk, events);
            }
            if (what == 1) {
                const float answer = traces.LeaveAt(map, cell, events) ? 1.f : 0.f;
                events.push_back({Asked, {}, {answer, 0.f, 0.f}});
            }
        }
        if (tick == Ticks * 2 / 3) {
            const int dx = roll.Roll(9) - 4, dy = roll.Roll(9) - 4;
            ground.MoveExit({script.Cell().x + dx, script.Cell().y + dy}, true);
            traces.Replan(map, false, {}, events);
        }
        if (tick == Ticks * 5 / 6) {
            const auto touched = ground.DropStation();
            map.station.reset();
            traces.Replan(map, true, touched, events);
        }
        if (tick == Ticks) traces.Reset(events);
        else {
            script.Step(tick);
            const auto relay = script.there ? std::optional(Wanderer::Metres(script.x, script.z)) : std::nullopt;
            traces.Tick(map, dt, relay, Wanderer::Metres(script.playerX, script.playerZ), events);
        }

        // What goes at once goes in no order of its own.
        const auto removed = [](const relay::TraceEvent& event) { return event.kind == relay::TraceEvent::Kind::Removed; };
        for (auto from = events.begin(); from != events.end();) {
            from = std::find_if(from, events.end(), removed);
            const auto to = std::find_if_not(from, events.end(), removed);
            std::sort(from, to, [](const auto& a, const auto& b) { return a.area < b.area; });
            from = to;
        }
        for (const auto& event : events)
            lines.push_back(Line(seed, tick, event.kind, event.area.chunk.x, event.area.chunk.y, event.area.kind, event.area.index, event.cells,
                Millimetres(event.at.x), Millimetres(event.at.z), Millimetres(event.kind < relay::TraceEvent::Kind::LiveOn ? event.clock : traces.Clock())));
        events.clear();
        if (tick % Sample != Sample - 1) continue;
        Digest digest;
        int held = 0;
        for (const auto& [key, area] : traces.Areas()) {
            held += area.state != relay::TraceState::None;
            digest.Add(key.chunk.x, key.chunk.y, key.Code(), area.state, area.traces, Millimetres(area.presence));
        }
        lines.push_back(Line(seed, tick, -2, traces.Areas().size(), traces.Fresh().size(), held, traces.Live(), Millimetres(traces.LiveNear()),
            Millimetres(traces.Speed())) + " " + digest.Text());
    }
    return lines;
}

// arrows.txt: a Relay walks from cell to cell a quarter of a metre a line, doors open, shut and break and chunks come and go.
inline std::vector<std::string> PlayArrows(const MapSettings& settings, const std::vector<RoomModuleData>& modules, const StartGroupTemplate& station, int floor) {
    constexpr int Steps = 400, Frames = 8, PhaseSteps = 12;
    const auto seed = TraceSeed(floor);
    const bool plain = floor % 4 == 3;
    Ground ground(settings, modules, station, seed, floor % 2 == 1, 2);
    if (!ground.Ready()) return {Line(seed, -1)};
    std::vector<std::string> lines;
    Rolls roll(seed);
    GridCoord cell;
    do cell = Somewhere(roll, ground.low, ground.high); while (!ground.Built(cell));

    // A door as it was left: 0 shut, 1 ajar, 2 broken.
    std::map<std::tuple<int, int, bool>, int> doors;
    const auto side = [](GridCoord a, GridCoord b) {
        const bool east = a.y == b.y;
        const GridCoord from = (east ? a.x < b.x : a.y < b.y) ? a : b;
        return std::tuple{from.x, from.y, east};
    };
    const auto built = [&](GridCoord at) { return ground.Built(at); };
    const auto passage = [&](GridCoord a, GridCoord b) -> relay::AcousticPassage {
        if (!ground.Built(a) || !ground.Built(b)) return {};
        const auto kind = ground.Edge(a, b);
        if (kind == EdgeKind::Wall) return {};
        if (kind == EdgeKind::Window) return {kind, relay::ShutOpening};
        if (kind != EdgeKind::Door) return {kind, 0.f};
        const auto left = doors.find(side(a, b));
        const int state = left == doors.end() ? 0 : left->second;
        return {kind, state == 0 ? relay::ShutOpening : state == 1 ? relay::AjarOpening : 0.f};
    };
    const auto passable = [&](GridCoord from, GridCoord to) {
        if (!ground.Built(to)) return false;
        const auto kind = ground.Edge(from, to);
        return kind != EdgeKind::Wall && kind != EdgeKind::Window;
    };

    // One wall in five already points somewhere, wholly turned.
    std::vector<way_cue::Texel> own(way_cue::Slots);
    for (int slot = 0; slot < way_cue::Slots; slot += 5) own[slot] = {3, 3, 255, static_cast<std::uint8_t>(slot / 5 % 4 + 4 * (1 + slot % 2))};
    const std::span<const way_cue::Texel, way_cue::Slots> under(own.data(), way_cue::Slots);

    relay::RelayWay way;
    way_cue::WarnSquares squares;
    way_cue::TowardLayer layer;
    int dir = 0, phase = 0, stand = 0, passages = 1, builtFor = -1;
    bool wasMoving = false;
    relay::Point builtAt{1e9f, 0.f, 0.f};
    GridCoord player = cell;
    for (int step = 0; step < Steps; ++step) {
        bool changed = false;
        if (step % 16 == 15) {
            const int what = roll.Roll(4), dx = roll.Roll(9) - 4, dy = roll.Roll(9) - 4, toward = roll.Roll(4), state = roll.Roll(3);
            const GridCoord at{cell.x + dx, cell.y + dy}, next = wayfinding::Next(at, toward);
            if (what < 3) {
                if (ground.Built(at) && ground.Built(next) && ground.Edge(at, next) == EdgeKind::Door) {
                    doors[side(at, next)] = state;
                    changed = true;
                }
            } else {
                const auto chunk = MapGenerator::ChunkOf({cell.x + 3 * dx, cell.y + 3 * dy});
                const bool stands = chunk == MapGenerator::ChunkOf(cell) || chunk == MapGenerator::ChunkOf(wayfinding::Next(cell, dir));
                if (!stands && chunk.x >= ground.low.x && chunk.x <= ground.high.x && chunk.y >= ground.low.y && chunk.y <= ground.high.y) {
                    ground.Show(chunk, !ground.Shown(chunk));
                    changed = true;
                }
            }
            passages += changed;
        }
        if (step % 100 == 0) {
            const int dx = roll.Roll(41) - 20, dy = roll.Roll(41) - 20;
            player = {cell.x + dx, cell.y + dy};
        }

        // From one cell's middle to the next in twelve lines; now and then it stands.
        bool moving = false;
        if (phase > 0) moving = true;
        else if (stand > 0) --stand;
        else {
            if (roll.Roll(3) == 0) dir = roll.Roll(4);
            if (roll.Roll(8) == 0) stand = 1 + roll.Roll(24);
            else if (passable(cell, wayfinding::Next(cell, dir))) moving = true;
            else dir = (dir + 1) % 4;
        }
        if (moving && ++phase == PhaseSteps) {
            phase = 0;
            cell = wayfinding::Next(cell, dir);
        }
        const GridCoord heading = wayfinding::Next({0, 0}, dir);
        const int x = cell.x * PhaseSteps + PhaseSteps / 2 + heading.x * phase, z = cell.y * PhaseSteps + PhaseSteps / 2 + heading.y * phase;
        const relay::Point relay{x * .25f, 0.f, z * .25f};
        if (builtFor != passages || std::hypot(relay.x - builtAt.x, relay.z - builtAt.z) > .25f || moving != wasMoving) {
            way.Build(relay, moving, {static_cast<float>(heading.x), 0.f, static_cast<float>(heading.y)}, built, passage);
            builtAt = relay;
            wasMoving = moving;
            builtFor = passages;
        }
        squares.Refresh(relay, way.AheadCell(), changed, (step + 1) * .125f, built, passage);
        // Half way over it stands in the next cell already.
        const GridCoord stood{static_cast<int>(std::floor(x / static_cast<double>(PhaseSteps))), static_cast<int>(std::floor(z / static_cast<double>(PhaseSteps)))};
        const auto arrows = way_cue::ChooseTowardArrows(stood, player, squares, [&](GridCoord at) { return way.Body(at); },
            [&](GridCoord at) { return way.Ahead(at); }, passable, [&](GridCoord at) { return layer.DirectionOf(at); });
        std::vector<way_cue::TowardArrow> told;
        for (const auto& arrow : arrows) if (ground.Built(arrow.cell)) told.push_back(arrow);
        layer.Tell(told, under);
        for (int i = 0; i < Frames; ++i) layer.Tick(1.f / 64.f, false, plain, true, built, under);

        const auto before = [](GridCoord a, GridCoord b) { return a.y != b.y ? a.y < b.y : a.x < b.x; };
        Digest squareDigest, arrowDigest, turnDigest;
        std::vector<GridCoord> set;
        squares.ForEach([&](GridCoord at) { set.push_back(at); });
        std::sort(set.begin(), set.end(), before);
        for (const auto at : set) squareDigest.Add(at.x, at.y);
        std::vector<way_cue::TowardLayer::Cell> turning;
        layer.ForEach([&](const way_cue::TowardLayer::Cell& at) { turning.push_back(at); });
        std::sort(turning.begin(), turning.end(), [&](const auto& a, const auto& b) { return before(a.cell, b.cell); });
        int pointing = 0;
        for (const auto& at : turning) {
            turnDigest.Add(at.cell.x, at.cell.y, at.code, Millimetres(at.turn));
            if (at.direction < 0) continue;
            ++pointing;
            arrowDigest.Add(at.cell.x, at.cell.y, at.direction);
        }
        lines.push_back(Line(seed, step, x, z, moving, set.size()) + " " + squareDigest.Text() + " " + Line(pointing) + " " + arrowDigest.Text() + " " +
            Line(turning.size()) + " " + turnDigest.Text());
    }
    return lines;
}

// records.txt: forty players over many runs. Which causes of a catch were a noise is the golden's own table (its lines of player -1).
inline std::vector<std::string> PlayRecords(std::istream& golden) {
    using namespace run_records;
    constexpr int Players = 40, Steps = 240;
    std::vector<std::string> lines;
    std::vector<bool> noise;
    for (std::string text; std::getline(golden, text);) {
        std::istringstream in(text);
        int player, why, sound;
        if (text.empty() || text[0] == '#' || !(in >> player >> why >> sound) || player != -1) continue;
        noise.push_back(sound != 0);
        lines.push_back(Line(player, why, sound));
    }
    for (int player = 0; player < Players; ++player) {
        Rolls roll(PlayedSeed(0) + player);
        RunRecords kept;
        Saved saved;
        saved.deepest = roll.Roll(5);
        kept.Load(saved);
        int floor = 1;
        for (int step = 0; step < Steps; ++step) {
            int what = step == 0 ? 0 : roll.Roll(16), with = 0, answer = 0, lineFloor = 0, lineRecord = 0, lineRule = -1, lineMs = 0;
            if (what == 0) {
                answer = kept.BeginRun();
                floor = 1;
            } else if (what < 4) {
                what = 1;
                with = ++floor;
                answer = kept.Reach(floor);
                kept.Landing(floor);
            } else if (what < 8) {
                what = 2;
                with = roll.Roll(RuleCount);
                answer = kept.Learn(static_cast<Rule>(with));
            } else if (what < 13) {
                what = 3;
                if (const auto line = kept.Next()) {
                    answer = line->kind == run_records::Line::Kind::Rule ? 3 : line->kind == run_records::Line::Kind::NewRecord ? 2 : 1;
                    lineFloor = line->floor;
                    lineMs = Millimetres(line->seconds);
                    if (answer == 3) lineRule = static_cast<int>(line->rule);
                    else lineRecord = line->record;
                }
            } else if (what < 15) {
                what = 4;
                kept.MarkRead();
            } else {
                what = 5;
                with = roll.Roll(static_cast<int>(noise.size()));
                const auto rule = kept.Caught(noise[with]);
                answer = rule ? 1 + static_cast<int>(*rule) : 0;
            }
            Digest digest;
            for (const auto rule : kept.Learned()) digest.Add(rule);
            digest.Add(kept.Save().unread != 0, kept.HasRecord());
            lines.push_back(rule_goldens::Line(player, step, what, with, answer, lineFloor, lineRecord, lineRule, lineMs, kept.Deepest(), kept.AtRunStart(),
                kept.ShownCount(), kept.HeldCount(), kept.UnreadShown(), kept.Queued()) + " " + digest.Text());
        }
    }
    return lines;
}

} // namespace frontrooms::migration::rule_goldens
