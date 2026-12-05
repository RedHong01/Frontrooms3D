#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::placard
{
    inline constexpr float Peak = .158f;
    inline constexpr std::array<float, 3> Tint{.5705f, .8900f, .2957f};
    inline constexpr float WriteEpsilon = 1.f / 1024.f;

    inline float WallLight(float own, const std::array<float, 4>& neighbors)
    {
        float spill = 0.f;
        for (float level : neighbors) spill += std::max(level, 0.f);
        return std::min(1.f, std::max(own, 0.f) + .2f * spill);
    }

    inline float Gate(float level)
    {
        const float t = std::clamp((level - .55f) / (.15f - .55f), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }

    inline float LowPass(float current, float target, float dt, float tau)
    {
        return current + (target - current) * (1.f - std::exp(-dt / tau));
    }

    struct Phosphor
    {
        bool primed = false;
        float charge = 0.f, shown = 0.f, smoothed = 0.f, normal = 0.f;
        float envelope = 0.f, calmRead = 0.f, held = 0.f, holdLeft = 0.f;

        float Tick(float own, const std::array<float, 4>& neighbors, ModuleLamp mode, bool calm, float dt)
        {
            const float level = std::max(own, 0.f);
            const float wall = WallLight(level, neighbors);
            const bool stutter = mode == ModuleLamp::Stutter;
            if (!primed)
            {
                switch (mode)
                {
                    case ModuleLamp::Failing: charge = .75f; break;
                    case ModuleLamp::Dim: charge = .5f; break;
                    case ModuleLamp::Dead: charge = wall; break;
                    case ModuleLamp::Off: charge = 0.f; break;
                    default: charge = 1.f;
                }
                smoothed = normal = level;
                envelope = calmRead = stutter ? 0.f : charge * Gate(level);
                primed = true;
            }
            if (dt <= 0.f) return shown;

            smoothed = LowPass(smoothed, level, dt, calm ? 1.f : .35f);
            normal = LowPass(normal, level, dt, .35f);
            charge = wall > charge ? LowPass(charge, wall, dt, 2.f) : charge / (1.f + charge * dt / 8.f);
            const float normalTarget = stutter ? 0.f : charge * Gate(normal);
            envelope = normalTarget > envelope ? normalTarget : LowPass(envelope, normalTarget, dt, 3.f);
            calmRead = LowPass(calmRead, envelope, dt, 8.f);
            const float target = stutter ? 0.f : calm && mode == ModuleLamp::Failing ? calmRead : charge * Gate(smoothed);
            if (target >= held || stutter)
            {
                held = target;
                holdLeft = calm ? 1.5f : .6f;
            }
            else if ((holdLeft -= dt) <= 0.f)
                held = target;
            const float step = (calm ? .5f : 2.f) * dt;
            shown += std::clamp(held - shown, -step, step);
            return shown;
        }
    };
}
