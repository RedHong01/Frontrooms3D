#pragma once

#include "FrontRoomsTouchHud.hpp"

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::settings_sheet
{
    inline constexpr double GlassSeconds = .32;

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
            const double press = now - std::clamp(delta, 0.f, 1.f / 60.f);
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
