#pragma once

#include "FrontRoomsStructuresSP3Flight.hpp"

#include <array>
#include <cmath>

namespace frontrooms::migration::structures_sp3::computer {

struct SlopedBox {
    Point center, direction, normal;
    double length, width, thickness;
};

inline constexpr Point RampLow{900, 0, 60}, RampHigh{540, 30, 60};
inline constexpr double RampWidth = 120., RampThickness = 15.;

inline SlopedBox Ramp()
{
    // FrontRoomsStructuresKit.Ramp: the top is the line between low and
    // high, and the collider extends half its thickness below that line.
    const auto delta = RampHigh - RampLow;
    const auto length = std::sqrt(delta.x*delta.x + delta.y*delta.y);
    const Point slope = delta * (1. / length);
    const Point normal{slope.y, -slope.x, 0.};
    return {(RampLow+RampHigh)*.5 - normal*(RampThickness*.5), slope, normal, length, RampWidth, RampThickness};
}

inline constexpr std::array<Box, 2> RaisedDeck{{
    {{300, 0, 120}, {900, 30, 300}},
    {{300, 0, 0}, {540, 30, 120}},
}};
inline constexpr Box Ceiling{{300, 290, 0}, {900, 306, 300}};
inline constexpr std::array<Point, 2> TrofferMounts{{{450,290,180}, {750,290,180}}};

enum class AccessKit { FloorCell, OpenCell, LiftedTile, PerforatedCell, EdgeTrim, Nosing };
struct AccessPiece {
    AccessKit kit;
    Point pose;
    int yaw;
};

inline constexpr const char* Name(AccessKit kit)
{
    switch (kit) {
    case AccessKit::FloorCell: return "Kit_AccessFloor_Cell_3m";
    case AccessKit::OpenCell: return "Kit_AccessFloor_CellOpen_3m";
    case AccessKit::LiftedTile: return "Kit_FloorTileLifted";
    case AccessKit::PerforatedCell: return "Kit_AccessFloor_CellPerf_3m";
    case AccessKit::EdgeTrim: return "Kit_AccessFloor_EdgeTrim_3m";
    case AccessKit::Nosing: return "Kit_AccessFloor_RampNosing_1200";
    }
    return "";
}

inline constexpr std::array<AccessPiece, 10> AccessFloor{{
    {AccessKit::FloorCell, {150,30.56,450}, 0},
    {AccessKit::FloorCell, {150,30.56,750}, 0},
    {AccessKit::FloorCell, {450,30.56,750}, 0},
    {AccessKit::FloorCell, {750,30.56,750}, 0},
    {AccessKit::OpenCell, {150,30.56,150}, 180},
    {AccessKit::LiftedTile, {260,30.66,50}, 200},
    {AccessKit::PerforatedCell, {450,30.56,450}, 180},
    {AccessKit::PerforatedCell, {750,30.56,450}, 180},
    {AccessKit::EdgeTrim, {900,30,750}, 90},
    {AccessKit::Nosing, {540,30,60}, 90},
}};

} // namespace frontrooms::migration::structures_sp3::computer
