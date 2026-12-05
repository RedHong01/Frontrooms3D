#pragma once

#include "FrontRoomsPhoneTouch.hpp"

#include <limits>
#include <numbers>
#include <optional>

namespace frontrooms::migration::touchWorldTap
{
    using phoneTouch::Point;

    enum class Surface { Self, Solid, KeyTrigger, OtherTrigger };

    struct RayHit
    {
        Surface surface = Surface::Self;
        float distance = 0.f;
    };

    // FrontRooms3DGame.AimCast ignores triggers and the asking player's colliders.
    inline std::optional<std::size_t> NearestSolid(std::span<const RayHit> hits)
    {
        std::optional<std::size_t> choice;
        float distance = std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < hits.size(); ++i)
        {
            if (hits[i].surface == Surface::Solid && hits[i].distance < distance)
            {
                choice = i;
                distance = hits[i].distance;
            }
        }
        return choice;
    }

    // FrontRoomsMapWorld.KeyOnRay chooses the nearest key trigger strictly in front of any solid.
    inline std::optional<std::size_t> VisibleKey(std::span<const RayHit> hits)
    {
        std::optional<std::size_t> choice;
        float keyDistance = std::numeric_limits<float>::max();
        float solidDistance = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < hits.size(); ++i)
        {
            if (hits[i].surface == Surface::Solid) solidDistance = std::min(solidDistance, hits[i].distance);
            else if (hits[i].surface == Surface::KeyTrigger && hits[i].distance < keyDistance)
            {
                choice = i;
                keyDistance = hits[i].distance;
            }
        }
        return keyDistance < solidDistance ? choice : std::nullopt;
    }

    // The viewport and results use bottom-left normalized coordinates. Keep edge samples unclamped.
    inline std::array<Point, 16> NearbyKeySamples(Point viewport, Point screenPoints)
    {
        const float width = std::max(1.f, screenPoints.x);
        const float height = std::max(1.f, screenPoints.y);
        std::array<Point, 16> result;
        for (int ring = 1; ring <= 2; ++ring)
        {
            const float radius = 22.f * static_cast<float>(ring) * .5f;
            for (int k = 0; k < 8; ++k)
            {
                const float angle = static_cast<float>(k) * std::numbers::pi_v<float> * .25f;
                result[static_cast<std::size_t>((ring - 1) * 8 + k)] = {
                    viewport.x + std::cos(angle) * radius / width,
                    viewport.y + std::sin(angle) * radius / height};
            }
        }
        return result;
    }

    enum class Action { None, Inspect, InspectBlocked, Key, Use, TryNearbyKey, BrokenDoor };

    struct CentreHit
    {
        bool inspect = false, canPressInspect = false, key = false, hasUseDescription = false, hold = false;
    };

    inline Action DirectAction(CentreHit hit)
    {
        if (hit.inspect) return hit.canPressInspect ? Action::Inspect : Action::InspectBlocked;
        if (hit.key) return Action::Key;
        if (hit.hasUseDescription && !hit.hold) return Action::Use;
        return Action::TryNearbyKey;
    }

    inline Action AfterNearbySearch(bool foundVisibleKey, bool brokenDoor)
    {
        if (foundVisibleKey) return Action::Key;
        return brokenDoor ? Action::BrokenDoor : Action::None;
    }
}
