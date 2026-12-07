#pragma once

#include <array>
#include <cmath>

namespace frontrooms::migration::structures_sp3 {

// The source primitives use Unity X, Y up, Z, in centimetres.
struct Point {
    double x, y, z;
    constexpr Point operator+(Point p) const { return {x+p.x, y+p.y, z+p.z}; }
    constexpr Point operator-(Point p) const { return {x-p.x, y-p.y, z-p.z}; }
    constexpr Point operator*(double s) const { return {x*s, y*s, z*s}; }
};
struct Box { Point min, max; };
struct Flight {
    Point foot, up;
    double width, riser, going;
    int risers;

    constexpr Point RampStart() const { return foot - up * going; }
    constexpr Point RampEnd() const { return foot + up * ((risers - 1) * going) + Point{0, risers * riser, 0}; }
    constexpr Point TreadEdge(int k) const { return foot + up * ((k - 1) * going) + Point{0, k * riser, 0}; }
    constexpr Point TopRiserStart() const { return RampEnd() + up * .1; }
    constexpr Point TopRiserEnd() const { return RampEnd() + up * 2.1; }
};
struct GuardSlope { Point from, to; };
inline constexpr double RampThickness = 30.;

// FrontRoomsStructuresLevel0.BuildDrop. Upper walk starts at z=1200,
// first lower visual riser at z=1650, collision starts a full tread back.
inline constexpr Flight V2MainFlight{{2700,-240,1650},{0,0,-1},600,15,30,16};
inline constexpr Box V2UnderRunBlocker{{2400,-240,1200},{3000,-75,1270}};
inline constexpr Box V2StageLedge{{3000,-240,1200},{3600,0,1210}};
inline constexpr GuardSlope V2StageRail{{3000,0,1192},{3600,0,1192}};
inline constexpr GuardSlope V2FlightCheek{{2992,0,1200},{2992,-225,1620}};
inline constexpr Flight V2EastFlight{{3330,-150,2292},{1,0,0},184,15,30,10};
inline constexpr GuardSlope V2EastCheek{{3300,-150,2198},{3600,0,2198}};

inline Flight PlateFlight(Point edge, Point up, int width, int bottom, int top)
{
    // Positive 15 cm multiples in this authored Plate. This is RoundToInt
    // of the rise divided by the original 0.15 m course.
    const int risers = (top - bottom + 7) / 15;
    Point foot = edge - up * ((risers - 1) * 30.);
    foot.y = bottom;
    return {foot, up, double(width), double(top - bottom) / risers, 30., risers};
}

} // namespace frontrooms::migration::structures_sp3
