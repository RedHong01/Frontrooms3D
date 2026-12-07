#pragma once

namespace frontrooms::migration::locked_body
{
inline constexpr double ApproachSeconds = .50;
inline constexpr float RattleDuration = .50f;
inline constexpr float FirstJolt = .05f;
inline constexpr float SecondJolt = .16f;
inline constexpr float JoltSpring = .06f;
inline constexpr float RattleEnd = SecondJolt + JoltSpring;

class Approach
{
public:
    bool HasBumped() const { return bumped; }

    void Refresh(double clock, bool near)
    {
        if (near) nearAt = clock;
        if (clock - nearAt > ApproachSeconds) bumped = false;
    }

    bool Bump(double clock, bool mayRattle)
    {
        const bool rattle = mayRattle && !bumped;
        bumped = true;
        nearAt = clock;
        return rattle;
    }

private:
    double nearAt = 0.;
    bool bumped = false;
};

inline float RattleShape(float age)
{
    const float sinceJolt = age - (age >= SecondJolt ? SecondJolt : FirstJolt);
    const float spring = sinceJolt / JoltSpring;
    if (spring <= 0.f || spring >= 1.f) return 0.f;
    if (spring < .2f) return spring / .2f;
    const float back = 1.f - (spring - .2f) / .8f;
    return back * back;
}
}
