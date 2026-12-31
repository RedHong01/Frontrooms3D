#pragma once

#include "FrontRoomsRelayPlacement.hpp"
#include "FrontRoomsSweepGoldens.hpp"
#include "FrontRoomsWayCueToward.hpp"

#include <map>
#include <memory>

// Where the Relay's first visit of a run stands, by the script of Unity's FrontRoomsUnrealRuleGoldens.First: players all over
// floor 1 with its reception and the floor below with its station, cells with and without room for it by the same rolls.
namespace frontrooms::migration::rule_goldens {

inline constexpr int VisitRuns = 25;

// Such a floor as its data stands: the chunks round its start door are built, and every door is as somebody left it.
class VisitFloor final {
public:
    StartGroupLayout layout;
    StairFloorReservation reservation;
    std::vector<GridCoord> walk; // From the start door to the EXIT on floor 1, to the station below it.
    GridCoord door, goal, exit, low, high; // The goal: the cell before the EXIT on floor 1, the station's TV below it.
    bool strip = false;

    // Null where a run has no such floor.
    static std::unique_ptr<VisitFloor> Make(MapSettings settings, const std::vector<RoomModuleData>& modules, const Stations& stations,
                                            std::int32_t runSeed, int floor, int radius) {
        settings.seed = runSeed;
        MapGenerator above(settings, modules);
        const auto start = PlanStartGroup(above, stations.start, {85, 2}, 20, nullptr, true);
        if (!start) return nullptr;
        const auto down = PlanWalkableStairExit(above, *start);
        if (floor == 1) {
            auto made = std::unique_ptr<VisitFloor>(new VisitFloor(above, start->carve, start->layout, start->layout.door, radius));
            made->strip = true;
            made->exit = down ? down->exit : start->layout.exit;
            made->reservation.exit = down;
            for (int y = made->layout.door.y; y <= made->layout.front.y; ++y) made->walk.push_back({made->layout.door.x, y});
            made->goal = made->layout.front;
            return made;
        }
        if (!down) return nullptr;
        settings.seed = PlanStairFloorSeed(settings, modules, runSeed, 2, down->exit, 1, true).seed;
        const MapGenerator below(settings, modules);
        const auto door = down->NextDoor();
        const auto plan = ChooseStairExit(below, down->area, door, 1, StairExitBand::ForFloor(2));
        if (!plan) return nullptr;
        const auto station = PlanFloorStation(below, &stations.waiting, &stations.desk, down->area, door, *plan).plan;
        if (!station) return nullptr;
        auto made = std::unique_ptr<VisitFloor>(new VisitFloor(below, station->carve, station->layout, door, radius));
        made->exit = plan->stair.exit;
        made->reservation = {down->area, door, plan->stair};
        made->walk = station->walk;
        made->goal = Beacon(station->module, station->layout);
        return made;
    }

    bool Reserved(GridCoord cell) const { return reservation.IsReserved(cell) || (strip && layout.InStrip(cell)); }
    bool Built(GridCoord cell) const {
        const auto at = MapGenerator::ChunkOf(cell);
        return at.x >= low.x && at.x <= high.x && at.y >= low.y && at.y <= high.y && !Reserved(cell);
    }

    EdgeKind Edge(GridCoord a, GridCoord b) {
        const bool east = a.y == b.y;
        const GridCoord from = (east ? a.x < b.x : a.y < b.y) ? a : b;
        const auto coord = MapGenerator::ChunkOf(from);
        const auto [found, made] = chunks_.try_emplace({coord.x, coord.y});
        if (made) {
            found->second = generator_.Generate(coord, 0, 1);
            carve_.Apply(generator_, found->second);
        }
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        return (east ? found->second.east : found->second.north)[LocalIndex(from.x - origin.x, from.y - origin.y)];
    }

    // Half of the doors are shut, a quarter ajar, a quarter broken.
    int LeaveDoors(Rolls& roll) {
        for (int y = low.y * MapConstants::ChunkCells; y < (high.y + 1) * MapConstants::ChunkCells; ++y)
            for (int x = low.x * MapConstants::ChunkCells; x < (high.x + 1) * MapConstants::ChunkCells; ++x)
                for (int side = 0; side < 2; ++side) {
                    const GridCoord at{x, y}, next = wayfinding::Next(at, side);
                    if (Built(at) && Built(next) && Edge(at, next) == EdgeKind::Door) doors_[{x, y, side}] = roll.Roll(4);
                }
        return static_cast<int>(doors_.size());
    }

    relay::AcousticPassage Passage(GridCoord a, GridCoord b) {
        if (!Built(a) || !Built(b)) return {};
        const auto kind = Edge(a, b);
        if (kind == EdgeKind::Wall) return {};
        return {kind, kind == EdgeKind::Door ? DoorCost(a, b) : kind == EdgeKind::Window ? relay::ShutOpening : 0.f};
    }

    // What the wall arrows read; no inner door is locked on a floor with a station.
    wayfinding::Topology Topology() {
        wayfinding::Topology map;
        map.isBuilt = [this](GridCoord cell) { return Built(cell); };
        map.isReserved = [this](GridCoord cell) { return Reserved(cell); };
        map.edge = [this](GridCoord a, GridCoord b) { return Edge(a, b); };
        map.frontierEdge = [this](GridCoord built, GridCoord unbuilt) {
            wayfinding::Topology edges;
            edges.edge = [this](GridCoord a, GridCoord b) { return Edge(a, b); };
            return wayfinding::FrontierEdgeOf(generator_, edges, built, unbuilt);
        };
        map.crossing = [this](GridCoord a, GridCoord b) {
            const auto kind = Edge(a, b);
            return wayfinding::WalkingCost(kind, kind == EdgeKind::Door ? DoorCost(a, b) : 0.f, false);
        };
        return map;
    }

private:
    MapGenerator generator_;
    MapCarve carve_;
    std::map<std::pair<int, int>, ChunkSnapshot> chunks_;
    std::map<std::tuple<int, int, int>, int> doors_;

    VisitFloor(const MapGenerator& generator, const MapCarve& carve, const StartGroupLayout& plan, GridCoord start, int radius)
        : layout(plan), door(start), generator_(generator), carve_(carve) {
        carve_.InstallBorders(generator_);
        const auto centre = MapGenerator::ChunkOf(door);
        low = {centre.x - radius, centre.y - radius};
        high = {centre.x + radius, centre.y + radius};
    }

    float DoorCost(GridCoord a, GridCoord b) const {
        const bool east = a.y == b.y;
        const GridCoord from = (east ? a.x < b.x : a.y < b.y) ? a : b;
        const auto left = doors_.find({from.x, from.y, east ? 0 : 1});
        const int state = left == doors_.end() ? 0 : left->second;
        return state == 1 ? relay::AjarOpening : state == 2 ? 0.f : relay::ShutOpening;
    }

    static GridCoord Beacon(const RoomModuleData& module, const StartGroupLayout& layout) {
        constexpr float Size = MapConstants::CellSizeMeters;
        for (const auto& marker : module.markers)
            if (marker.kind == ModuleMarkerKind::StationBeacon)
                return {layout.station.x + static_cast<int>(std::floor(marker.x / Size)), layout.station.y + static_cast<int>(std::floor(marker.z / Size))};
        return layout.e1In;
    }
};

// Which wall the TV hangs on comes from the golden's own floor lines; everything else is worked out here.
inline std::vector<std::string> PlayFirstVisits(const MapSettings& settings, const std::vector<RoomModuleData>& modules, const Stations& stations, std::istream& golden) {
    constexpr int Stands = 24, Reach = 14;
    // How many cells in 64 have room for it; in the last mode only cells twelve and thirteen steps away.
    constexpr int Room[]{64, 64, 48, 24, 8, 2, 32}, Modes = static_cast<int>(std::size(Room));
    std::map<std::pair<int, int>, int> walls;
    for (std::string text; std::getline(golden, text);) {
        std::istringstream in(text);
        int seed, floor, number, skipped, wall;
        if (text.empty() || text[0] == '#' || !(in >> seed >> floor >> number) || number != -1) continue;
        for (int i = 0; i < 6; ++i) in >> skipped;
        if (in >> wall) walls[{seed, floor}] = wall;
    }

    std::vector<std::string> lines;
    for (int run = 0; run < VisitRuns; ++run)
        for (int floor = 1; floor <= 2; ++floor) {
            const auto seed = PlayedSeed(run);
            const auto map = VisitFloor::Make(settings, modules, stations, seed, floor, run % 3 == 2 ? 2 : 3);
            if (!map) {
                lines.push_back(Line(seed, floor, -1));
                continue;
            }
            Rolls roll(seed + floor);
            const int doors = map->LeaveDoors(roll), wall = walls.contains({seed, floor}) ? walls[{seed, floor}] : -1;
            const auto& l = map->layout;
            Digest walk;
            for (const auto cell : map->walk) walk.Add(cell.x, cell.y);
            lines.push_back(Line(seed, floor, -1, map->door.x, map->door.y, l.station.x, l.station.y, map->goal.x, map->goal.y, wall, map->exit.x, map->exit.y,
                map->low.x, map->low.y, map->high.x, map->high.y, map->walk.size(), doors) + " " + walk.Text());

            const auto topology = map->Topology();
            wayfinding::CalmRoute arrows;
            arrows.SetExit(map->exit);
            arrows.SetStation(map->goal, wall);
            relay::PlacementQueries queries;
            queries.built = topology.isBuilt;
            queries.sanctuary = topology.isReserved;
            queries.passage = [&](GridCoord a, GridCoord b) { return map->Passage(a, b); };
            queries.center = [](GridCoord cell) { return BuiltMap::Center(cell); };
            queries.nearStation = [&](GridCoord cell) {
                return cell.x >= l.station.x - 1 && cell.x <= l.station.x + l.station.w && cell.y >= l.station.y - 1 && cell.y <= l.station.y + l.station.h;
            };
            queries.firstSendProtected = [&](GridCoord cell) {
                return floor == 1 ? relay::NearFirstFloorWalk(l, cell) : relay::NearWalk(map->walk, cell);
            };
            queries.stairwell = [&](GridCoord cell) { return map->reservation.IsExit(cell) || (floor > 1 && map->reservation.IsStart(cell)); };
            for (int k = 0; k < Stands; ++k) {
                // The strip goes back to the map for floor 1's second half; the key below is taken by then.
                const bool later = k >= Stands / 2;
                if (floor == 1) map->strip = !later;
                GridCoord cell;
                do {
                    if (k % 2 == 0) {
                        const int x = roll.Roll(2 * Reach + 1) - Reach, y = roll.Roll(2 * Reach + 1) - Reach;
                        cell = {map->door.x + x, map->door.y + y};
                    } else cell = Somewhere(roll, map->low, map->high);
                } while (!map->Built(cell));
                const int offsetX = roll.Roll(9) - 4, offsetZ = roll.Roll(9) - 4, look = roll.Roll(static_cast<int>(std::size(Looks))), mode = roll.Roll(Modes);
                arrows.SetStationKeyTaken(floor > 1 && later);
                arrows.Refresh(topology, cell, later);

                const relay::placement_detail::Walk steps(queries, cell, 20);
                queries.fitsUnseen = [&](relay::Point point) {
                    const GridCoord at{static_cast<int>(std::floor(point.x / 3.f)), static_cast<int>(std::floor(point.z / 3.f))};
                    if (mode == Modes - 1 && steps.Find(at)->steps != 12 && steps.Find(at)->steps != 13) return false;
                    const auto number = static_cast<std::uint32_t>(seed) + static_cast<std::uint32_t>(k) * 7919u +
                        static_cast<std::uint32_t>(at.x) * 92821u + static_cast<std::uint32_t>(at.y) * 68917u;
                    return Rolls(static_cast<std::int32_t>(number)).Roll(64) < Room[mode];
                };
                relay::PlacementRequest request;
                request.playerCell = request.estimateCell = cell;
                request.playerFeet = BuiltMap::Center(cell);
                request.playerFeet.x += offsetX * .25f;
                request.playerFeet.z += offsetZ * .25f;
                request.estimate = request.playerFeet;
                request.playerForward = Looks[look];
                request.firstSend = true;
                std::string source = "0 0 " + Digest().Text();
                if (floor == 1) request.flowAnchor = l.front;
                else {
                    request.flowAnchor = arrows.Target();
                    request.useDynamicFlowRoute = true;
                    request.arrowsWay = way_cue::ArrowsWay(arrows, cell, topology.isBuilt);
                    relay::PathField flow(relay::SourceFieldCap);
                    relay::placement_detail::BuildField(flow, queries, *request.flowAnchor);
                    if (std::isfinite(flow.At(cell).metres)) {
                        const bool led = !request.arrowsWay.empty();
                        const auto way = led ? request.arrowsWay : relay::placement_detail::FollowField(flow, cell);
                        Digest digest;
                        for (const auto at : way) digest.Add(at.x, at.y);
                        source = Line(led ? 1 : 0, way.size()) + " " + digest.Text();
                    }
                }
                std::uint32_t rng = static_cast<std::uint32_t>(911 + 2 * k) | 1u;
                const auto visit = relay::ChooseArrival(queries, request, rng);
                auto line = Line(seed, floor, k, cell.x, cell.y, offsetX, offsetZ, look, mode, floor == 1 && later, floor > 1 && later);
                if (visit) {
                    const auto metres = static_cast<std::int32_t>(std::floor(visit->warningMetres * 1000.0 + .5));
                    line += " " + Line(visit->rung, visit->rungCandidates[0], visit->rungCandidates[1], visit->rungCandidates[2],
                        visit->cell.x, visit->cell.y, visit->steps, metres);
                } else line += " 0 0 0 0 0 0 -1 0";
                lines.push_back(line + " " + source);
            }
        }
    return lines;
}

} // namespace frontrooms::migration::rule_goldens
