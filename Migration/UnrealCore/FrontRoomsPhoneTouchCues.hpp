#pragma once

#include "FrontRoomsTouchHud.hpp"

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::phone_touch_cues
{
    using touchHud::Curve;
    using touchHud::Ease;
    using touchHud::Mix;
    using touchHud::Tween;
    using touchHud::Unit;

    inline constexpr float GrooveInset = 6.5f;
    inline constexpr float ChevronInset = 15.5f;
    inline constexpr float WordInset = 23.5f;
    inline constexpr float BirthSeconds = .40f;
    inline constexpr float ReducedMarkIn = .15f;
    inline constexpr float WordSeconds = 4.f;
    inline constexpr float TapWordSeconds = 2.f;
    inline constexpr float NudgeSeconds = .30f;
    inline constexpr float NudgePoints = 4.f;
    inline constexpr float AsideWait = .30f;
    inline constexpr float AsideRetireSeconds = 60.f;
    inline constexpr float CueIn = .14f;
    inline constexpr float CueOut = .10f;

    enum class Stroke { ReturnFromBand, SetAside };

    struct Flags
    {
        bool edge = false;
        bool aside = false;
        constexpr bool operator==(const Flags&) const = default;
    };

    // Persist Flags only. The partial return count and dwell are for this launch.
    class Learning
    {
    public:
        explicit constexpr Learning(Flags flags = {}) : LearnedFlags(flags) {}

        constexpr Flags Learned() const { return LearnedFlags; }

        constexpr bool HasUnlearned(bool cuesBuilt = true) const
        {
            return cuesBuilt && (!LearnedFlags.edge || !LearnedFlags.aside);
        }

        constexpr void SetEnabled(bool enabled)
        {
            LearnedFlags = {!enabled, !enabled};
            if (enabled)
            {
                BandReturns = 0;
                AsideShownSeconds = 0.f;
            }
        }

        // The gesture host calls this only after an actual committed stroke.
        constexpr void CommitStroke(Stroke stroke)
        {
            if (stroke == Stroke::SetAside) LearnedFlags.aside = true;
            else if (!LearnedFlags.edge && ++BandReturns >= 2) LearnedFlags.edge = true;
        }

    private:
        friend class State;

        constexpr void AddAsideDwell(float delta)
        {
            if (LearnedFlags.aside) return;
            AsideShownSeconds += std::max(0.f, delta);
            if (AsideShownSeconds >= AsideRetireSeconds) LearnedFlags.aside = true;
        }

        Flags LearnedFlags;
        int BandReturns = 0;
        float AsideShownSeconds = 0.f;
    };

    struct Glass
    {
        float centreY = 0.f;
        float height = 0.f;
    };

    struct Frame
    {
        float now = 0.f;
        float delta = 0.f;
        float opacity = 1.f;
        bool playing = false;
        bool touch = false;
        bool cuesBuilt = true;
        bool phoneByTap = false;
        bool bandLive = false;
        bool bandTouched = false;
        bool bringBackDriving = false;
        bool phoneUp = false;
        bool phoneLive = false;
        bool validBounds = false;
        bool phoneMoving = false;
        bool asideDriving = false;
        bool reduced = false;
    };

    struct BirthLine
    {
        bool active = false;
        float sourceCentreY = 0.f;
        float sourceHeight = 0.f;
        float progress = 0.f;
        float towardGroove = 0.f; // The painter uses this for position and ACCENT-to-PAPER color.
        float width = 0.f;
        float height = 0.f;
        float alpha = 0.f;
    };

    struct EdgeChrome
    {
        bool hit = false;
        bool active = false;
        float alpha = 0.f;
        float wordAlpha = 0.f;
        float grooveInset = GrooveInset;
        float bandLight = 0.f;
        float slotHeight = 44.f;
        float coreHeight = 36.f;
        float slotAlpha = 0.f;
        float coreAlpha = 0.f;
        float chevronAlpha = 0.f;
        BirthLine birth;
    };

    struct AsideChrome
    {
        bool hit = false;
        bool active = false;
        float alpha = 0.f;
        float offsetY = 0.f; // Local bottom-up points relative to the measured plastic centre.
    };

    struct Chrome
    {
        EdgeChrome edge;
        AsideChrome aside;
    };

    // Presentation state is per run, independent of the learned preferences.
    class State
    {
    public:
        void PlanStoredOrRaised(float now)
        {
            if (MarkCame) return;
            MarkCame = true;
            WordUntil = now + WordSeconds;
        }

        void Lowered(float now, Glass oldGlass)
        {
            MarkCame = true;
            BirthAt = now;
            WordUntil = now + WordSeconds;
            BornGlass = oldGlass;
        }

        // This is the feedback path for a tap that did not activate PHONE BY TAP.
        void TeachingMarkTapped() { TapPending = true; }

        Chrome Step(const Frame& input, Learning& learning)
        {
            return {StepEdge(input, learning.Learned()), StepAside(input, learning)};
        }

    private:
        static float Duration(float seconds, bool reduced)
        {
            return reduced ? std::min(seconds, .12f) * .9f : seconds;
        }

        EdgeChrome StepEdge(const Frame& input, Flags flags)
        {
            const float now = input.now;
            const bool teaching = input.cuesBuilt && !flags.edge && MarkCame;
            EdgeChrome out;
            out.hit = input.playing && input.touch && input.bandLive && (teaching || input.phoneByTap);
            MarkShown.Retarget(now, out.hit ? 1.f : 0.f,
                Duration(out.hit ? (input.reduced ? ReducedMarkIn : CueIn) : CueOut, input.reduced),
                out.hit ? Ease::CubicOut : Ease::CubicIn);
            MarkComing.Retarget(now, input.bringBackDriving ? 0.f : 1.f, Duration(CueOut, input.reduced),
                input.bringBackDriving ? Ease::CubicIn : Ease::CubicOut);
            const float shown = MarkShown.At(now);
            out.active = out.hit || shown > .001f;
            if (!out.active) return out;
            out.alpha = shown * MarkComing.At(now);

            MarkLit.Retarget(now, input.bandTouched ? 1.f : 0.f,
                Duration(input.bandTouched ? .08f : .16f, input.reduced), Ease::CubicOut);
            if (TapPending)
            {
                TapPending = false;
                WordUntil = std::max(WordUntil, now + TapWordSeconds);
                if (!input.reduced) NudgeAt = now;
            }
            const float nudgeProgress = (now - NudgeAt) / NudgeSeconds;
            if (!input.reduced && nudgeProgress >= 0.f && nudgeProgress < 1.f)
                out.grooveInset += NudgePoints * std::sin(3.14159265358979323846f * nudgeProgress);

            const float birthProgress = (now - BirthAt) / BirthSeconds;
            float growth = 1.f;
            if (!input.reduced && birthProgress >= 0.f && birthProgress < 1.f && BornGlass.height > 1.f)
            {
                growth = Curve(Ease::CubicOut, birthProgress);
                out.birth = {true, BornGlass.centreY, BornGlass.height, birthProgress, growth, Mix(3.f, 2.f, growth),
                    Mix(BornGlass.height, 44.f, growth), Mix(.85f, std::min(1.f, .55f * input.opacity), growth)};
            }

            const float lit = MarkLit.At(now);
            out.bandLight = lit;
            out.coreHeight = 36.f + 20.f * lit;
            out.slotHeight = out.coreHeight + 8.f;
            out.slotAlpha = std::min(1.f, (.30f + .20f * lit) * input.opacity) * growth;
            out.chevronAlpha = std::min(1.f, (.55f + .40f * lit) * input.opacity);
            out.coreAlpha = out.chevronAlpha * growth;

            const bool wordOn = now < WordUntil;
            MarkWord.Retarget(now, wordOn ? 1.f : 0.f, Duration(wordOn ? CueIn : CueOut, input.reduced),
                wordOn ? Ease::CubicOut : Ease::CubicIn);
            out.wordAlpha = MarkWord.At(now);
            return out;
        }

        AsideChrome StepAside(const Frame& input, Learning& learning)
        {
            const float now = input.now;
            const bool up = input.playing && input.phoneLive && input.phoneUp;
            if (!up) UpSince = -1.f;
            else if (UpSince < 0.f) UpSince = now;

            AsideChrome out;
            out.hit = up && input.validBounds && now - UpSince >= AsideWait && input.touch &&
                input.cuesBuilt && !learning.Learned().aside && !input.asideDriving && !input.phoneMoving;
            Aside.Retarget(now, out.hit ? 1.f : 0.f, Duration(out.hit ? CueIn : CueOut, input.reduced),
                out.hit ? Ease::CubicOut : Ease::CubicIn);
            out.alpha = Aside.At(now);
            if (out.hit && out.alpha > .5f) learning.AddAsideDwell(input.delta);
            out.active = input.validBounds && (out.hit || out.alpha > .001f);
            out.offsetY = input.reduced ? 0.f : -6.f * (1.f - out.alpha);
            return out;
        }

        Tween MarkShown;
        Tween MarkComing{1.f};
        Tween MarkLit;
        Tween MarkWord;
        Tween Aside;
        Glass BornGlass;
        float WordUntil = -1.f;
        float BirthAt = -10.f;
        float NudgeAt = -10.f;
        float UpSince = -1.f;
        bool MarkCame = false;
        bool TapPending = false;
    };
}
