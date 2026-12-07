#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace frontrooms::migration::relay
{
class InspectThreat
{
public:
    static constexpr float ChaseFadeSeconds = 3.f;
    static constexpr float BlowAudibleMetres = 36.f;
    static constexpr float BreakAudibleMetres = 40.f;
    static constexpr float StepExitMetres = 24.f;

    void Clear()
    {
        *this = InspectThreat{};
    }

    void EndChase(float clock)
    {
        chaseEndedAt_ = clock;
    }

    void HearBlow(float clock, float metres)
    {
        if (metres <= BlowAudibleMetres) blowHeardAt_ = clock;
    }

    void HearBreak(float clock, float metres)
    {
        if (metres <= BreakAudibleMetres) breakHeardAt_ = clock;
    }

    static bool StepsAudible(bool referenceSight, bool safeDoor, float pathMetres, float straightMetres, int warningStage)
    {
        const float metres = std::isinf(pathMetres) ? straightMetres : pathMetres;
        return referenceSight || safeDoor || (warningStage >= 2 && metres < StepExitMetres);
    }

    void UpdateSpotting(bool lockedOn, bool spotting, bool stepsAudible, bool moving)
    {
        if (lockedOn)
        {
            spotHeld_ = false;
        }
        else if (spotting && stepsAudible)
        {
            spotHeld_ = true;
            spotStill_ = false;
        }
        else if (spotHeld_)
        {
            if (!stepsAudible) spotHeld_ = false;
            else if (!moving) spotStill_ = true;
            else if (spotStill_) spotHeld_ = false;
        }
    }

    bool Blocks(bool released, bool chasing, bool lockedOn, float clock, float breakSeconds,
        int blowCount, bool onScreen) const
    {
        const float blowGap = std::max(.5f, breakSeconds - .1f - .5f * static_cast<float>(blowCount - 1)) + 1.f;
        return released && (chasing || lockedOn || clock - chaseEndedAt_ < ChaseFadeSeconds ||
            (clock - blowHeardAt_ < blowGap && breakHeardAt_ < blowHeardAt_) || spotHeld_ || onScreen);
    }

private:
    static constexpr float Never = -std::numeric_limits<float>::infinity();
    float chaseEndedAt_ = Never;
    float blowHeardAt_ = Never;
    float breakHeardAt_ = Never;
    bool spotHeld_ = false;
    bool spotStill_ = false;
};
}
