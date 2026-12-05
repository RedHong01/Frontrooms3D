#pragma once

#include "FrontRoomsTouchGameplay.hpp"

#include <numbers>
#include <vector>

namespace frontrooms::migration::touchHud
{
    using phoneTouch::Point;
    constexpr float Pi = std::numbers::pi_v<float>;

    struct Sprite
    {
        int width = 0, height = 0;
        Point origin;
        std::vector<std::uint8_t> alpha;
    };

    inline float Unit(float value) { return std::clamp(value, 0.f, 1.f); }
    inline float Mix(float a, float b, float t) { return a + (b - a) * t; }

    inline std::uint8_t AlphaByte(float coverage)
    {
        return static_cast<std::uint8_t>(std::nearbyint(Unit(coverage) * 255.f));
    }

    // FrontRoomsTouchSprites: bottom-up alpha, the ring stroke entirely inside the diameter.
    inline Sprite Ring(float diameter, float stroke, float pointScale)
    {
        const float density = std::clamp(pointScale, 1.f, 4.f);
        const int px = std::clamp(static_cast<int>(std::ceil(diameter * density)) + 2, 8, 1024);
        Sprite result{px, px, {-.5f * diameter, -.5f * diameter}, std::vector<std::uint8_t>(px * px)};
        const float c = (px - 1) * .5f;
        const float outer = diameter * density * .5f;
        const float inner = stroke > 0.f ? outer - stroke * density : -1.f;
        for (int y = 0; y < px; ++y)
        {
            for (int x = 0; x < px; ++x)
            {
                const float d = Point{float(x) - c, float(y) - c}.Magnitude();
                float alpha = Unit(outer - d + .5f);
                if (inner >= 0.f) alpha *= Unit(d - inner + .5f);
                result.alpha[static_cast<std::size_t>(y * px + x)] = AlphaByte(alpha);
            }
        }
        return result;
    }

    // Arc art has a cropped raster and a pivot at the parent ring centre.
    inline Sprite Arc(float diameter, float stroke, float halfAngle, float dash, float gap, float pointScale)
    {
        const float density = std::clamp(pointScale, 1.f, 4.f);
        const float outer = diameter * density * .5f;
        const float inner = outer - stroke * density;
        const float mid = (outer + inner) * .5f;
        const float half = std::clamp(halfAngle, 1.f, 180.f) * (Pi / 180.f);
        const bool full = half >= Pi - 1e-4f;
        const float reachX = half >= Pi * .5f ? outer : outer * std::sin(half);
        const float lowY = full ? -outer : std::min(inner * std::cos(half), outer * std::cos(half));
        const float minX = -reachX - 1.f, minY = lowY - 1.f;
        const int w = std::clamp(static_cast<int>(std::ceil(reachX * 2.f + 2.f)), 4, 1024);
        const int h = std::clamp(static_cast<int>(std::ceil(outer - lowY + 2.f)), 4, 1024);
        Sprite result{w, h, {minX / density, minY / density}, std::vector<std::uint8_t>(w * h)};
        float period = (dash + gap) * density, on = dash * density;
        if (dash > 0.f && full)
        {
            const float count = std::max(1.f, std::nearbyint(Pi * 2.f * mid / period));
            on *= Pi * 2.f * mid / count / period;
            period = Pi * 2.f * mid / count;
        }
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const Point p{minX + float(x) + .5f, minY + float(y) + .5f};
                const float d = p.Magnitude();
                float alpha = Unit(outer - d + .5f) * Unit(d - inner + .5f);
                if (alpha > 0.f)
                {
                    const float theta = std::atan2(p.x, p.y);
                    if (!full) alpha *= Unit((half - std::abs(theta)) * mid + .5f);
                    if (dash > 0.f)
                    {
                        float distance = theta * mid + on * .5f;
                        distance -= std::floor(distance / period) * period;
                        alpha *= Unit(std::min(distance, on - distance) + .5f);
                    }
                }
                result.alpha[static_cast<std::size_t>(y * w + x)] = AlphaByte(alpha);
            }
        }
        return result;
    }

    struct Color
    {
        float red = 0.f, green = 0.f, blue = 0.f, alpha = 1.f;
        Color WithAlpha(float value) const { return {red, green, blue, Unit(value)}; }
    };

    constexpr Color Hex(unsigned value)
    {
        return {float((value >> 16) & 255) / 255.f, float((value >> 8) & 255) / 255.f,
            float(value & 255) / 255.f, 1.f};
    }

    inline Color Mix(Color a, Color b, float t)
    {
        return {Mix(a.red, b.red, t), Mix(a.green, b.green, t), Mix(a.blue, b.blue, t), Mix(a.alpha, b.alpha, t)};
    }

    inline constexpr Color Paper = Hex(0xF4F1E8), Muted = Hex(0xBDBAB0), Accent = Hex(0xF4DF3B),
        Ink = Hex(0x0A0A0A), Media = Hex(0x141414), Card = Hex(0x0E0E0D);

    struct StickStyle
    {
        Color base, rim, slowDashed, slowLit, runDashed, runLit, thumb;
    };

    inline StickStyle StickColors(float active, float run, float reach, float slow, float winded, float opacity, bool runLine)
    {
        const float line = runLine ? active : 0.f;
        return {
            Media.WithAlpha(Mix(.18f, .28f, active) * opacity),
            Paper.WithAlpha(Mix(.35f, .6f, active) * opacity),
            Paper.WithAlpha(.25f * active * (1.f - slow) * (1.f - run) * opacity),
            Paper.WithAlpha(.6f * active * slow * opacity),
            Mix(Paper, Muted, winded).WithAlpha(Mix(.35f, .75f, reach * (1.f - winded)) * line * (1.f - run) * opacity),
            Accent.WithAlpha(line * run),
            Mix(Mix(Paper, Accent, run), Muted, winded).WithAlpha(
                Mix(Mix(.30f, .9f, active), 1.f, run) * Mix(1.f, .85f, winded) * (run > .5f ? 1.f : opacity))
        };
    }

    enum class Ease { CubicOut, CubicIn, Back, BackSoft };

    inline float Curve(Ease ease, float time)
    {
        const float t = Unit(time);
        const float u = 1.f - t;
        switch (ease)
        {
        case Ease::CubicOut: return 1.f - u * u * u;
        case Ease::CubicIn: return t * t * t;
        case Ease::Back:
        case Ease::BackSoft:
        {
            const float s = ease == Ease::Back ? 1.70158f : 1.1f;
            const float back = t - 1.f;
            return 1.f + (s + 1.f) * back * back * back + s * back * back;
        }
        }
        return t;
    }

    class Tween
    {
    public:
        explicit Tween(float value = 0.f) : From(value), To(value) {}
        float Target() const { return To; }

        float At(float now) const { return Mix(From, To, Curve(Easing, (now - Start - Delay) / Duration)); }
        void Snap(float value) { From = To = value; }

        void StartFrom(float now, float from, float to, float seconds, Ease ease, float delay = 0.f)
        {
            From = from;
            To = to;
            Start = now;
            Duration = std::max(.0001f, seconds);
            Delay = std::max(0.f, delay);
            Easing = ease;
        }

        void Retarget(float now, float value, float seconds, Ease ease, float delay = 0.f)
        {
            // State targets are fixed constants; equality avoids restarting a running tween.
            if (To != value) StartFrom(now, At(now), value, seconds, ease, delay);
        }

    private:
        float From, To, Start = -100.f, Duration = .0001f, Delay = 0.f;
        Ease Easing = Ease::CubicOut;
    };

    struct StateInput
    {
        Point origin, thumb;
        float now = 0.f, delta = 0.f, runReach = 0.f, holdProgress = 0.f, takeover = 0.f, opacityPercent = 34.f;
        bool touched = false, running = false, winded = false, slow = false, reduced = false, runWithStick = true;
        bool runPressed = false, useVisible = false, useHeld = false, useHold = false, useRefused = false;
    };

    struct ButtonStyle
    {
        Color disc, rim, label;
    };

    struct Frame
    {
        Point liveOrigin, thumbOffset;
        StickStyle ghostStyle, liveStyle;
        ButtonStyle runStyle, useStyle;
        Color usePressed, holdTrack, holdArc;
        float ghostAlpha = 1.f, liveAlpha = 0.f, liveScale = 1.f, runLineScale = 1.f, thumbScale = 1.f;
        float useAlpha = 0.f, useScale = 1.f, runScale = 1.f, holdProgress = 0.f;
    };

    class Motion
    {
    public:
        Frame Step(StateInput input)
        {
            const auto Duration = [&](float seconds)
            {
                return input.reduced ? std::min(seconds, .12f) * .9f : seconds;
            };
            const float time = input.now;
            if (input.touched != WasTouched)
            {
                if (input.touched)
                {
                    LiveAlpha.Retarget(time, 1.f, Duration(.09f), Ease::CubicOut);
                    if (!input.reduced) LiveScale.StartFrom(time, .88f, 1.f, .14f, Ease::BackSoft);
                    GhostAlpha.Retarget(time, 0.f, Duration(.09f), Ease::CubicOut);
                    ThumbReturn.Snap(1.f);
                }
                else
                {
                    ReleasedThumb = LastThumb;
                    ThumbReturn.StartFrom(time, 0.f, 1.f, Duration(.16f), input.reduced ? Ease::CubicOut : Ease::BackSoft);
                    LiveAlpha.Retarget(time, 0.f, Duration(.18f), Ease::CubicIn);
                    GhostAlpha.Retarget(time, 1.f, Duration(.22f), Ease::CubicOut, input.reduced ? 0.f : .06f);
                }
                WasTouched = input.touched;
            }
            if (input.running != WasRunning)
            {
                RunTint.Retarget(time, input.running ? 1.f : 0.f, Duration(input.running ? .12f : .15f),
                    input.running ? Ease::CubicOut : Ease::CubicIn);
                if (input.running && !input.reduced) RunPop.StartFrom(time, 1.f, 0.f, .22f, Ease::CubicOut);
                WasRunning = input.running;
            }
            WindTint.Retarget(time, input.winded ? 1.f : 0.f, Duration(.2f), Ease::CubicOut);
            const bool slow = input.touched && input.slow;
            SlowTint.Retarget(time, slow ? 1.f : 0.f, Duration(slow ? .10f : .14f), Ease::CubicOut);

            if (input.touched) LastOrigin = input.origin;
            const float returning = ThumbReturn.At(time);
            LastThumb = input.touched ? input.thumb - input.origin :
                Point{Mix(ReleasedThumb.x, 0.f, returning), Mix(ReleasedThumb.y, 0.f, returning)};

            if (input.useVisible != (UseAlpha.Target() > .5f))
            {
                UseAlpha.Retarget(time, input.useVisible ? 1.f : 0.f, Duration(input.useVisible ? .16f : .12f),
                    input.useVisible ? Ease::CubicOut : Ease::CubicIn);
                if (!input.reduced)
                {
                    if (input.useVisible) UseScale.StartFrom(time, .86f, 1.f, .2f, Ease::Back);
                    else UseScale.Retarget(time, .94f, .12f, Ease::CubicIn);
                }
            }
            UseTakeover.Retarget(time, input.useHeld ? 0.f : Unit(input.takeover), Duration(.12f), Ease::CubicOut);
            if (input.useHeld != WasUseHeld)
            {
                UsePress.Retarget(time, input.useHeld ? 1.f : 0.f, Duration(input.useHeld ? .07f : .14f), Ease::CubicOut);
                if (!input.reduced)
                    UseScale.StartFrom(time, UseScale.At(time), input.useHeld ? .92f : 1.f, input.useHeld ? .07f : .18f,
                        input.useHeld ? Ease::CubicOut : Ease::Back);
                WasUseHeld = input.useHeld;
            }
            const bool hold = input.useVisible && input.useHold;
            HoldAlpha.Retarget(time, hold ? 1.f : 0.f, Duration(.12f), Ease::CubicOut);
            const float maxDelta = std::max(0.f, input.delta) / .06f;
            HoldProgress += std::clamp((hold ? Unit(input.holdProgress) : 0.f) - HoldProgress, -maxDelta, maxDelta);
            if (!input.runWithStick) ToggleOn.Retarget(time, input.running ? 1.f : 0.f, Duration(.12f), Ease::CubicOut);

            const float opacity = std::clamp(input.opacityPercent / 34.f, .5f, 1.9f);
            const float run = RunTint.At(time), wind = WindTint.At(time), press = UsePress.At(time), on = ToggleOn.At(time);
            Frame out;
            out.liveOrigin = LastOrigin;
            out.thumbOffset = LastThumb;
            out.ghostAlpha = GhostAlpha.At(time);
            out.liveAlpha = LiveAlpha.At(time);
            out.liveScale = input.reduced ? 1.f : LiveScale.At(time);
            out.runLineScale = input.reduced ? 1.f : 1.f + .04f * RunPop.At(time);
            out.thumbScale = input.reduced ? 1.f : 1.f + .15f * RunPop.At(time);
            out.ghostStyle = StickColors(0.f, 0.f, 0.f, 0.f, wind, opacity, false);
            out.liveStyle = StickColors(1.f, run, input.runReach, SlowTint.At(time), wind, opacity, input.runWithStick);
            out.runScale = input.reduced || !input.runPressed ? 1.f : .92f;
            out.runStyle = {Mix(Card, Accent, on), (input.winded ? Muted : Mix(Paper, Accent, on)).WithAlpha(
                (input.winded ? .4f : .8f) * opacity + on), input.winded ? Muted : Mix(Paper, Ink, on)};
            out.useAlpha = UseAlpha.At(time) * (1.f - UseTakeover.At(time));
            out.useScale = input.reduced ? 1.f : UseScale.At(time);
            out.useStyle = {Card, Paper.WithAlpha(input.useRefused ? Mix(.3f, 1.f, press) : .9f * opacity + .3f),
                input.useRefused ? Muted : Mix(Paper, Ink, press)};
            out.usePressed = Accent.WithAlpha(input.useRefused ? 0.f : press);
            out.holdTrack = Paper.WithAlpha(.3f * HoldAlpha.At(time));
            out.holdArc = Accent.WithAlpha(HoldAlpha.At(time));
            out.holdProgress = HoldProgress;
            return out;
        }

    private:
        Tween GhostAlpha{1.f}, LiveAlpha, LiveScale{1.f}, ThumbReturn{1.f}, RunPop, RunTint, SlowTint, WindTint;
        Tween UseAlpha, UseScale{1.f}, UseTakeover, UsePress, HoldAlpha, ToggleOn;
        Point LastOrigin, LastThumb, ReleasedThumb;
        float HoldProgress = 0.f;
        bool WasTouched = false, WasRunning = false, WasUseHeld = false;
    };
}
