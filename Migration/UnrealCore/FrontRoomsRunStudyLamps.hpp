#pragma once

#include <algorithm>

namespace frontrooms::migration::run_study
{
    struct StripLevels
    {
        float white = 0.f, red = 0.f;
    };

    inline float Smooth(float value)
    {
        value = std::clamp(value, 0.f, 1.f);
        return value * value * (3.f - 2.f * value);
    }

    // Scene 4 SP7's B look. There is no pulse before the end has seated.
    inline StripLevels LookB(int cell, int revealed, float clock, float strike, float finalSeat)
    {
        if (cell >= revealed) return {};
        if (clock < 0.f) return {1.f, 0.f};

        const float front = .15f * cell;
        const float redStart = .35f + front;
        StripLevels levels;
        if (cell >= 9)
        {
            if (strike >= 0.f) levels.red = Smooth((clock - std::max(redStart, strike)) / .40f);
        }
        else
        {
            levels.white = std::clamp(1.f - (clock - front) / .06f, 0.f, 1.f);
            if (clock >= redStart) levels.red = .35f + .65f * Smooth((clock - redStart) / .40f);
        }

        if (levels.red == 0.f || finalSeat < 0.f) return levels;
        const float first = std::max(3.f, finalSeat + 1.f);
        for (int pulse = 0; pulse < 12; ++pulse)
        {
            const float elapsed = clock - (first + 2.5f * pulse + front);
            if (elapsed < 0.f) break;
            if (elapsed < .06f) levels.red *= 1.f - .65f * (elapsed / .06f);
            else if (elapsed < .16f) levels.red *= .35f;
            else if (elapsed < .56f) levels.red *= .35f + .65f * Smooth((elapsed - .16f) / .40f);
        }
        return levels;
    }
}
