#pragma once

#include "FrontRoomsRoomMarkerPlan.hpp"
#include <optional>

namespace frontrooms::migration::roomMarkers {

// Unity's KeepOff reacts only to the newest pile. Any re-plan considers all piles seen so far.
inline std::optional<Choice> RelocateForPile(SpaceKind kind, std::span<const CellFacts> facts,
    GridCoord chunkOrigin, std::int32_t seed, GridCoord id, const Choice& previous,
    std::span<const Rect> renovations, std::span<const Disc> discs, std::span<const Rect> structures) {
    if (!previous.found || discs.empty()) return std::nullopt;
    const auto disc = discs.back();
    const bool alongZ = std::abs(std::remainder(previous.yaw - 90.f, 360.f)) < 45.f ||
                        std::abs(std::remainder(previous.yaw - 270.f, 360.f)) < 45.f;
    const float hx = alongZ ? detail::PlateHalfShort : detail::PlateHalfLong;
    const float hz = alongZ ? detail::PlateHalfLong : detail::PlateHalfShort;
    if (detail::DiscGap(previous.local.x, previous.local.z, hx, hz, disc) >= disc.radius + detail::PileClearance)
        return std::nullopt;

    const Choice next = Plan(kind, facts, chunkOrigin, seed, id, renovations, discs, structures);
    if (!next.found || (next.cell == previous.cell && next.tile == previous.tile && next.yaw == previous.yaw))
        return std::nullopt;
    return next;
}

} // namespace frontrooms::migration::roomMarkers
