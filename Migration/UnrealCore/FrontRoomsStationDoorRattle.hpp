#pragma once

#include <algorithm>

namespace frontrooms::station_door_rattle
{
    struct LeafMotion
    {
        float outwardMetres = 0.f;
        float yawDegrees = 0.f;
    };

    inline constexpr float FirstJolt = .05f;
    inline constexpr float SecondJolt = .16f;
    inline constexpr float SpringSeconds = .06f;
    inline constexpr float ReturnSeconds = .40f;

    inline float JoltShape(float s)
    {
        if (s <= 0.f || s >= 1.f) return 0.f;
        if (s < .2f) return s / .2f;
        const float back = 1.f - (s - .2f) / .8f;
        return back * back;
    }

    class Timeline
    {
    public:
        bool IsActive() const { return elapsed >= 0.f; }
        void Restart() { elapsed = 0.f; }

        LeafMotion Tick(float seconds, float latchSign)
        {
            if (!IsActive()) return {};
            elapsed += seconds;
            if (elapsed >= ReturnSeconds)
            {
                elapsed = -1.f;
                return {};
            }
            const float k = std::max(JoltShape((elapsed - FirstJolt) / SpringSeconds),
                JoltShape((elapsed - SecondJolt) / SpringSeconds));
            return {.002f * k, -latchSign * .3f * k};
        }

    private:
        float elapsed = -1.f;
    };
}

