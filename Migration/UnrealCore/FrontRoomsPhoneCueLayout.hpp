#pragma once

#include "FrontRoomsPhoneTouch.hpp"
#include "FrontRoomsPhoneTouchCues.hpp"

#include <array>

namespace frontrooms::migration::phone_cue_layout
{
    namespace cues = phone_touch_cues;
    using phoneTouch::Point;
    using phoneTouch::Rect;
    using touchHud::Color;

    inline constexpr Color Paper{244.f / 255.f, 241.f / 255.f, 232.f / 255.f, 1.f};
    inline constexpr Color Media{20.f / 255.f, 20.f / 255.f, 20.f / 255.f, 1.f};
    inline constexpr Color Accent{244.f / 255.f, 223.f / 255.f, 59.f / 255.f, 1.f};
    inline constexpr float OutlineDistance = 1.f;
    inline constexpr float OutlineTapAlpha = .7763932f;

    struct View
    {
        Point viewport, useCentre;
        Rect band, body, glass; // Display points with a bottom-left origin.
        float safeRight = 0.f;
        float useRadius = 0.f;
        float useHitRadius = 0.f;
        float controlsScale = 1.f;
        bool tablet = false;
    };

    struct TextMetrics
    {
        float preferredWidth = 0.f;
        float inkWidth = 0.f;
    };

    struct Capsule
    {
        Point centre, size;
        float radius = 0.f;
        float degrees = 0.f; // Counterclockwise about centre in bottom-left points.
        Color color{0.f, 0.f, 0.f, 0.f};
    };

    struct Layout
    {
        Rect edgeTap, asideHit;
        Point edgeWordRight, asideWordCentre;
        std::array<Capsule, 3> edgeBars; // Birth line, groove, core.
        std::array<Capsule, 2> edgeChevron;
        std::array<Capsule, 6> asideChevrons;
        float edgeWordAlpha = 0.f;
        float asideWordAlpha = 0.f;
    };

    inline float CentreY(Rect bounds) { return .5f * (bounds.bottom + bounds.top); }

    inline Rect MarkPlace(const View& view, float preferredWidth)
    {
        const float low = view.band.bottom + 22.f;
        const float high = view.band.top - 22.f;
        const auto inBand = [low, high](float y) { return std::min(std::max(y, low), high); };
        const auto use = view.useCentre;
        float y = inBand(view.safeRight >= 44.f ? std::min(use.y, view.viewport.y * .5f - 97.f) : use.y);
        const float width = preferredWidth > 0.f ? preferredWidth : 39.f * (view.tablet ? view.controlsScale : 1.f);
        const float right = view.viewport.x - cues::WordInset;
        const float left = right - width;
        const float dx = std::max({left - use.x, 0.f, use.x - right});
        const float dy = std::max({y - 11.f - use.y, 0.f, use.y - (y + 11.f)});
        if (std::sqrt(dx * dx + dy * dy) - view.useRadius < 4.f)
            y = inBand(use.y + view.useHitRadius + 30.f);
        return {left, y - 22.f, view.viewport.x, y + 22.f};
    }

    inline Color Tinted(Color color, float alpha)
    {
        color.alpha = cues::Unit(alpha);
        return color;
    }

    inline Layout Arrange(const View& view, const cues::Chrome& chrome,
        TextMetrics phoneWord, TextMetrics asideWord)
    {
        constexpr float armLength = 8.53f;
        constexpr float armAngle = 50.f;
        constexpr float armPitch = 7.5f;
        constexpr float armOffset = 2.5f;
        constexpr float asideChevronHeight = 12.f;
        constexpr float asideWordDepth = 8.f;

        Layout out{};
        const float right = view.viewport.x;
        const float row = CentreY(MarkPlace(view, phoneWord.preferredWidth));
        const float reach = std::max(44.f, cues::WordInset + phoneWord.preferredWidth + 4.f);
        out.edgeTap = {right - reach, row - 26.f, right, row + 26.f};
        out.edgeWordRight = {right - cues::WordInset, row};
        out.edgeWordAlpha = chrome.edge.alpha * chrome.edge.wordAlpha;

        const auto& edge = chrome.edge;
        if (edge.birth.active)
        {
            const auto& birth = edge.birth;
            const float t = birth.towardGroove;
            const Color birthColor = touchHud::Mix(Accent, Paper, t);
            out.edgeBars[0] = {{right - cues::GrooveInset, cues::Mix(birth.sourceCentreY, row, t)},
                {birth.width, birth.height}, 1.5f, 0.f, Tinted(birthColor, edge.alpha * birth.alpha)};
        }

        const Point groove{right - edge.grooveInset, row};
        out.edgeBars[1] = {groove, {5.f, edge.slotHeight}, 2.5f, 0.f, Tinted(Media, edge.alpha * edge.slotAlpha)};
        out.edgeBars[2] = {groove, {2.f, edge.coreHeight}, 1.f, 0.f, Tinted(Paper, edge.alpha * edge.coreAlpha)};
        for (std::size_t i = 0; i < out.edgeChevron.size(); ++i)
        {
            const float sign = i == 0 ? 1.f : -1.f;
            out.edgeChevron[i] = {{right - cues::ChevronInset, row + sign * armOffset}, {armLength, 2.f},
                1.f, sign * armAngle, Tinted(Paper, edge.alpha * edge.chevronAlpha)};
        }

        if (view.glass.right <= view.glass.left || view.glass.top <= view.glass.bottom || view.body.right <= view.body.left)
            return out;
        const float bodyLeft = std::max(0.f, view.body.left);
        const Point centre{(bodyLeft + view.glass.left) * .5f, CentreY(view.glass)};
        const bool fits = asideWord.preferredWidth <= view.glass.left - bodyLeft - 16.f;
        const float hitWidth = std::max(58.9f, fits ? asideWord.inkWidth : 0.f);
        out.asideHit = {centre.x - hitWidth * .5f, centre.y - 21.f, centre.x + hitWidth * .5f, centre.y + 21.f};
        const float visualY = centre.y + chrome.aside.offsetY;
        out.asideWordCentre = {centre.x, visualY - asideWordDepth};
        out.asideWordAlpha = fits ? chrome.aside.alpha : 0.f;
        for (std::size_t i = 0; i < out.asideChevrons.size(); ++i)
        {
            const float sign = i % 2 == 0 ? 1.f : -1.f;
            const float x = centre.x + (static_cast<float>(i / 2) - 1.f) * armPitch;
            out.asideChevrons[i] = {{x, visualY + asideChevronHeight + sign * armOffset}, {armLength, 2.f},
                1.f, -sign * armAngle, Tinted(Paper, chrome.aside.alpha)};
        }
        return out;
    }
}
