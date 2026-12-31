#pragma once

#include "FrontRoomsRelaySweep.hpp"
#include "FrontRoomsRelayWay.hpp"
#include "FrontRoomsRuleGoldens.hpp"

#include <map>

// The Relay's ways through the maps of Unity's FrontRoomsUnrealRuleGoldens.Sweeps: a sweep's waypoints, how far the Relay's
// way is from a cell, and how its walks keep off a Run! room's goal door. Every map stands at the origin.
namespace frontrooms::migration::rule_goldens {

class Rolls final {
public:
    explicit Rolls(std::int32_t seed) : state_((static_cast<std::uint32_t>(seed) * 2654435761u) | 1u) {}
    int Roll(int n) {
        state_ ^= state_ << 13; state_ ^= state_ >> 17; state_ ^= state_ << 5;
        return static_cast<int>(state_ % static_cast<std::uint32_t>(n));
    }

private:
    std::uint32_t state_;
};

inline constexpr relay::Point Looks[]{
    {0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, {-1.f, 0.f, 0.f},
    {3.f, 0.f, 4.f}, {4.f, 0.f, -3.f}, {-5.f, 0.f, 12.f}, {-8.f, 0.f, -6.f}, {},
};

// The chunks of one built map, every door shut and every pane whole.
class BuiltMap final {
public:
    BuiltMap(MapGenerator generator, GridCoord low, GridCoord high) : generator_(std::move(generator)), low_(low), high_(high) {
        for (int y = low.y; y <= high.y; ++y)
            for (int x = low.x; x <= high.x; ++x) chunks_.push_back(generator_.Generate({x, y}, 0, 1));
        queries_.built = [this](GridCoord cell) { return Built(cell); };
        queries_.sanctuary = queries_.nearStation = queries_.firstSendProtected = queries_.stairwell = [](GridCoord) { return false; };
        queries_.center = [](GridCoord cell) { return Center(cell); };
        queries_.passage = [this](GridCoord a, GridCoord b) { return Passage(a, b); };
    }
    BuiltMap(const BuiltMap&) = delete;

    const relay::PlacementQueries& Queries() const { return queries_; }

    std::string Text() const {
        Digest digest;
        for (const auto& chunk : chunks_) AddChunk(digest, generator_, chunk);
        return digest.Text();
    }

    bool Built(GridCoord cell) const {
        const auto at = MapGenerator::ChunkOf(cell);
        return at.x >= low_.x && at.x <= high_.x && at.y >= low_.y && at.y <= high_.y;
    }

    GridCoord Zone(GridCoord cell) const { return ChunkAt(cell).zone[Index(cell)]; }

    static relay::Point Center(GridCoord cell) { return {cell.x * 3.f + 1.5f, 0.f, cell.y * 3.f + 1.5f}; }

private:
    MapGenerator generator_;
    GridCoord low_, high_;
    std::vector<ChunkSnapshot> chunks_;
    relay::PlacementQueries queries_;

    const ChunkSnapshot& ChunkAt(GridCoord cell) const {
        const auto at = MapGenerator::ChunkOf(cell);
        return chunks_[(at.y - low_.y) * (high_.x - low_.x + 1) + at.x - low_.x];
    }

    static int Index(GridCoord cell) {
        const auto origin = MapGenerator::Cell(MapGenerator::ChunkOf(cell), 0, 0);
        return MapConstants::ChunkCells * (cell.y - origin.y) + cell.x - origin.x;
    }

    relay::AcousticPassage Passage(GridCoord a, GridCoord b) const {
        if (!Built(a) || !Built(b)) return {};
        const bool alongX = a.y == b.y;
        const GridCoord first = alongX ? (a.x < b.x ? a : b) : (a.y < b.y ? a : b);
        const auto& chunk = ChunkAt(first);
        const EdgeKind edge = (alongX ? chunk.east : chunk.north)[Index(first)];
        switch (edge) {
        case EdgeKind::Open:
        case EdgeKind::Arch: return {edge, 0.f};
        case EdgeKind::Window:
        case EdgeKind::Door: return {edge, relay::ShutOpening};
        default: return {};
        }
    }
};

inline GridCoord Somewhere(Rolls& roll, GridCoord low, GridCoord high) {
    const int x = roll.Roll((high.x - low.x + 1) * MapConstants::ChunkCells);
    const int y = roll.Roll((high.y - low.y + 1) * MapConstants::ChunkCells);
    return {low.x * MapConstants::ChunkCells + x, low.y * MapConstants::ChunkCells + y};
}

struct WayLines final { std::vector<std::string> sweeps, ways; };

// The built chunks' bounds come from the golden's own map lines; everything else is worked out here.
inline WayLines PlayWays(MapSettings settings, const std::vector<RoomModuleData>& modules, std::istream& golden) {
    WayLines lines;
    for (std::string text; std::getline(golden, text);) {
        std::istringstream in(text);
        int seed, number;
        GridCoord low, high;
        if (text.empty() || text[0] == '#' || !(in >> seed >> number) || number != -1 || !(in >> low.x >> low.y >> high.x >> high.y)) continue;
        settings.seed = seed;
        const BuiltMap map(MapGenerator(settings, modules), low, high);
        lines.sweeps.push_back(Line(seed, -1, low.x, low.y, high.x, high.y) + " " + map.Text());
        const relay::SweepMap sweep{map.Queries(), [&](GridCoord cell) { return map.Zone(cell); },
            [](GridCoord, GridCoord) { return true; }, [](GridCoord, GridCoord) { return false; }};
        Rolls roll(seed);

        for (int k = 0; k < 40; ++k) {
            const auto cell = Somewhere(roll, low, high);
            const int offsetX = roll.Roll(9) - 4, offsetZ = roll.Roll(9) - 4, look = roll.Roll(static_cast<int>(std::size(Looks)));
            const int step = roll.Roll(3), learning = roll.Roll(2);
            auto feet = BuiltMap::Center(cell);
            feet.x += offsetX * .25f;
            feet.z += offsetZ * .25f;
            std::uint32_t rng = static_cast<std::uint32_t>(911 + 2 * k) | 1u;
            const auto rules = relay::SweepRules::Of(true, step, learning != 0);
            relay::PathField player(relay::PlayerFieldCap);
            relay::placement_detail::BuildField(player, map.Queries(), cell);
            std::vector<relay::SweepPoint> candidates;
            int band = rules.nearest;
            for (; band >= 0; --band) {
                candidates = relay::SweepFirstCandidates(sweep, cell, feet, Looks[look], {}, player, rules.bands[band]);
                if (!candidates.empty()) break;
            }
            std::string line = Line(seed, k, cell.x, cell.y, offsetX, offsetZ, look, step, learning, candidates.size());
            if (!candidates.empty()) {
                Digest list, rest;
                for (const auto& point : candidates) list.Add(point.cell.x, point.cell.y);
                const auto first = candidates.front().cell;
                const float leg = rules.bands[band].minWarning;
                const auto safe = relay::WalkSweep(sweep, first, 20, relay::SweepDoors::Openable, player, feet, leg);
                bool far = false;
                for (const auto& visit : safe.Visits())
                    far |= relay::placement_detail::WarningAt(player, visit.cell, BuiltMap::Center(visit.cell), feet) >= 42.f;
                const auto points = relay::SweepRemaining(sweep, first, feet, player, rng, leg, rules.LegWarning());
                for (const auto point : points) rest.Add(point.x, point.y);
                line += " " + Line(band) + " " + list.Text() + " " +
                    Line(first.x, first.y, safe.Visits().size(), far, points.size(), points.back().x, points.back().y) + " " + rest.Text();
            }
            lines.sweeps.push_back(std::move(line));
        }

        relay::RelayWay way;
        for (int k = 0; k < 24; ++k) {
            const auto cell = Somewhere(roll, low, high);
            const int x = cell.x * 12 + roll.Roll(12), z = cell.y * 12 + roll.Roll(12);
            const bool moving = roll.Roll(3) > 0;
            const int look = roll.Roll(static_cast<int>(std::size(Looks)));
            way.Build({x * .25f, 0.f, z * .25f}, moving, Looks[look], map.Queries().built, map.Queries().passage);
            const int stepX = roll.Roll(9) - 4, stepZ = roll.Roll(9) - 4;
            const float slide = way.Slide({(x + stepX) * .25f, 0.f, (z + stepZ) * .25f});
            Digest own, ahead;
            int cells = 0;
            const auto millimetres = [](float value) { return static_cast<std::int32_t>(std::floor(value * 1000.0 + .5)); };
            const auto metres = [&](float value) { return value < relay::Unreachable ? millimetres(value) : -1; };
            for (int dy = -14; dy <= 14; ++dy)
                for (int dx = -14; dx <= 14; ++dx) {
                    const GridCoord at{cell.x + dx, cell.y + dy};
                    const float lean = way.Ahead(at, slide);
                    if (lean < relay::Unreachable) ++cells;
                    own.Add(metres(way.Body(at)));
                    ahead.Add(metres(lean));
                }
            lines.ways.push_back(Line(seed, k, x, z, moving, look, map.Built(cell), stepX, stepZ, millimetres(slide), cells) + " " + own.Text() + " " + ahead.Text());
        }
    }
    return lines;
}

// guards.txt carries the map round each room as it stood, so its lines are copied up to the walks.
inline std::vector<std::string> PlayGuards(std::istream& golden) {
    std::vector<std::string> lines;
    run_rooms::PlainCorridor room;
    std::map<std::pair<int, int>, char> sides;
    GridCoord low;
    relay::PlacementQueries map;
    const auto side = [&](GridCoord cell, bool east) {
        const auto found = sides.find({cell.x, cell.y});
        if (found == sides.end()) return 0;
        const int code = found->second - 'A';
        return east ? code / 5 : code % 5;
    };
    map.built = [&](GridCoord cell) { return sides.contains({cell.x, cell.y}); };
    map.sanctuary = [](GridCoord) { return false; };
    map.passage = [&](GridCoord a, GridCoord b) -> relay::AcousticPassage {
        const bool alongX = a.y == b.y;
        const int kind = side(alongX ? (a.x < b.x ? a : b) : (a.y < b.y ? a : b), alongX);
        if (kind == 1) return {EdgeKind::Open, 0.f};
        if (kind == 2) return {EdgeKind::Door, relay::ShutOpening};
        return {};
    };
    for (std::string text; std::getline(golden, text);) {
        if (!text.empty() && text.back() == '\r') text.pop_back();
        if (text.empty() || text[0] == '#') continue;
        std::istringstream in(text);
        int seed, number, k;
        in >> seed >> number >> k;
        if (k == -1) {
            room = {};
            sides.clear();
            GridCoord first, axis;
            int length = 0;
            in >> room.outside.x >> room.outside.y >> first.x >> first.y >> axis.x >> axis.y >> length >> room.beyond.x >> room.beyond.y >> low.x >> low.y;
            for (int i = 0; i < length; ++i) room.cells.push_back({first.x + axis.x * i, first.y + axis.y * i});
            lines.push_back(text);
            continue;
        }
        if (k < -1) {
            std::string row;
            in >> row;
            for (int i = 0; i < static_cast<int>(row.size()); ++i)
                if (row[i] != '.') sides[{low.x + i, low.y - 2 - k}] = row[i];
            lines.push_back(text);
            continue;
        }
        GridCoord from, to;
        int doors = 0;
        in >> from.x >> from.y >> to.x >> to.y >> doors;
        std::string line = Line(seed, number, k, from.x, from.y, to.x, to.y, doors);
        if (!map.built(from) || !map.built(to)) {
            lines.push_back(line + " -1");
            continue;
        }
        const relay::RunGuard guard(&room, to);
        relay::placement_detail::Walk walk(map, from, 64, doors != 0, guard);
        const auto* goal = walk.Find(to);
        const bool fallback = !goal && guard;
        if (fallback) {
            walk = relay::placement_detail::Walk(map, from, 64, doors != 0);
            goal = walk.Find(to);
        }
        std::vector<GridCoord> path;
        if (goal)
            for (auto at = static_cast<std::size_t>(goal - walk.Visits().data()); at != 0; at = walk.Visits()[at].parent)
                path.push_back(walk.Visits()[at].cell);
        std::reverse(path.begin(), path.end());
        Digest digest;
        for (const auto cell : path) digest.Add(cell.x, cell.y);
        const relay::placement_detail::Walk near(map, to, 20, true, guard);
        int placed = 0;
        for (const auto& visit : near.Visits()) placed += !guard.Holds(visit.cell);
        lines.push_back(line + " " + Line(guard ? 1 : 0, goal != nullptr, fallback, path.size()) + " " + digest.Text() + " " +
            Line(near.Visits().size(), placed));
    }
    return lines;
}

} // namespace frontrooms::migration::rule_goldens
