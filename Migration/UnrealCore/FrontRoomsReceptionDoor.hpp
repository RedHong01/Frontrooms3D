#pragma once

#include "FrontRoomsMapData.hpp"

namespace frontrooms::migration::reception_door {

inline constexpr float RegularTopCm = 210.f;
inline constexpr float TallTopCm = 243.8f;
inline constexpr float MinTallCeilingCm = 268.3f;
inline constexpr float LeafGapCm = 2.f;
inline constexpr float SightInsetCm = 1.f;
inline constexpr float PlugCollarCm = .7f;
inline constexpr float DeadboltTravelCm = 2.5f;
inline constexpr float LatchTravelCm = 1.9f;

enum class Face { None, S, P };

struct LiteRect
{
    float left, right, bottom, top;
    constexpr bool PassesPlayerSight(double along, double up) const
    {
        return along >= left + SightInsetCm && along <= right - SightInsetCm
            && up >= bottom + SightInsetCm && up <= top - SightInsetCm;
    }
};

constexpr float OpeningTopCm(float ceilingA, float ceilingB)
{
    return ceilingA >= MinTallCeilingCm && ceilingB >= MinTallCeilingCm ? TallTopCm : RegularTopCm;
}

constexpr bool IsTall(float openingTop)
{
    return openingTop > TallTopCm - .5f && openingTop < TallTopCm + .5f;
}

constexpr Face StationFace(GridCoord canonicalA, bool north, bool reverseHinge, GridCoord inside)
{
    if (north)
        return (inside.y > canonicalA.y) == reverseHinge ? Face::S : Face::P;
    return (inside.x > canonicalA.x) != reverseHinge ? Face::S : Face::P;
}

constexpr bool DressedHandP(Face stationFace)
{
    return stationFace == Face::S;
}

constexpr bool BreakHandP(Face stationFace, float burstDirection)
{
    return DressedHandP(stationFace) != (burstDirection < 0.f);
}

constexpr LiteRect GlassRect(float openingTop)
{
    return IsTall(openingTop) ? LiteRect{42.38f, 57.62f, 130.79f, 217.15f}
        : LiteRect{42.38f, 57.62f, 114.64f, 201.f};
}

// FrontRoomsDoorShot.PlugDegrees, DriveHardware and the cancel tail.
inline constexpr float TurnStart = .68f;
inline constexpr float TurnEnd = .90f;
inline constexpr float CommitAt = .86f;
inline constexpr float BoltJolt = .08f;
inline constexpr float CancelTail = .15f;

constexpr float Clamp01(float value)
{
    return value <= 0.f ? 0.f : value >= 1.f ? 1.f : value;
}

constexpr float Smooth(float progress)
{
    const float u = Clamp01(progress);
    return -2.f * u * u * u + 3.f * u * u;
}

constexpr float PlugDegrees(float time)
{
    if (time <= TurnStart) return 0.f;
    if (time >= TurnEnd) return 90.f * (1.f - Smooth((time - TurnEnd) / .10f));
    const float s = (time - TurnStart) / (TurnEnd - TurnStart);
    constexpr float FirstTravel = .35f;
    if (s < FirstTravel)
    {
        const float r = s / FirstTravel;
        return 10.f * r * r;
    }
    const float e = (s - FirstTravel) / (1.f - FirstTravel);
    return 10.f + 80.f * (1.f - (1.f - e) * (1.f - e));
}

constexpr float BoltDraw(float time)
{
    return Clamp01((time - CommitAt) / BoltJolt);
}

}
