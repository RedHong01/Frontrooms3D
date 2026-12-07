#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::key_pickup {

inline constexpr float TravelToHeld = .25f;
inline constexpr float Arrive = .25f;
inline constexpr float HoldUntil = .75f;
inline constexpr float End = .95f;
inline constexpr float BeatTolerance = 1.e-5f;
inline constexpr double HeldDepthCm = 35.;
inline constexpr double HeldViewportX = .65;
inline constexpr double HeldViewportY = .30;

inline float Travel(float seconds)
{
    const float remaining = 1.f - std::clamp(seconds / TravelToHeld, 0.f, 1.f);
    return 1.f - remaining * remaining;
}

inline float TagAngle(float secondsAfterArrival)
{
    return 25.f * std::exp(-2.5f * secondsAfterArrival)
        * std::sin(6.283185307179586f * 2.2f * secondsAfterArrival);
}

inline constexpr float AimMaxDegrees = 6.f;
inline constexpr float AimConeDegrees = 30.f;
inline constexpr float AimSeconds = .20f;
inline constexpr float LookIdleDegrees = .05f;
inline constexpr float RadiansToDegrees = 57.29577951308232f;

class AimAssist final
{
public:
    void Begin(float metresSquared, float cosine, float pitchDifference, float motion)
    {
        Reset();
        if (motion <= 0.f || metresSquared <= 1.e-6f) return;
        const float angle = RadiansToDegrees * std::acos(std::clamp(cosine, -1.f, 1.f));
        if (angle <= AimConeDegrees)
        {
            degrees_ = std::clamp(pitchDifference, -AimMaxDegrees, AimMaxDegrees) * motion;
            clock_ = 0.f;
        }
    }

    void Reset() { clock_ = -1.f; }

    float Step(float worldSeconds, float lookDegrees)
    {
        if (clock_ < 0.f) return 0.f;
        if (lookDegrees > LookIdleDegrees)
        {
            Reset();
            return 0.f;
        }
        const auto Weight = [](float t)
        {
            const float remaining = 1.f - t / AimSeconds;
            return 1.f - remaining * remaining;
        };
        const float before = Weight(clock_);
        clock_ = std::min(clock_ + std::clamp(worldSeconds, 0.f, .1f), AimSeconds);
        const float change = degrees_ * (Weight(clock_) - before);
        if (clock_ >= AimSeconds) Reset();
        return change;
    }

private:
    float degrees_ = 0.f;
    float clock_ = -1.f;
};

struct Beats
{
    bool announce = false;
    bool handoff = false;
    bool end = false;
};

class Clock final
{
public:
    void Begin() { age_ = 0.f; arrivedAt_ = -1.f; }
    void Reset() { age_ = -1.f; arrivedAt_ = -1.f; }
    bool Active() const { return age_ >= 0.f; }
    bool ShowsMesh() const { return Active() && age_ + BeatTolerance < HoldUntil; }
    float Age() const { return age_; }
    float SwayAge() const { return arrivedAt_ < 0.f ? 0.f : age_ - arrivedAt_; }

    Beats Advance(float worldSeconds)
    {
        if (!Active() || worldSeconds <= 0.f) return {};
        const float before = age_;
        age_ += std::min(worldSeconds, .1f); // FrontRooms3DGame.Update's gameplay dt.
        const bool announce = arrivedAt_ < 0.f && age_ + BeatTolerance >= Arrive;
        if (announce) arrivedAt_ = age_;
        return {announce, before + BeatTolerance < HoldUntil && age_ + BeatTolerance >= HoldUntil,
            age_ + BeatTolerance >= End};
    }

private:
    float age_ = -1.f;
    float arrivedAt_ = -1.f;
};

} // namespace frontrooms::migration::key_pickup
