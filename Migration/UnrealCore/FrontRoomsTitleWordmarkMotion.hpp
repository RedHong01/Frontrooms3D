#pragma once

#include <algorithm>

namespace frontrooms::migration::title_wordmark
{
    inline constexpr double Width = 965.0;
    inline constexpr double Height = 192.0;
    inline constexpr double DesktopScale = .75;
    inline constexpr double HandheldScale = 540.0 / Width;
    inline constexpr float FirstDoorSeconds = .9f;

    struct Layout
    {
        double left = 0.;
        double top = 0.;
        double scale = 0.;
    };

    inline Layout Position(double width, double height, double authoredScale)
    {
        if (width <= 0. || height <= 0. || authoredScale <= 0.) return {};
        return {(width - Width * authoredScale) * .5, (height - Height * authoredScale) * .5, authoredScale};
    }

    inline Layout Desktop(double width, double height)
    {
        // UI Toolkit panel matches width and height equally in the original title.
        const double panelScale = .5 * (width / 1920. + height / 1080.);
        return Position(width, height, DesktopScale * panelScale);
    }

    inline Layout Handheld(double width, double height, double localUnitsPerPoint)
    {
        return Position(width, height, HandheldScale * localUnitsPerPoint);
    }

    struct Pose
    {
        float nearLeft;
        float farLeft;
        float nearOpacity;
        float farOpacity;
    };

    class Motion
    {
    public:
        void Advance(float deltaSeconds, float doorProgress, float logoOpacity)
        {
            FirstDoor = std::max(FirstDoor, std::clamp(doorProgress, 0.f, 1.f));
            if (logoOpacity < 1.f && Relay <= 0.f) return;
            Relay = std::min(FirstDoor, Relay + std::max(deltaSeconds, 0.f) / FirstDoorSeconds);
        }

        Pose Read(float logoOpacity, bool bFullLockup = false) const
        {
            const float settle = bFullLockup ? .66f : .58f;
            const float handoff = bFullLockup ? .70f : .50f;
            const float near = Interpolate(798.f, 842.f, Ease(Relay / settle));
            const float from = Interpolate(798.f, 842.f, Ease(handoff / settle));
            const float far = Relay < handoff ? near :
                Interpolate(from, 880.f, Ease((Relay - handoff) / (1.f - handoff)));
            const float alpha = std::clamp(logoOpacity, 0.f, 1.f);
            return {near, far, Relay > 0.f ? alpha : 0.f,
                alpha * std::clamp((Relay - handoff) / .12f, 0.f, 1.f)};
        }

        float Progress() const { return Relay; }

    private:
        static float Ease(float value)
        {
            const float t = std::clamp(value, 0.f, 1.f);
            return t * t * (3.f - 2.f * t);
        }

        static float Interpolate(float from, float to, float t)
        {
            return from + (to - from) * t;
        }

        float FirstDoor = 0.f;
        float Relay = 0.f;
    };
}
