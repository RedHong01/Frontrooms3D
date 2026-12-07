#pragma once

#include "FrontRoomsRunAlarm.hpp"
#include "FrontRoomsLampPerlin.hpp"
#include "FrontRoomsRunStudyLamps.hpp"

namespace frontrooms::migration::run_rooms
{
    struct StripDrive
    {
        float white = 0.f, whiteLens = 0.f, red = 0.f;
    };

    inline float ClampUnit(float value) { return std::clamp(value, 0.f, 1.f); }
    inline float Mix(float a, float b, float t) { return a + (b - a) * ClampUnit(t); }

    inline float PulseAt(float front, float clock)
    {
        constexpr float first = 3.f, period = 2.5f, depth = .35f;
        float after = clock - first - front;
        if (after < 0.f || after >= 12.f * period) return 1.f;
        after -= period * std::floor(after / period);
        if (after < .06f) return Mix(1.f, depth, after / .06f);
        after -= .06f;
        if (after < .10f) return depth;
        after -= .10f;
        return Mix(depth, 1.f, run_study::Smooth(after / .40f));
    }

    inline float RestrikeAt(int cell, float clock, bool reduced)
    {
        if (reduced) return run_study::Smooth((clock - cell * .15f) / .5f);
        const float flick = cell * .025f;
        if (clock >= flick && clock < flick + .08f) return .55f;
        const float after = clock - (.45f + cell * .15f);
        return after < 0.f ? 0.f : Mix(.35f, 1.f, run_study::Smooth(after / .4f));
    }

    inline StripDrive TrippedStrip(const PlainAlarmLayout& layout, int cell, float clock, bool reduced, bool restored)
    {
        const float front = layout.FrontAt(layout.StripZ(cell));
        const float fromDrop = reduced ? clock : clock - front;
        const float drop = reduced ? .5f : .06f;
        const float white = ClampUnit(1.f - fromDrop / drop);
        const float glow = .03f * std::exp(-std::max(0.f, fromDrop - drop) / .5f);
        const float lens = Mix(glow, 1.f, white);
        const float fromRed = clock - (front + .35f);
        const float red = reduced ? ClampUnit(clock / .5f) : fromRed < 0.f ? 0.f :
            Mix(.35f, 1.f, run_study::Smooth(fromRed / .40f)) * (restored ? 1.f : PulseAt(front, clock));
        const float base = cell == 4 ? .78f : 1.f;
        return {base * white, base * lens, red};
    }

    inline std::uint32_t WarningHash(int burst, int salt)
    {
        std::uint32_t hash = std::uint32_t(burst) * 2654435761u ^ std::uint32_t(salt) * 2246822519u;
        hash ^= hash >> 13;
        hash *= 3266489917u;
        hash ^= hash >> 16;
        return hash;
    }

    inline float StripJitter(int cell)
    {
        std::uint32_t hash = std::uint32_t(cell + 1) * 2654435761u;
        hash ^= hash >> 15;
        return ((hash & 0xffff) / 65535.f * 2.f - 1.f) * .04f;
    }

    class PlainStripTimers
    {
    public:
        bool Warn(int stage, bool reduced)
        {
            if (stage <= 0 || burst_ >= 0.f) return false;
            ++count_;
            reduced_ = reduced;
            dips_ = reduced ? 1 : stage == 1 ? (WarningHash(count_, 1) % 2 == 0 ? 2 : 3) : 2;
            for (int i = 0; i < dips_; ++i)
            {
                const float u = (WarningHash(count_, 10 + i) & 0xffff) / 65535.f;
                const float v = (WarningHash(count_, 20 + i) & 0xffff) / 65535.f;
                depths_[i] = i == 0 ? Mix(.55f, .62f, u) : Mix(.65f, .75f, u);
                holds_[i] = Mix(.04f, .08f, v);
            }
            end_ = reduced ? .6f * 2.f + .04f : (dips_ - 1) * .55f + .05f + .08f + .30f + .04f * 2.f + .05f;
            burst_ = 0.f;
            return true;
        }

        void CancelWarning() { burst_ = -1.f; }

        void Advance(float dt, bool armed)
        {
            if (!armed) return;
            dt = std::clamp(dt, 0.f, .1f);
            stutter_ += dt;
            if (burst_ < 0.f) return;
            burst_ += dt;
            if (burst_ >= end_) burst_ = -1.f;
        }

        StripDrive ArmedStrip(int cell, bool reduceFlashing) const
        {
            float base = 1.f;
            if (cell == 4)
            {
                const float t = stutter_ + 3.1f;
                const float wave = .5f + .5f * std::sin(t * 3.7f) * (.68f + .32f * std::sin(t * 1.13f));
                const float dropout = lamps::UnityPerlin(t * .92f, 7.3f) > .77f ? .38f : 1.f;
                base = reduceFlashing ? .78f : .78f * (.86f + .14f * ClampUnit(wave)) * dropout;
            }
            const float drive = base * WarningLevel(burst_ - StripJitter(cell) - .04f);
            return {drive, drive, 0.f};
        }

        float WarningLevel(float at) const
        {
            if (burst_ < 0.f || at < 0.f) return 1.f;
            if (reduced_) return Mix(1.f, .7f, at < .6f ? at / .6f : 2.f - at / .6f);
            float result = 1.f;
            for (int i = 0; i < dips_; ++i)
            {
                const float s = at - i * .55f;
                if (s < 0.f) continue;
                float level;
                if (s < .05f) level = s / .05f;
                else if (s < .05f + holds_[i]) level = 1.f;
                else
                {
                    const float release = s - .05f - holds_[i];
                    if (release >= .30f) continue;
                    level = 1.f - (1.f - std::exp(-release / .09f)) / (1.f - std::exp(-.30f / .09f));
                }
                result = std::min(result, Mix(1.f, depths_[i], level));
            }
            return result;
        }

    private:
        float stutter_ = 0.f, burst_ = -1.f, end_ = 0.f;
        int count_ = 0, dips_ = 0;
        bool reduced_ = false;
        std::array<float, 3> depths_{}, holds_{};
    };

    inline StripDrive RunStrip(const PlainAlarmLayout& layout, const PlainAlarmRig& rig,
        const PlainStripTimers& armed, int cell, bool reduceFlashing)
    {
        if (rig.State() == AlarmRigState::Armed) return armed.ArmedStrip(cell, reduceFlashing);
        const float clock = rig.DisplayTime(layout);
        if (rig.State() != AlarmRigState::Resetting) return TrippedStrip(layout, cell, clock, rig.Reduced(), rig.Restored());
        const float drive = (cell == 4 ? .78f : 1.f) * RestrikeAt(cell, clock, rig.Reduced());
        return {drive, drive, rig.Reduced() ? ClampUnit(1.f - clock / .5f) : 0.f};
    }

    inline constexpr float Ceiling = 2.9f;

    inline AlarmPoint AlarmCardPoint(float openingWidth, int side, bool goal, float length)
    {
        const float absoluteAcross = openingWidth * .5f + .0508f + .10f + .143f;
        return {side * absoluteAcross, 1.524f, goal ? length + .08f : -.08f};
    }

    inline float AlarmDetectorDepth(float head, float length)
    {
        constexpr float inner = .08f, eye = 1.62f, eyePosition = -2.08f;
        const float sight = eyePosition + (Ceiling - .02f - eye) / ((head - eye) / (inner - eyePosition));
        const float maximum = std::max(inner + .3f, std::min(inner + 6.f, length - inner - .6f));
        return std::clamp(std::max(sight + .1f, inner + 1.f), inner + .3f, maximum);
    }

    inline AlarmPoint AlarmDetectorPoint(const PlainAlarmLayout& layout, bool goal)
    {
        const float depth = AlarmDetectorDepth(goal ? 2.10f : 2.20f, layout.Length());
        float z = goal ? layout.Length() - depth : depth;
        const float direction = goal ? -1.f : 1.f;
        for (int i = 0; i < 4; ++i)
        {
            bool moved = false;
            for (int cell = 0; cell < layout.cells; ++cell)
            {
                const float strip = layout.StripZ(cell);
                if (std::abs(z - strip) >= .64f + .15f) continue;
                z = strip + direction * (.64f + .15f);
                moved = true;
            }
            if (!moved) break;
        }
        return {0.f, Ceiling, z};
    }

    inline int AlarmTellPhase(AlarmPoint world)
    {
        const int hash = static_cast<int>(std::floor(world.x * 7.31f + world.z * 3.17f + world.y * 1.13f));
        return ((hash % 3) + 3) % 3;
    }

    inline float AlarmTellLed(float worldClock, int phase, bool reduced)
    {
        if (reduced) return .45f;
        const float shifted = worldClock + phase * 10.f / 3.f;
        const float local = shifted - std::floor(shifted / 10.f) * 10.f;
        return local >= .14f ? 0.f : 1.6f * .5f * (1.f - std::cos(6.283185307179586f * local / .14f));
    }

    inline float RunStripCull(const PlainAlarmLayout& layout, AlarmPoint viewer, float lampZ)
    {
        const float dx = std::max(0.f, std::abs(viewer.x) - (PlainAlarmLayout::halfWidth + .08f));
        const float dz = std::max(0.f, std::max(-.08f - viewer.z, viewer.z - (layout.Length() + .08f)));
        const float box = ClampUnit(1.f - std::sqrt(dx * dx + dz * dz) / 3.f);
        const float travel = viewer.z - lampZ;
        const float spot = ClampUnit((16.f - std::sqrt(viewer.x * viewer.x + travel * travel)) / 3.f);
        return std::max(box, spot);
    }
}
