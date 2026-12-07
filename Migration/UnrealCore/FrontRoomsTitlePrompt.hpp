#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace frontrooms::migration::titlePrompt
{
    struct View
    {
        float width, height, left, top, right, bottom;
        bool tablet;
    };

    struct Line
    {
        std::size_t first = 0, end = 0;
        float width = 0.f;
    };

    inline constexpr float GlyphSize = 22.f, GlyphSlot = 28.f, ItemGap = 26.f, LineStep = 28.f;
    inline constexpr float PromptSize = 17.f;

    template<std::size_t N>
    struct Lines
    {
        std::array<Line, N> items{};
        std::size_t count = 0;
    };

    template<std::size_t N>
    Lines<N> Wrap(const std::array<float, N>& itemWidths, float limit)
    {
        Lines<N> result;
        if (itemWidths.empty()) return result;

        result.items[result.count++] = {0, 1, itemWidths[0]};
        for (std::size_t i = 1; i < itemWidths.size(); ++i)
        {
            auto& line = result.items[result.count - 1];
            if (line.width + ItemGap + itemWidths[i] > limit)
                result.items[result.count++] = {i, i + 1, itemWidths[i]};
            else
            {
                line.width += ItemGap + itemWidths[i];
                line.end = i + 1;
            }
        }
        return result;
    }

    inline float MenuWidth(const View& view)
    {
        const float width = view.width - view.left - view.right;
        return std::clamp(width >= 750.f ? width : width - 16.f, 1.f, 750.f);
    }

    inline float LegendSize(const View& view) { return view.tablet ? 12.f : 11.f; }

    struct Position
    {
        float centreX, promptY, firstRowY, secondRowY;
    };

    inline Position Place(const View& view, std::size_t rowsA, std::size_t rowsB)
    {
        const float safeHeight = view.height - view.top - view.bottom;
        const float scale = std::clamp((safeHeight - 24.f) / (MenuWidth(view) < 700.f ? 384.f : 344.f), .01f, 1.f);
        const float minimum = view.top + 171.f * scale;
        const float maximum = view.height - view.bottom - 173.f * scale;
        const float centre = minimum <= maximum ? std::clamp(view.height * .5f, minimum, maximum) : (minimum + maximum) * .5f;
        const float firstOffset = PromptSize * .714f * .5f + 16.f + LegendSize(view) * .698f * .5f;
        const float secondOffset = firstOffset + std::max(std::size_t{1}, rowsA) * LineStep + 2.f;
        const float lastBottom = secondOffset + (std::max(std::size_t{1}, rowsB) - 1) * LineStep + GlyphSize * .5f;
        const float y = std::min(centre + 105.f * scale, view.height - view.bottom - 8.f - lastBottom);
        return {view.width * .5f, y, y + firstOffset, y + secondOffset};
    }

    struct HandheldCardPose
    {
        float offset = 0.f;
        float alpha = 0.f;
    };

    class HandheldCardMotion
    {
    public:
        // Unity A87, FrontRoomsTouchControlsView.TickTitle / TickMenuMotion (37b356f8).
        // promptReady already includes the one-second quiet period after runtime readiness.
        void Update(double now, bool promptReady, bool reduced, float menuWidth)
        {
            if (!initialized)
            {
                titleAt = previousAt = now;
                initialized = true;
            }
            const bool shown = promptReady && now - titleAt >= 3.;
            if (shown != showing)
            {
                showing = shown;
                switchAt = now - std::clamp(now - previousAt, 0., 1. / 60.);
                from = pose;
            }
            previousAt = now;

            const float elapsed = static_cast<float>(now - switchAt);
            if (showing)
            {
                const bool turning = from.alpha > .003f;
                const float u = elapsed - (reduced || turning ? 0.f : .04f);
                if (reduced)
                {
                    const float seen = std::pow(Unit(from.alpha), 1.f / 2.2f);
                    pose = {0.f, PaintAlpha(seen + (1.f - seen) * OutCubic((u - .02f) / .10f))};
                    return;
                }
                const float x0 = turning ? from.offset : menuWidth * (24.f / 1026.f);
                const float remaining = 1.f - Unit(u / .14f);
                const float square = remaining * remaining;
                pose = {x0 * square * square, from.alpha + (1.f - from.alpha) * OutCubic(u / .10f)};
            }
            else if (from.alpha <= 0.f || elapsed >= (reduced ? .06f : .05f))
                pose = {};
            else if (reduced)
                pose = {from.offset, PaintAlpha(std::pow(Unit(from.alpha), 1.f / 2.2f) * (1.f - OutCubic(elapsed / .06f)))};
            else
            {
                const float progress = Unit(elapsed / .05f);
                pose = {from.offset + menuWidth * (18.f / 1026.f) * progress,
                    from.alpha * std::pow(1.f - progress, 2.5f)};
            }
        }

        const HandheldCardPose& Read() const { return pose; }

    private:
        static float Unit(float value) { return std::clamp(value, 0.f, 1.f); }
        static float PaintAlpha(float seen) { return std::pow(Unit(seen), 2.2f); }

        static float OutCubic(float value)
        {
            const float remaining = 1.f - Unit(value);
            return 1.f - remaining * remaining * remaining;
        }

        HandheldCardPose pose, from;
        double titleAt = 0., previousAt = 0., switchAt = 0.;
        bool initialized = false, showing = false;
    };
}
