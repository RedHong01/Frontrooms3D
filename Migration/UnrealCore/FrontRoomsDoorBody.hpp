#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

namespace frontrooms::migration::door_body
{
    inline constexpr float Reach = .355f, Leaf = 1.f - .02f * .5f, HalfThickness = .05f * .5f;
    inline constexpr float ToDegrees = 57.29577951308232f;
    inline constexpr float PassableDegrees = 70.f;
    inline constexpr float MoveScale = .8f, FirstFollowAngle = 3.f, MaxStepDegrees = 40.f;
    inline constexpr float RelayClearance = .31f;
    inline constexpr float FollowSlack = .05f, FollowCone = .17f, RestOpenCone = .34f;

    inline float OpeningClearanceAngle(float angle, float x, float y)
    {
        const float radius = std::sqrt(x * x + y * y);
        if (radius <= Reach || x < .15f || x > Leaf + .3f) return -1.f;
        const float bearing = std::atan2(y, x) * ToDegrees;
        const float clearance = std::asin(std::min(1.f, Reach / radius)) * ToDegrees;
        if (bearing + clearance <= angle || bearing - clearance > angle) return -1.f;
        return std::clamp(bearing + clearance, FirstFollowAngle, 95.f);
    }

    inline float ContactHalfAngle(float radius, float touch)
    {
        if (radius <= Leaf) return std::asin(touch / radius) * ToDegrees;
        return std::acos(std::clamp((Leaf * Leaf + radius * radius - touch * touch) /
            (2.f * Leaf * radius), -1.f, 1.f)) * ToDegrees;
    }

    inline float ClosingClearanceAngle(float angle, float x, float y)
    {
        const float radius = std::sqrt(x * x + y * y);
        if (radius <= Reach || radius >= Leaf + Reach) return angle;
        const float bearing = std::atan2(y, x) * ToDegrees;
        if (bearing <= angle) return angle;
        return std::clamp(bearing - ContactHalfAngle(radius, Reach), 0.f, angle);
    }

    inline float LimitByBody(float angle, float target, float x, float y, float bodyClearance)
    {
        const float radius = std::sqrt(x * x + y * y);
        const float touch = bodyClearance + HalfThickness;
        if (radius >= Leaf + touch || radius <= touch) return target;
        const float bearing = std::atan2(y, x) * ToDegrees;
        const float half = ContactHalfAngle(radius, touch);
        if (target > angle)
        {
            if (angle < bearing - half) return std::min(target, bearing - half);
            return angle <= bearing + half && bearing >= angle ? angle : target;
        }
        if (angle > bearing + half) return std::max(target, bearing + half);
        return angle >= bearing - half && bearing <= angle ? angle : target;
    }

    constexpr bool CanPassBuiltDoor(float angle) { return angle >= PassableDegrees; }
    struct PlanPoint { float x, y; };
    struct SqueezeLeaf
    {
        float angle;
        float requiredAngle = -1.f;
        bool floorActive = false;
        bool latched = false;
        bool logicalOpen = false;
    };

    // The caller supplies the player's next point after applying MoveScale,
    // in the hinge's signed plane. This advances the leaf before the body moves.
    inline SqueezeLeaf AdvanceSqueeze(bool closing, float angle, PlanPoint next, float maxStep,
        std::optional<PlanPoint> relay)
    {
        constexpr float ShutLatchDegrees = 3.f;
        SqueezeLeaf pose{angle};
        float target = closing ? ClosingClearanceAngle(angle, next.x, next.y) :
            OpeningClearanceAngle(angle, next.x, next.y);
        if (!closing && maxStep > 0.f && target > angle)
        {
            pose.requiredAngle = target;
            pose.floorActive = true;
            if (relay) target = LimitByBody(angle, target, relay->x, relay->y, RelayClearance);
            if (target > angle) pose.angle = std::min(target, angle + maxStep);
        }
        else if (closing && target < angle)
        {
            if (relay) target = LimitByBody(angle, target, relay->x, relay->y, RelayClearance);
            if (target < angle)
            {
                pose.angle = std::max(target, angle - maxStep);
                if (pose.angle <= ShutLatchDegrees)
                {
                    pose.angle = 0.f;
                    pose.latched = true;
                }
            }
        }
        pose.logicalOpen = CanPassBuiltDoor(pose.angle);
        return pose;
    }

    struct Contact
    {
        float distance;
        bool closing;
        bool through;
    };

    // The Slow side of SolveBodyContact. A push on the back of the fully
    // open leaf is the original separate touch-close act, not a squeeze.
    inline std::optional<Contact> FindSqueezeContact(float angle, PlanPoint feet, PlanPoint next,
        bool following, bool closingFollow, bool openAtRest, bool canPushShut)
    {
        constexpr float ToRadians = .017453292519943295f;
        const PlanPoint axis{std::cos(angle * ToRadians), std::sin(angle * ToRadians)};
        const auto dot = [](PlanPoint a, PlanPoint b) { return a.x * b.x + a.y * b.y; };
        const auto length = [&](PlanPoint a) { return std::sqrt(dot(a, a)); };
        const auto leafOffset = [&](PlanPoint point, float along)
        {
            const float projected = std::clamp(along, 0.f, Leaf);
            return PlanPoint{point.x - axis.x * projected, point.y - axis.y * projected};
        };
        const float along = dot(next, axis);
        const float distance = length(leafOffset(next, along));
        if (distance > Reach + (following ? FollowSlack : 0.f) || along < .15f ||
            along > Leaf + (openAtRest ? Reach : 0.f) || (openAtRest && !canPushShut)) return {};

        const PlanPoint move{next.x - feet.x, next.y - feet.y};
        const float travel = length(move);
        if (travel <= .0001f) return {};
        const bool front = angle > .5f && std::atan2(feet.y, feet.x) * ToDegrees > angle;
        if (!front && (openAtRest || (following && closingFollow))) return {};
        const bool through = front && !canPushShut;
        if (through)
        {
            if (std::abs(move.y) / travel < .5f || feet.y * move.y >= 0.f) return {};
            const float crossing = feet.x - feet.y * move.x / move.y;
            if (crossing < .15f || crossing > Leaf) return {};
        }

        const PlanPoint normal{-axis.y, axis.x};
        PlanPoint toward = openAtRest ? leafOffset(feet, dot(feet, axis)) : normal;
        if (openAtRest || dot(feet, normal) >= 0.f) toward = {-toward.x, -toward.y};
        const float towardLength = length(toward);
        const float cone = following ? FollowCone : openAtRest ? RestOpenCone : .5f;
        if (towardLength <= .0001f || dot(move, toward) < cone * travel * towardLength) return {};
        return Contact{distance, front && !through, through};
    }

    inline bool RelayHoldsSqueeze(bool closing, const SqueezeLeaf& pose, PlanPoint fullNext,
        std::optional<PlanPoint> relay)
    {
        if (!relay || pose.latched) return false;
        if (closing)
        {
            const float clearance = ClosingClearanceAngle(pose.angle, fullNext.x, fullNext.y);
            return clearance < pose.angle - .01f &&
                LimitByBody(pose.angle, clearance, relay->x, relay->y, RelayClearance) > clearance + .01f;
        }
        return pose.floorActive && pose.requiredAngle > pose.angle + .01f &&
            LimitByBody(pose.angle, pose.requiredAngle, relay->x, relay->y, RelayClearance) + .01f < pose.requiredAngle;
    }
}
