#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace frontrooms::migration::stored_plan_prompt
{
    enum class Line { None, Back, Closer, Phone };

    inline constexpr float Quiet = .30f;
    inline constexpr float Fade = .30f;
    inline constexpr float CalmFade = .60f;
    inline constexpr float Hold = 3.f;
    inline constexpr float ExitFade = .05f;
    inline constexpr float ExitCap = .10f;
    inline constexpr float CentreFromBottom = 83.f;
    inline constexpr int SessionShowings = 2;

    struct Frame
    {
        float delta = 0.f;
        bool reading = false;
        bool closerOffered = false;
        bool fullView = false;
        bool phoneOffered = false;
        bool handheld = false;
        bool touch = false;
        bool reducedMotion = false;
        bool reduceFlashing = false;
    };

    struct Pose
    {
        Line line = Line::None;
        float alpha = 0.f;
        bool retained = false;
    };

    class State
    {
    public:
        Pose Advance(const Frame& frame)
        {
            const float dt = std::max(0.f, frame.delta);
            if (!frame.reading)
            {
                if (Reading)
                {
                    Exit = Last.line == Line::Back || Last.line == Line::Closer ? Last : Pose{};
                    ExitAge = 0.f;
                    Last = {};
                }
                Reading = false;
                ExitAge += dt;
                if (ExitAge > ExitCap || Exit.alpha <= 0.f) return {};
                const float remaining = 1.f - std::min(ExitAge / ExitFade, 1.f);
                if (remaining <= 0.f) return {};
                return {Exit.line, Exit.alpha * remaining * remaining * remaining, true};
            }

            if (!Reading) Begin(frame);
            Reading = true;
            if (frame.fullView)
            {
                HintReturn = 0.f;
                QuietFor = PhoneAlpha = 0.f;
                return Last = {};
            }

            const float fade = frame.reduceFlashing ? CalmFade : Fade;
            Pose hint;
            if (Index < Count)
            {
                const Line slot = Queue[Index];
                const bool wordless = slot == Line::Back && frame.handheld;
                const float length = 2.f * fade + Hold;
                HintClock += PressFrame ? std::min(dt, 1.f / 60.f) : dt;
                PressFrame = false;
                HintReturn = std::min(1.f, HintReturn + dt / fade);
                const float alpha = HintClock < fade ? (Opening ? OpeningAlpha(HintClock) : HintClock / fade) :
                    HintClock < fade + Hold ? 1.f : std::max(0.f, (length - HintClock) / fade);
                hint = {wordless ? Line::None : slot, std::min(alpha, HintReturn)};
                if (HintClock >= length)
                {
                    HintClock = 0.f;
                    Opening = false;
                    ++Index;
                    if (Index < Count) CountShowing(Queue[Index]);
                }
            }

            // A wordless handheld BACK still occupies the row through its own alpha.
            QuietFor = hint.line != Line::None || hint.alpha > 0.f ? 0.f : QuietFor + dt;
            if (frame.phoneOffered && !frame.touch && QuietFor >= Quiet)
            {
                PhoneAlpha = std::min(1.f, PhoneAlpha + dt / fade);
                return Last = {Line::Phone, PhoneAlpha};
            }
            PhoneAlpha = 0.f;
            return Last = hint.line == Line::None ? Pose{} : hint;
        }

#if defined(WITH_DEV_AUTOMATION_TESTS) && WITH_DEV_AUTOMATION_TESTS
        float QuietSecondsForTest() const { return QuietFor; }
#endif

        void ResetPresentation()
        {
            Reading = false;
            Last = Exit = {};
        }

    private:
        void Begin(const Frame& frame)
        {
            Count = Index = 0;
            HintClock = QuietFor = PhoneAlpha = 0.f;
            HintReturn = 1.f;
            Opening = !frame.reduceFlashing;
            ReducedOpening = frame.reducedMotion;
            PressFrame = true;
            Exit = {};
            if (BackShown < SessionShowings) Queue[Count++] = Line::Back;
            if (frame.closerOffered && CloserShown < SessionShowings) Queue[Count++] = Line::Closer;
            if (Count > 0) CountShowing(Queue[0]);
        }

        void CountShowing(Line line)
        {
            if (line == Line::Back) ++BackShown;
            if (line == Line::Closer) ++CloserShown;
        }

        float OpeningAlpha(float time) const
        {
            const float at = ReducedOpening ? .02f : .03f;
            const float seconds = ReducedOpening ? .10f : .09f;
            const float u = 1.f - std::clamp((time - at) / seconds, 0.f, 1.f);
            return std::pow(1.f - u * u * u, 2.2f);
        }

        std::array<Line, 2> Queue{};
        std::size_t Count = 0, Index = 0;
        int BackShown = 0, CloserShown = 0;
        float HintClock = 0.f, HintReturn = 1.f, QuietFor = 0.f, PhoneAlpha = 0.f, ExitAge = 0.f;
        bool Reading = false, Opening = false, ReducedOpening = false, PressFrame = false;
        Pose Last, Exit;
    };
}
