#pragma once

#include "FrontRoomsLostSheet.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace frontrooms::migration::lost_sheet_body
{
    enum class Goal { None, Exit, Station };
    enum class PaperScale : uint8_t { Eighth, ThreeThirtySeconds, Sixteenth, ThirtySecond };

    struct Print
    {
        int floor = 1;
        int sheet = 0;
        int matchSheet = 0;
        SheetWall wall = SheetWall::North;
        Goal goal = Goal::None;
        PaperScale paperScale = PaperScale::Sixteenth;
        bool exitLocked = false;
        bool stationFloor = false;
        bool exitDoorDrawn = false;
        bool deskDrawn = false;
        bool endsAtMatchLine = false;

        // The renderer shares these in its sheet snapshot. The final entry is
        // the goal or first outside cell, or the actual last reachable cell.
        std::span<const GridCoord> route;
        std::span<const EdgeKind> crossings;
    };

    inline std::string PrintedLevel(int floor)
    {
        if (floor <= 1) return "LEVEL 0";
        if (floor > 10) return "LEVEL B10+";
        return "LEVEL B" + std::to_string(floor - 1);
    }

    namespace detail
    {
        inline int StepDirection(GridCoord a, GridCoord b)
        {
            const auto x = static_cast<int64_t>(b.x) - a.x;
            const auto y = static_cast<int64_t>(b.y) - a.y;
            if (x == 1 && y == 0) return 0;
            if (x == 0 && y == 1) return 1;
            if (x == -1 && y == 0) return 2;
            if (x == 0 && y == -1) return 3;
            return -1;
        }

        // FrontRoomsEgressSheetDraw.WayLine (E/N/W/S in map coordinates).
        inline std::string WayLine(const Print& print)
        {
            if (print.crossings.empty()) return {};
            constexpr std::array<const char*, 4> sides{"AHEAD", "ON YOUR LEFT", "BEHIND YOU", "ON YOUR RIGHT"};
            constexpr std::array<const char*, 4> directions{"GO AHEAD", "GO LEFT", "TURN AROUND", "GO RIGHT"};
            constexpr std::array<const char*, 4> compass{"EAST", "NORTH", "WEST", "SOUTH"};
            const auto goesThroughRoom = [](EdgeKind edge) { return edge == EdgeKind::Door || edge == EdgeKind::Arch; };

            struct Leg { int direction; int rooms; };
            std::vector<Leg> legs;
            for (size_t i = 0; i < print.crossings.size(); ++i)
            {
                const int direction = StepDirection(print.route[i], print.route[i + 1]);
                if (direction < 0) break;
                if (legs.empty() || legs.back().direction != direction) legs.push_back({direction, 0});
                if (goesThroughRoom(print.crossings[i])) ++legs.back().rooms;
            }
            if (legs.empty()) return {};

            const int relative = (legs.front().direction - static_cast<int>(print.wall) + 4) % 4;
            const EdgeKind first = print.crossings.front();
            std::vector<std::string> parts;
            if (first == EdgeKind::Door) parts.push_back(std::string("THROUGH THE DOOR ") + sides[relative]);
            else if (first == EdgeKind::Arch) parts.push_back(std::string("THROUGH THE OPENING ") + sides[relative]);
            else parts.push_back(directions[relative]);
            if (goesThroughRoom(first)) --legs.front().rooms;

            const auto textForLeg = [&](const Leg& leg)
            {
                return "THEN " + std::to_string(leg.rooms) + (leg.rooms == 1 ? " ROOM " : " ROOMS ") + compass[leg.direction];
            };
            Leg pending{-1, 0};
            int lastDirection = -1;
            for (const Leg& leg : legs)
            {
                if (leg.rooms <= 0) continue;
                if (leg.direction == pending.direction)
                {
                    pending.rooms += leg.rooms;
                    continue;
                }
                if (pending.direction >= 0)
                {
                    parts.push_back(textForLeg(pending));
                    lastDirection = pending.direction;
                }
                pending = leg;
            }
            if (pending.direction >= 0 && pending.direction != lastDirection) parts.push_back(textForLeg(pending));
            if (parts.size() > 4)
            {
                parts.resize(4);
                parts.emplace_back("THEN AS SHOWN");
            }

            std::string way = parts.front();
            for (size_t i = 1; i < parts.size(); ++i) way += ", " + parts[i];
            if (print.endsAtMatchLine) return "THE WAY GOES ON: " + way + "; SEE SHEET A-" + std::to_string(print.matchSheet) + '.';
            if (print.goal == Goal::Station) return "SECURITY DESK: " + way + '.';
            return "EXIT: " + way + '.';
        }
    }

    // Exact printable lines after FrontRooms3DGame.DocumentBody strips the
    // four section headings and EXIT's glow prefix. Translate each *whole*
    // returned line through the language table at filing time.
    inline std::optional<std::vector<std::string>> Lines(const Print& print)
    {
        constexpr std::array<const char*, 4> scales{
            "SCALE: 1/8\" = 1'-0\"", "SCALE: 3/32\" = 1'-0\"", "SCALE: 1/16\" = 1'-0\"", "SCALE: 1/32\" = 1'-0\""
        };
        const auto scale = static_cast<size_t>(print.paperScale);
        if (print.floor < 1 || print.sheet < 1 || scale >= scales.size() || static_cast<int>(print.wall) > 3 ||
            print.route.empty() || print.crossings.size() != print.route.size() - 1 ||
            (print.endsAtMatchLine && (print.matchSheet < 1 || print.route.size() < 2)))
            return std::nullopt;

        const std::string level = PrintedLevel(print.floor);
        std::vector<std::string> result;
        result.reserve(17);
        result.emplace_back("EVACUATION PLAN \u00b7 " + level);
        result.emplace_back("YOU ARE HERE");
        if (const auto way = detail::WayLine(print); !way.empty()) result.push_back(way);
        if (print.exitDoorDrawn)
            result.emplace_back(print.exitLocked ? "EXIT (over the stair door, padlocked)" : "EXIT (over the stair door)");
        if (print.deskDrawn) result.emplace_back("SECURITY DESK");
        if (print.endsAtMatchLine) result.emplace_back("MATCH LINE \u2014 SEE SHEET A-" + std::to_string(print.matchSheet));
        if (print.stationFloor)
            result.emplace_back("LEGEND: YOU ARE HERE \u00b7 STAIR (EXIT), ONE FLOOR DOWN \u00b7 SECURITY DESK (KEY) \u00b7 WALL ARROWS, POINT THE WAY OUT");
        else
            result.emplace_back("LEGEND: YOU ARE HERE \u00b7 STAIR (EXIT), ONE FLOOR DOWN \u00b7 WALL ARROWS, POINT THE WAY OUT");
        result.emplace_back(scales[scale]);
        result.emplace_back("THIS FLOOR MAY DIFFER FROM PLAN");
        result.emplace_back("IN CASE OF ALARM");
        result.emplace_back("ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.");
        result.emplace_back("1 WALK, DO NOT RUN.");
        result.emplace_back("2 CLOSE DOORS BEHIND YOU.");
        result.emplace_back("3 IF THE LIGHTS DIM, LEAVE THE AREA.");
        result.emplace_back(print.stationFloor ? "4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK." : "4 EXIT BY STAIR, ONE FLOOR DOWN.");
        result.emplace_back(level + " \u00b7 SHEET A-" + std::to_string(print.sheet) + " \u00b7 PRINTED 11/89");
        return result;
    }
}
