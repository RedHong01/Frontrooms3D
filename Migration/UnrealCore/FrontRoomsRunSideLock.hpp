#pragma once

#include "FrontRoomsStationDoorRattle.hpp"
#include <cmath>
#include <limits>

namespace frontrooms::migration::run_rooms
{
    struct SideLockPose
    {
        float outwardMetres = 0.f, leafYaw = 0.f, knobAngle = 0.f;
    };

    inline SideLockPose SideLockAt(float seconds)
    {
        using namespace frontrooms::station_door_rattle;
        const float jolt = std::max(JoltShape((seconds-FirstJolt)/SpringSeconds),
            JoltShape((seconds-SecondJolt)/SpringSeconds));
        const float knob = std::clamp(seconds < .05f ? seconds/.05f :
            seconds < .20f ? 1.f : 1.f-(seconds-.20f)/(.40f-.20f), 0.f, 1.f);
        return {.002f*jolt, -.3f*jolt, 40.f*knob*knob*(3.f-2.f*knob)};
    }

    class SideLockContact
    {
    public:
        bool Try(double now)
        {
            if (now-lastRattle_ < .50) return false;
            lastRattle_ = now;
            return true;
        }

        bool Approach(double now, bool near, bool pressing)
        {
            if (!near)
            {
                if (now-lastNear_ > .50) bumped_ = false;
                return false;
            }
            lastNear_ = now;
            if (!pressing || bumped_) return false;
            bumped_ = true;
            return true;
        }

    private:
        double lastRattle_ = -std::numeric_limits<double>::infinity();
        double lastNear_ = -std::numeric_limits<double>::infinity();
        bool bumped_ = false;
    };
}
