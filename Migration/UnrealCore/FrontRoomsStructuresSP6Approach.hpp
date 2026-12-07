#pragma once

#include "FrontRoomsStructuresSP6Dome.hpp"

namespace frontrooms::migration::sp6_approach
{
using namespace sp6_dome;
inline constexpr std::array<Stop,5> Stops{{
    {0, {4.5f, 0.f, 1.5f}, 0.f, -0.f},
    {1, {2.34997559f, 1.20000005f, 13.5f}, 40.6407242f, 16.352005f},
    {2, {1.5f, 1.20000005f, 29.2000122f}, 0.f, 6.44498777f},
    {3, {10.5f, 0.f, 25.4000244f}, 22.3406811f, 12.2249985f},
    {4, {10.5f, -1.79999995f, 40.5f}, 156.037521f, 0.465390414f},
}};
struct Waypoint { const char* name; Vec3 foot; };
inline constexpr std::array<Waypoint,14> DryPath{{
    {"Arrival", {4.5f, 0.f, 1.5f}},
    {"TallArch", {4.5f, 0.f, 6.95f}},
    {"BeachWestLip", {1.5f, 0.f, 6.95f}},
    {"Terrace", {1.5f, 1.2f, 10.4f}},
    {"NorthArch", {1.5f, 1.2f, 21.4f}},
    {"Bridge", {1.5f, 1.2f, 23.5f}},
    {"Island", {1.5f, 1.2f, 26.4f}},
    {"IslandLowerDeck", {6.25f, 0.f, 26.4f}},
    {"WeirUpper", {10.5f, 0.f, 26.4f}},
    {"WeirFirst", {10.5f, -0.6f, 28.6f}},
    {"WeirSecond", {10.5f, -1.2f, 34.55f}},
    {"WeirThird", {10.5f, -1.8f, 37.5f}},
    {"WeirTurn", {10.5f, -1.8f, 40.5f}},
    {"DomeJoin", {8.4f, -1.8f, 40.5f}},
}};
}
