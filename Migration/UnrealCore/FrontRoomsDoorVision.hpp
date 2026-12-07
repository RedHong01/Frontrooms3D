#pragma once

#include "FrontRoomsReceptionDoor.hpp"
#include "FrontRoomsRelayAcoustics.hpp"

namespace frontrooms::migration::door_vision
{
    using reception_door::LiteRect;

    // Authored map-hinge liteRects from the Veneer, SteelLouvre and F13 EXIT sidecars.
    constexpr LiteRect Ordinary{27.3f, 52.7f, 114.3f, 190.5f};
    constexpr LiteRect Exit{67.9f, 78.06f, 127.f, 190.5f};
    constexpr LiteRect RunGoal{14.95f, 53.05f, 119.38f, 157.48f};
    constexpr int MaxSightLites = 3;
    constexpr double RayStepCm = 6.;
    constexpr float HearingRefreshSeconds = .1f;

    constexpr float OpeningCost(bool litedLeaf, bool logicallyOpen)
    {
        return litedLeaf && !logicallyOpen ? relay::ShutOpening : 0.f;
    }
}
