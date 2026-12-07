#pragma once

#include "FrontRoomsTouchHud.hpp"

namespace frontrooms::migration::touchLegend
{
    enum class Glyph { Move, Drag, Run, Use, Hold, SprintButton, Slow };
    inline constexpr float GlyphSize = 22.f;

    inline int GlyphPixels(float pointScale)
    {
        return static_cast<int>(std::ceil(GlyphSize * std::clamp(pointScale, 1.f, 4.f)));
    }

    namespace Detail
    {
        using touchHud::Pi;
        using touchHud::Point;
        using touchHud::Unit;

        inline float RingCoverage(Point point, Point center, float radius, float stroke, float aa)
        {
            const float distance = (point - center).Magnitude();
            return Unit((radius - distance) / aa + .5f) * Unit((distance - (radius - stroke)) / aa + .5f);
        }

        inline float DiscCoverage(Point point, Point center, float radius, float aa)
        {
            return Unit((radius - (point - center).Magnitude()) / aa + .5f);
        }

        inline float Coverage(Glyph glyph, Point point, float aa)
        {
            constexpr Point center{11.f, 11.f};
            switch (glyph)
            {
            case Glyph::Move:
                return std::max(RingCoverage(point, center, 10.f, 2.f, aa), DiscCoverage(point, {14.f, 14.f}, 4.f, aa));
            case Glyph::Drag:
            {
                const float line = point.x > 3.f && point.x < 19.f ? Unit((1.f - std::abs(point.y - 11.f)) / aa + .5f) : 0.f;
                return std::max({line, DiscCoverage(point, {4.f, 11.f}, 3.5f, aa),
                    DiscCoverage(point, {19.f, 11.f}, 2.5f, aa) * .45f});
            }
            case Glyph::Run:
            {
                constexpr Point origin{11.f, 7.f};
                const float angle = std::abs(std::atan2(point.x - origin.x, point.y - origin.y));
                const float line = RingCoverage(point, origin, 10.75f, 1.5f, aa) * Unit((Pi / 3.f - angle) * 10.f / aa + .5f);
                return std::max({RingCoverage(point, origin, 6.75f, 1.5f, aa) * .35f,
                    line, DiscCoverage(point, {11.f, 19.4f}, 2.25f, aa)});
            }
            case Glyph::Use:
                return std::max(RingCoverage(point, center, 10.f, 2.f, aa), DiscCoverage(point, center, 3.f, aa));
            case Glyph::Hold:
            {
                const float ring = RingCoverage(point, center, 9.f, 2.5f, aa);
                float angle = std::atan2(point.x - center.x, point.y - center.y);
                if (angle < 0.f) angle += Pi * 2.f;
                return angle <= .6f * Pi * 2.f ? ring : ring * .22f;
            }
            case Glyph::SprintButton:
                return RingCoverage(point, center, 10.f, 2.f, aa);
            case Glyph::Slow:
                return std::max({RingCoverage(point, center, 10.5f, 1.5f, aa) * .35f,
                    RingCoverage(point, center, 5.05f, 1.5f, aa), DiscCoverage(point, center, 2.25f, aa)});
            }
            return 0.f;
        }
    }

    // Unity's 22-point legend cell with a centered pivot. Alpha rows run bottom-up.
    inline touchHud::Sprite Rasterize(Glyph glyph, float pointScale)
    {
        const int pixels = GlyphPixels(pointScale);
        const float samplesPerPoint = pixels / GlyphSize;
        touchHud::Sprite sprite{pixels, pixels, {-GlyphSize * .5f, -GlyphSize * .5f},
            std::vector<std::uint8_t>(pixels * pixels)};
        for (int y = 0; y < pixels; ++y)
        {
            for (int x = 0; x < pixels; ++x)
            {
                const touchHud::Point point{(x + .5f) / samplesPerPoint, (y + .5f) / samplesPerPoint};
                sprite.alpha[static_cast<std::size_t>(y * pixels + x)] =
                    touchHud::AlphaByte(Detail::Coverage(glyph, point, 1.f / samplesPerPoint));
            }
        }
        return sprite;
    }
}
