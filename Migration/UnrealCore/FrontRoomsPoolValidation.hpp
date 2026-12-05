#pragma once

#include "FrontRoomsPoolRepair.hpp"

#include <iomanip>
#include <locale>
#include <sstream>

namespace frontrooms::migration::pool {

struct PoolValidation final {
    std::vector<std::string> errors, warnings;
};

namespace pool_validation_detail {

inline std::string CellName(GridCoord p) {
    return "(" + std::to_string(p.x) + ", " + std::to_string(p.y) + ")";
}

inline std::string Metres(float value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(2) << value;
    return out.str();
}

inline std::string_view WaterName(Water water) {
    constexpr std::array<std::string_view, 4> names{"Dry", "Wet", "Ankle", "Wade"};
    const auto index = static_cast<std::size_t>(water);
    return index < names.size() ? names[index] : "unknown";
}

inline std::string_view ModuleEdgeName(ModuleEdge edge) {
    switch (edge) {
    case ModuleEdge::Wall: return "Wall";
    case ModuleEdge::Open: return "Open";
    case ModuleEdge::Arch: return "Arch";
    case ModuleEdge::Door: return "Door";
    }
    return "unknown";
}

inline constexpr std::array<std::string_view, 24> StandInKits{
    "Kit_TowelDesk", "Kit_SignBlank", "Kit_LockerBank", "Kit_LockerBench", "Kit_ShowerSet", "Kit_GlassBlockHalfWall",
    "Kit_GlassBlockWall", "Kit_FloorDrain", "Kit_MainDrainGrate", "Kit_PoolLadder", "Kit_GuardChair", "Kit_RingBuoy",
    "Kit_RulesBoard", "Kit_PaceClock", "Kit_DepthMark", "Kit_ObsWindow", "Kit_Soffit", "Kit_Beam", "Kit_PipeRail",
    "Kit_GateBars", "Kit_PipeRun", "Kit_Oculus", "Kit_SlideTube", "Kit_CourtLines"
};

using edge_rule_detail::PlacedRoom;
using pool_repair_detail::TerrainAt;

inline CellTerrain LocalTerrain(const PlacedRoom& room, GridCoord local) {
    return TerrainAt(room, {room.placement->origin.x + local.x, room.placement->origin.y + local.y});
}

inline void VerifyWalkOuts(const PlacedRoom& room, const RoomModuleData& module, PoolValidation& result) {
    const auto width = module.width, depth = module.depth;
    const CellRect limits{0, 0, width, depth};
    std::vector<bool> visited(static_cast<std::size_t>(width * depth));
    std::vector<GridCoord> stack;
    for (int y = 0; y < depth; ++y) {
        for (int x = 0; x < width; ++x) {
            const GridCoord start{x, y};
            if (visited[x + width * y] || LocalTerrain(room, start).water != Water::Wade) continue;
            visited[x + width * y] = true;
            stack.push_back(start);
            bool hasWayOut = false;
            while (!stack.empty()) {
                const auto p = stack.back();
                stack.pop_back();
                const auto terrain = LocalTerrain(room, p);
                if (terrain.connector == Connector::Stair) hasWayOut = true;
                for (const auto step : WalkSteps) {
                    const GridCoord next{p.x + step.x, p.y + step.y};
                    if (module.EdgeAt(p.x, p.y, step.x, step.y) == ModuleEdge::Wall) continue;
                    if (!limits.Contains(next.x, next.y)) {
                        hasWayOut = true;
                        continue;
                    }
                    const auto other = LocalTerrain(room, next);
                    const auto index = next.x + width * next.y;
                    if (other.water == Water::Wade) {
                        if (!visited[index]) {
                            visited[index] = true;
                            stack.push_back(next);
                        }
                    } else if (other.EdgeFloor(-step.x, -step.y) - terrain.EdgeFloor(step.x, step.y) <= StepUpMeters + 1e-3f) {
                        hasWayOut = true;
                    }
                }
            }
            if (!hasWayOut)
                result.errors.push_back(room.placement->label + ": Pool: the basin round cell " + CellName(start) +
                    " has no way out (steps, a beach or a stair).");
        }
    }
}

inline void VerifyModule(const PlacedRoom& room, PoolValidation& result) {
    if (!room.authored) return;
    const auto& data = *room.authored;
    const auto& module = data.module;
    const auto width = module.width, depth = module.depth;
    const float ceiling = MapConstants::CeilingMeters(module.height);
    for (int y = 0; y < depth; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto terrain = LocalTerrain(room, {x, y});
            const auto at = room.placement->label + ": Pool cell " + CellName({x, y});
            if (terrain.water > Water::Wade)
                result.errors.push_back(at + ": unknown water class " + std::to_string(static_cast<int>(terrain.water)) + ".");
            if (terrain.connector > Connector::Void)
                result.errors.push_back(at + ": unknown connector " + std::to_string(static_cast<int>(terrain.connector)) + ".");
            if (terrain.connector == Connector::Stair) {
                const float end = terrain.stairFrom + terrain.stairRisers * terrain.stairRun;
                if (terrain.stairDir < 0 || terrain.stairDir > 3)
                    result.errors.push_back(at + ": stair direction " + std::to_string(terrain.stairDir) + " (0 to 3).");
                if (terrain.stairRisers <= 0 || terrain.stairRise <= 0.f || terrain.stairRun <= 0.f)
                    result.errors.push_back(at + ": a stair needs risers, a rise and a run.");
                else if (terrain.stairFrom < -1e-3f || end > CellMeters + 1e-3f)
                    result.errors.push_back(at + ": the flight (" + Metres(end) + " m) leaves the cell.");
                else if (terrain.stairRise > .2f || terrain.stairRun < .25f)
                    result.warnings.push_back(at + ": steps of " + Metres(terrain.stairRise) + " x " + Metres(terrain.stairRun) +
                        " m are steeper than the family's 0.18 x 0.28.");
            }
            const float highest = terrain.HighestFloor();
            if (terrain.HasWater()) {
                if (terrain.waterY <= highest + 1e-3f && terrain.connector != Connector::Stair)
                    result.warnings.push_back(at + ": " + std::string{WaterName(terrain.water)} + " water at " +
                        Metres(terrain.waterY) + " stands under its floor (" + Metres(highest) + ").");
                const float depthOfWater = terrain.waterY - terrain.LowestFloor();
                if (depthOfWater > 1.37f + 5e-3f)
                    result.errors.push_back(at + ": " + Metres(depthOfWater) + " m of water, deeper than D6's 1.37 m.");
                if (terrain.waterY > room.BaseY() + ceiling - 1.5f)
                    result.errors.push_back(at + ": the water line is within 1.5 m of the ceiling.");
            }
            if (terrain.water == Water::Wade && terrain.connector != Connector::Stair && terrain.waterY - highest < .3f)
                result.warnings.push_back(at + ": Wade with " + Metres(terrain.waterY - highest) + " m of water reads as Ankle.");
        }
    }

    constexpr std::array<std::string_view, 4> sides{"South", "North", "West", "East"};
    constexpr std::array<std::string_view, 5> styles{"None", "RoundArch", "ObsWindow", "ClearGlass", "Gate"};
    for (const auto& record : data.records) {
        const auto side = static_cast<std::size_t>(record.side);
        const auto style = static_cast<std::size_t>(record.style);
        const auto at = room.placement->label + ": Pool edge " +
            std::string{side < sides.size() ? sides[side] : "unknown"} + " " + std::to_string(record.index);
        if (style >= styles.size()) result.errors.push_back(at + ": unknown style " + std::to_string(style) + ".");
        if (record.style == EdgeStyle::RoundArch) {
            if (record.archWidth < 1.4f - 1e-3f || record.archWidth > 2.4f + 1e-3f)
                result.errors.push_back(at + ": a round-headed arch is 1.4 to 2.4 m wide (" + Metres(record.archWidth) + ").");
            if (record.crown > ceiling - .3f + 1e-3f)
                result.errors.push_back(at + ": crown " + Metres(record.crown) + " m is over the ceiling less 0.3 (" +
                    Metres(ceiling - .3f) + ").");
            if (record.crown - record.archWidth * .5f < 1.2f)
                result.warnings.push_back(at + ": the springing line sits under 1.2 m.");
        }
        const bool alongX = record.side == ModuleSide::South || record.side == ModuleSide::North;
        auto edge = ModuleEdge::Wall;
        if (side < sides.size() && record.index >= 0 && record.index < (alongX ? width : depth)) {
            const std::array<const std::vector<ModuleEdge>*, 4> edges{&module.south, &module.north, &module.west, &module.east};
            edge = (*edges[side])[record.index];
        }
        if ((record.style == EdgeStyle::RoundArch || record.style == EdgeStyle::Gate) && edge != ModuleEdge::Arch)
            result.errors.push_back(at + ": a " + std::string{styles[style]} + " needs an Arch edge (it is " +
                std::string{ModuleEdgeName(edge)} + ").");
        if ((record.style == EdgeStyle::ObsWindow || record.style == EdgeStyle::ClearGlass) && edge != ModuleEdge::Wall)
            result.errors.push_back(at + ": a " + std::string{styles[style]} + " is a solid edge (it is " +
                std::string{ModuleEdgeName(edge)} + ").");
    }

    VerifyWalkOuts(room, module, result);
    for (const auto& item : data.standIns) {
        if (std::find(StandInKits.begin(), StandInKits.end(), item.kit) == StandInKits.end())
            result.errors.push_back(room.placement->label + ": Pool stand-in '" + item.kit +
                "' is not a known kit (FrontRoomsPoolStandIns).");
        if (item.x < -.01f || item.z < -.01f || item.x > module.WidthMetres() + .01f || item.z > module.DepthMetres() + .01f)
            result.warnings.push_back(room.placement->label + ": Pool stand-in " + item.kit + " at (" +
                Metres(item.x) + ", " + Metres(item.z) + ") stands outside the room.");
    }
}

inline void VerifyCustomColumns(const PlacedRoom& room, PoolValidation& result) {
    if (!room.authored || room.authored->module.columns != ModuleColumns::Custom) return;
    const auto& module = room.authored->module;
    const auto& columns = module.customColumns;
    for (std::size_t p = 0; p < columns.size(); ++p) {
        const auto column = columns[p];
        const auto x = column.x, y = column.y;
        if (x <= 0 || y <= 0 || x >= module.width || y >= module.depth) continue;
        if (module.EdgeAt(x - 1, y - 1, 1, 0) != ModuleEdge::Open || module.EdgeAt(x - 1, y, 1, 0) != ModuleEdge::Open ||
            module.EdgeAt(x - 1, y - 1, 0, 1) != ModuleEdge::Open || module.EdgeAt(x, y - 1, 0, 1) != ModuleEdge::Open)
            result.errors.push_back(room.placement->label + ": the column at " + CellName({x, y}) +
                " meets an inner wall or doorway.");
        for (std::size_t q = p + 1; q < columns.size(); ++q) {
            const auto dx = (columns[q].x - x) * CellMeters;
            const auto dy = (columns[q].y - y) * CellMeters;
            if (dx * dx + dy * dy < 2.4f * 2.4f - 1e-3f)
                result.errors.push_back(room.placement->label + ": columns closer than 2.4 m.");
        }
    }
}

inline std::vector<PlacedRoom> ResolveRooms(const PoolRecipe& recipe, std::span<const PoolEdgeModule> library) {
    std::vector<PlacedRoom> rooms;
    rooms.reserve(recipe.rooms.size());
    for (const auto& room : recipe.rooms) {
        const auto module = std::find_if(library.begin(), library.end(), [&](const auto& candidate) {
            return candidate.module.id == room.sourceId;
        });
        rooms.push_back({&room, module != library.end() ? &*module : nullptr});
    }
    return rooms;
}

} // namespace pool_validation_detail

template <typename ReadEdge>
PoolValidation ValidatePoolPlan(const PoolRecipe& recipe, const PoolInitialEdges& graph, std::span<const PoolEdgeModule> library,
    GridCoord entrance, GridCoord front, GridCoord exit, ReadEdge&& readEdge) {
    using namespace pool_validation_detail;
    PoolValidation result;
    const auto rooms = ResolveRooms(recipe, library);
    const auto roomAt = [&](GridCoord p) -> const PlacedRoom* {
        const int index = graph.RoomIndex(p);
        return index >= 0 ? &rooms[index] : nullptr;
    };
    const auto terrainAt = [&](GridCoord p) {
        const auto* room = roomAt(p);
        return room ? TerrainAt(*room, p) : CellTerrain{};
    };
    const auto canStep = [&](GridCoord p, GridCoord q) {
        if (!roomAt(q)) return false;
        const auto edge = readEdge(p, q);
        return CanStep(terrainAt(p), terrainAt(q), edge, {q.x - p.x, q.y - p.y});
    };
    const auto isDark = [&](GridCoord p) {
        const auto* room = roomAt(p);
        return room && room->placement->part == PoolRecipePart::Dark;
    };

    for (const auto& room : rooms) VerifyModule(room, result);

    const auto reached = WalkTree::Search(entrance, canStep);
    for (const auto& room : recipe.rooms) {
        const auto& at = room.origin;
        const CellRect rect{at.x, at.y, room.width, room.depth};
        if (std::none_of(reached.Order().begin(), reached.Order().end(), [&](auto p) { return rect.Contains(p.x, p.y); }))
            result.errors.push_back(room.label + " is not reached from the entrance.");
    }

    const auto dry = WalkTree::Search(entrance, [&](GridCoord p, GridCoord q) { return !isDark(q) && canStep(p, q); });
    if (!dry.Contains(front)) result.errors.push_back("N " + CellName(front) + " is not reached without the dark zone.");

    const auto back = WalkTree::Search(entrance, [&](GridCoord p, GridCoord q) { return roomAt(q) && canStep(q, p); });
    const auto trapped = std::find_if(reached.Order().begin(), reached.Order().end(), [&](auto p) { return !back.Contains(p); });
    if (trapped != reached.Order().end()) {
        const auto* room = roomAt(*trapped);
        result.errors.push_back("No way back to the entrance from " + CellName(*trapped) +
            " (" + (room ? room->placement->label : "") + ").");
    }

    const auto noStair = WalkTree::Search(entrance, [&](GridCoord p, GridCoord q) {
        const auto* room = roomAt(q);
        return (!room || room->placement->id != "PL_FireStair") && canStep(p, q);
    });
    const auto bypass = std::find_if(noStair.Order().begin(), noStair.Order().end(), isDark);
    if (bypass != noStair.Order().end())
        result.errors.push_back("The dark zone is reached without the fire stair (at " + CellName(*bypass) + ").");

    const auto stair = std::find_if(recipe.rooms.begin(), recipe.rooms.end(), [](const auto& room) { return room.id == "PL_FireStair"; });
    if (stair != recipe.rooms.end()) {
        const GridCoord top{stair->origin.x, stair->origin.y + stair->depth - 1};
        const auto* gate = graph.Find(top, {top.x, top.y + 1});
        if (!gate || !gate->record || gate->record->style != EdgeStyle::Gate)
            result.errors.push_back("The fire stair's north edge carries no gate record.");
    }

    for (const auto& edge : graph.ordered) {
        if (edge.kind != EdgeKind::Door) continue;
        const auto a = terrainAt(edge.a), b = terrainAt(edge.b);
        if ((a.HasWater() && a.waterY > -.03f + 1e-3f) || (b.HasWater() && b.waterY > -.03f + 1e-3f))
            result.errors.push_back("The door at " + CellName(edge.a) + "-" + CellName(edge.b) + " stands in water over -0.03.");
    }

    const auto n = terrainAt(front);
    if (n.water != Water::Dry || std::abs(n.floorY) > 1e-3f || n.connector != Connector::None)
        result.errors.push_back("N " + CellName(front) + " is not dry at 0.");
    if (const auto* room = roomAt(front); room && room->authored && room->authored->module.height != ZoneHeight::Standard)
        result.errors.push_back("N " + CellName(front) + " is not Standard height.");
    const auto chunk = MapGenerator::ChunkOf(exit);
    const GridCoord local{exit.x - chunk.x * MapConstants::ChunkCells, exit.y - chunk.y * MapConstants::ChunkCells};
    if (local.x < 1 || local.x > MapConstants::ChunkCells - 2 || local.y < 1 || local.y > MapConstants::ChunkCells - 2)
        result.errors.push_back("X " + CellName(exit) + " is at chunk-local " + CellName(local) + ", outside 1..6.");

    for (const auto& room : rooms) VerifyCustomColumns(room, result);
    return result;
}

} // namespace frontrooms::migration::pool
