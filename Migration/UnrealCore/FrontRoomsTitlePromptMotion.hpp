#pragma once

#include "FrontRoomsTouchHud.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::title_prompt
{
    struct Row
    {
        float offset = 0.f;
        float alpha = 0.f;
    };

    class Motion
    {
    public:
        using Frame = std::array<Row, 2>;
        using Widths = std::array<float, 2>;

        // Use an unscaled clock. Widths are the measured row widths in reference pixels.
        // Default widths give a fractional offset per row. Shown requests the deal.
        // AllowDraw also covers the outgoing title during play.
        const Frame& Advance(double now, float delta, bool shown, bool allowDraw, bool reduced,
            bool doorLesson, const Widths& widths = {1.f, 1.f})
        {
            if (shown != Up)
            {
                Up = shown;
                Reduced = reduced;
                Started = true;
                SwitchAt = now - std::min(delta, 1.f / 60.f);
                From = Rows;
            }

            const float elapsed = static_cast<float>(now - SwitchAt);
            for (std::size_t i = 0; i < Rows.size(); ++i)
            {
                const float row = static_cast<float>(i);
                if (!Started || !allowDraw || (i == 1 && !doorLesson)) Rows[i] = {};
                else if (Up) Rows[i] = Enter(elapsed - (Reduced ? 0.f : .04f + .014f * row), widths[i], Reduced);
                else Rows[i] = Leave(elapsed - (Reduced ? 0.f : .008f * row), widths[i], Reduced, From[i]);
            }
            return Rows;
        }

        const Frame& Read() const { return Rows; }

    private:
        static float PaintAlpha(float seen)
        {
            return std::pow(touchHud::Unit(seen), 2.2f);
        }

        static float OutCubic(float t)
        {
            return touchHud::Curve(touchHud::Ease::CubicOut, t);
        }

        static Row Enter(float u, float width, bool reduced)
        {
            if (reduced) return {0.f, PaintAlpha(OutCubic((u - .02f) / .10f))};

            const float remaining = 1.f - touchHud::Unit(u / .14f);
            const float squared = remaining * remaining;
            return {width * (24.f / 1026.f) * squared * squared, OutCubic(u / .10f)};
        }

        static Row Leave(float u, float width, bool reduced, Row from)
        {
            if (reduced)
            {
                const float seen = std::pow(touchHud::Unit(from.alpha), 1.f / 2.2f);
                return {from.offset, PaintAlpha(seen * (1.f - OutCubic(u / .06f)))};
            }

            const float progress = touchHud::Unit(u / .05f);
            const float offset = progress < 1.f ? width * (18.f / 1026.f) * progress : 0.f;
            return {from.offset + offset, from.alpha * std::pow(1.f - progress, 2.5f)};
        }

        Frame Rows{}, From{};
        double SwitchAt = 0.;
        bool Up = false, Reduced = false, Started = false;
    };
}
