#pragma once

#include "FrontRoomsSP1Slide.hpp"

#include <array>

namespace frontrooms::migration::sp1_guard_stations {

using sp1_slide::Vec3;
struct Prop { const char* kit; Vec3 position; float yaw; bool shadow, useScreenStill; };
struct Body { Vec3 centre, size; };
enum class TodayFinish { Steel, Tile, Beige, Screen, Board };
struct TodayProp { const char* name; Vec3 centre,size; TodayFinish finish; };

// Fixed source mounts from BuildHall, BuildUpper and the NEW pool finish at 2472238a.
// The dispatcher replaces the CRT and visible shelf. The original shelf box remains physical.
inline constexpr int UpperPropCount=3;
inline constexpr std::array<Prop,5> Props{{
    {"Kit_GuardStool", {-5.f, 9.f, 5.f}, 200.f, true, false},
    {"Kit_DispatcherPost", {-2.5f, 9.f, 5.92f}, 180.f, true, true},
    {"Kit_RulesBoard", {0.2f, 9.9f, 5.92f}, 180.f, true, false},
    {"Kit_RingBuoy", {4.6f, 0.84f, 10.3f}, -90.f, true, false},
    {"Kit_CCTVCamera", {10.35f, 2.6f, 15.f}, -90.f, true, false},
}};

inline constexpr std::array<Body,2> UpperBodies{{
    {{-5.f, 9.33f, 5.f}, {0.38f, 0.66f, 0.38f}},
    {{-2.5f, 9.99f, 5.71f}, {1.1999999f, 0.07999992f, 0.42000008f}},
}};

// BuildUpper's TODAY source uses opaque primitive bodies and the original CRT still.
inline constexpr std::array<TodayProp,5> TodayUpper{{
    {"SP1TodayStool",{-5.f,9.33f,5.f},{0.38f,0.66f,0.38f},TodayFinish::Steel},
    {"SP1TodayShelf",{-2.5f,9.99f,5.71f},{1.1999999f,0.07999992f,0.42000008f},TodayFinish::Tile},
    {"SP1TodayMonitor",{-2.5f,10.22f,5.71f},{0.42f,0.38f,0.4f},TodayFinish::Beige},
    {"SP1TodayScreen",{-2.5f,10.23f,5.505f},{0.32f,0.26f,0.01f},TodayFinish::Screen},
    {"SP1TodayRulesBoard",{0.2f,10.5f,5.905f},{0.9f,1.2f,0.03f},TodayFinish::Board},
}};

inline constexpr Vec3 RelayFeet{0.f, 0.f, 6.f};
inline constexpr Vec3 RelayFacingPoint{-9.f, 0.f, 13.5f};

} // namespace frontrooms::migration::sp1_guard_stations
