#pragma once

#include "FrontRoomsTitlePromptMotion.hpp"

namespace frontrooms::migration::caught_card
{
    using Row = title_prompt::Row;

    struct Pose
    {
        float paperAlpha = 0.f;
        float titleAlpha = 0.f;
        Row stats;
        Row retry;
        Row marker;
        bool markerEnabled = false;
        bool retryReady = false;
    };

    class Motion
    {
    public:
        using Widths = title_prompt::Motion::Widths;

        static constexpr float RetryHandoffDelay(bool reduced) { return reduced ? .06f : .05f + .008f; }

        // The title alpha also applies to the subtitle. Widths are the stats line and the retry text plus chip and gap.
        // Omit widths to get each row's offset as a fraction of its measured width.
        void Deal(double now, float delta, bool reduced, bool retryHovered, const Widths& widths = {1.f, 1.f})
        {
            if (Stage == Phase::Dealt) return;
            *this = Motion{};
            Stage = Phase::Dealt;
            Reduced = reduced;
            HoverAtDeal = retryHovered;
            SwitchAt = PressClock(now, delta);
            Advance(now, delta, retryHovered, widths);
        }

        bool LiftForRetry(double now, float delta, bool reduced, const Widths& widths = {1.f, 1.f})
        {
            if (Stage != Phase::Dealt) return false;
            Stage = Phase::Lifting;
            Reduced = reduced;
            SwitchAt = PressClock(now, delta);
            FrameFrom = FrameSeen;
            Advance(now, delta, HoverAtDeal, widths);
            return true;
        }

        const Pose& Advance(double now, float delta, bool retryHovered, const Widths& widths = {1.f, 1.f})
        {
            if (Stage == Phase::Hidden || Stage == Phase::Lifted) return Current;

            const bool lifting = Stage == Phase::Lifting;
            const float elapsed = static_cast<float>(now - SwitchAt);
            const auto& rows = Rows.Advance(now, delta, !lifting, true, Reduced, true, widths);
            if (lifting)
            {
                const float frameDuration = Reduced ? .06f : .05f;
                FrameSeen = FrameFrom * (1.f - OutCubic(elapsed / frameDuration));
                if (elapsed >= RetryHandoffDelay(Reduced) && FrameSeen <= 0.f)
                {
                    Stage = Phase::Lifted;
                    Current.retryReady = true;
                }
            }
            else
            {
                Current.paperAlpha = .98f * OutCubic(elapsed / .32f);
                FrameSeen = Reduced ? OutCubic((elapsed - .02f) / .10f) : OutCubic((elapsed - .03f) / .09f);
                const float markerAt = Reduced ? .02f + .10f : .04f + .014f + .14f;
                Current.markerEnabled |= retryHovered != HoverAtDeal || elapsed >= markerAt;
            }
            Current.titleAlpha = std::pow(touchHud::Unit(FrameSeen), 2.2f);
            Current.stats = rows[0];
            Current.retry = rows[1];
            Current.marker = rows[1];
            if (!Current.markerEnabled) Current.marker.alpha = 0.f;
            return Current;
        }

        const Pose& Read() const { return Current; }

        bool IsAnimating() const
        {
            return Stage == Phase::Lifting || (Stage == Phase::Dealt && Current.paperAlpha < .98f);
        }

    private:
        static double PressClock(double now, float delta) { return now - std::min(delta, 1.f / 60.f); }

        static float OutCubic(float value) { return touchHud::Curve(touchHud::Ease::CubicOut, value); }

        enum class Phase { Hidden, Dealt, Lifting, Lifted };
        Phase Stage = Phase::Hidden;
        bool Reduced = false, HoverAtDeal = false;
        double SwitchAt = 0.;
        float FrameSeen = 0.f, FrameFrom = 0.f;
        title_prompt::Motion Rows;
        Pose Current;
    };
}
