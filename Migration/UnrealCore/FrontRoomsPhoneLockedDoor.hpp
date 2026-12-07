#pragma once

#include "FrontRoomsMapData.hpp"
#include <cmath>

namespace frontrooms::migration::phone_lock {

inline constexpr float RangeMetres = 3.f;

inline GridCoord Cell(float east, float north)
{
    constexpr float tile = MapConstants::CellSizeMeters;
    return {static_cast<int>(std::floor(east / tile)), static_cast<int>(std::floor(north / tile))};
}

// The lock may be flush with the boundary or on a registered leaf's face.
// Choose its nearest cell axis and step one quarter of a cell toward the player.
inline GridCoord PlayerSide(float east, float north, float playerEast, float playerNorth)
{
    const auto cell = Cell(east, north);
    constexpr float tile = MapConstants::CellSizeMeters;
    const float dx = east - (cell.x + .5f) * tile;
    const float dz = north - (cell.y + .5f) * tile;
    constexpr float step = tile * .25f;
    if (std::abs(dx) >= std::abs(dz)) east += playerEast >= east ? step : -step;
    else north += playerNorth >= north ? step : -step;
    return Cell(east, north);
}

} // namespace frontrooms::migration::phone_lock
