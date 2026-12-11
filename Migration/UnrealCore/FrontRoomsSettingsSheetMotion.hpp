#pragma once

#include "FrontRoomsTouchHud.hpp"

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::settings_sheet
{
    inline constexpr double GlassSeconds = .32;

    inline constexpr double CardEntryDelay = .04;
    inline constexpr double CardEntryTravel = .14;
    inline constexpr double CardDividerDelay = .07;
    inline constexpr double CardDividerDuration = .16;

    inline double PressTime(double now, double delta)
    {
        return now - std::clamp(delta, 0., 1. / 60.);
    }

    inline double CardStep(int lastSlot, bool reduced)
    {
        return reduced ? 0. : std::min(.014, .06 / std::max(1, lastSlot));
    }

    inline double CardListShare(double width)
    {
        return std::clamp(width, 640., 1026.) / 1026.;
    }

    struct CornerWords
    {
        float board;
        float sheet;
        bool finished;
    };

    inline CornerWords LeavingMapCorner(double age)
    {
        const float t = static_cast<float>(age);
        const auto cubic = [](float value) { return touchHud::Curve(touchHud::Ease::CubicOut, value); };
        return {std::pow(1.f - cubic(t / .05f), 2.2f),
            std::pow(cubic((t - .03f) / .09f), 2.2f), age >= .12};
    }

    struct CardPose
    {
        float offset;
        float alpha;
        float dividerTick;
    };

    inline CardPose ArrivingCard(double phaseAge, int slot, double step, double listShare, int direction, bool reduced)
    {
        const float u = static_cast<float>(phaseAge - (reduced ? 0. : CardEntryDelay + slot * step));
        const auto cubic = [](float t) { return touchHud::Curve(touchHud::Ease::CubicOut, t); };
        if (reduced) return {0.f, std::pow(cubic((u - .02f) / .10f), 2.2f), 0.f};

        const float chance = 1.f - touchHud::Unit(u / static_cast<float>(CardEntryTravel));
        const float offset = static_cast<float>(direction * 24. * listShare) * chance * chance * chance * chance;
        const float tickAge = u - static_cast<float>(CardDividerDelay);
        const float decay = 1.f - touchHud::Unit(tickAge / static_cast<float>(CardDividerDuration));
        return {offset, cubic(u / .10f), tickAge >= 0.f ? .30f * decay * decay : 0.f};
    }

    inline CardPose LeavingCard(double age, double listShare, int direction, bool reduced, CardPose start)
    {
        const float t = touchHud::Unit(static_cast<float>(age / (reduced ? .06 : .05)));
        const float left = 1.f - t;
        return {
            start.offset + (reduced ? 0.f : static_cast<float>(direction * 18. * listShare) * t),
            start.alpha * std::pow(left, reduced ? 6.6f : 2.5f),
            0.f
        };
    }

    struct Pose
    {
        float glass = 0.f;
        float frost = 0.f;
        float veil = 0.f;
        float chrome = 0.f;
    };

    class Motion
    {
    public:
        void Open(double now, float delta, bool reduced) { Switch(now, delta, reduced, true); }
        void Close(double now, float delta, bool reduced) { Switch(now, delta, reduced, false); }

        bool IsClosing() const { return Phase == EPhase::Closing; }
        bool IsAnimating(double now) const { return Phase != EPhase::Hidden && now - GlassAt < GlassSeconds; }

        Pose Read(double now, bool hasFrost) const
        {
            const float glass = Glass(now);
            const float chrome = std::pow(touchHud::Unit(Frame(now)), 2.2f);
            if (!hasFrost) return {glass, 0.f, glass, chrome};
            const float veil = .86f * glass;
            const float frost = glass >= 1.f ? 1.f : .14f * glass / (1.f - veil);
            return {glass, frost, veil, chrome};
        }

    private:
        static float OutCubic(float value) { return touchHud::Curve(touchHud::Ease::CubicOut, value); }

        void Switch(double now, float delta, bool reduced, bool open)
        {
            const double press = PressTime(now, delta);
            GlassFrom = Glass(now);
            FrameFrom = Frame(press);
            GlassAt = open ? press : now;
            FrameAt = press;
            Reduced = reduced;
            Phase = open ? EPhase::Opening : EPhase::Closing;
        }

        float Glass(double at) const
        {
            if (Phase == EPhase::Hidden) return 0.f;
            const float t = static_cast<float>((at - GlassAt) / GlassSeconds);
            if (Phase == EPhase::Opening) return GlassFrom + (1.f - GlassFrom) * OutCubic(t);
            return GlassFrom * std::pow(1.f - touchHud::Unit(t), 2.5f);
        }

        float Frame(double at) const
        {
            if (Phase == EPhase::Hidden) return 0.f;
            const float t = static_cast<float>(at - FrameAt);
            if (Phase == EPhase::Opening)
            {
                const float ramp = Reduced ? (t - .02f) / .10f : (t - .03f) / .09f;
                return FrameFrom + (1.f - FrameFrom) * OutCubic(ramp);
            }
            return FrameFrom * (1.f - OutCubic(t / (Reduced ? .06f : .05f)));
        }

        enum class EPhase { Hidden, Opening, Closing };
        EPhase Phase = EPhase::Hidden;
        double GlassAt = 0., FrameAt = 0.;
        float GlassFrom = 0.f, FrameFrom = 0.f;
        bool Reduced = false;
    };
}
