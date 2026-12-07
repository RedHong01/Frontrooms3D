#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace frontrooms::migration::phoneMotion
{
    // FrontRoomsPhoneGesture.cs, MS 1.4/1.5 and section 2.
    inline constexpr float KeyAsideSeconds = .30f, KeyBackSeconds = .35f, ReduceKeySeconds = .20f;
    inline constexpr float ScreenOffSeconds = .10f;
    inline constexpr float WakeFromAside = .15f, RedarkAside = .04f;

    inline float Unit(float value) { return std::clamp(value, 0.f, 1.f); }

    struct GlassCutout final { float left, bottom, right, top; }; // Display points.

    struct GlassViewport final
    {
        double width = 0., height = 0.;
        double safeLeft = 0., safeBottom = 0., safeRight = 0., safeTop = 0.;
        double handsetPixelsPerInch = 0.;
        bool handheld = false, capBodyToHalf = false;
        float pixelsPerPoint = 1.f;
        float bottomRightCornerPoints = 0.f;
        std::span<const GlassCutout> cutouts;
        std::array<GlassCutout, 9> ownedCutouts{};
        int ownedCutoutCount = 0;
    };

    struct GlassPlacement final { double left, bottom, width, height; };

    struct GlassMetrics final
    {
        GlassPlacement glass{};
        float requestedDotPixels = 0.f, fitDotPixels = 0.f, dotPixels = 0.f;
        int typeScale = 1;
    };

    inline constexpr std::array TextPercents{100, 125, 150, 175, 200};
    inline constexpr float TextStepGrowth = 1.02f;

    // FrontRoomsPhoneView.Measure, HandheldLift and BodyPanel. The display is measured in pixels
    // before rounding the glass; lettering scale and physical glass pitch are separate.
    inline GlassMetrics MeasureGlass(const GlassViewport& view, int textPercent = 100, bool cjk = false)
    {
        constexpr float WidthDots = 144.f, HeightDots = 192.f;
        constexpr float BelowGlass = 2.104f, EdgeGap = .0625f, BodyLeft = .60893f, BodyRight = .58929f;
        const auto Pixel = [](double value)
        {
            const double base = std::floor(value);
            const double fraction = value - base;
            return static_cast<float>(base + (fraction > .5 || (fraction == .5 && std::fmod(base, 2.) != 0.) ? 1. : 0.));
        };

        const float width = static_cast<float>(view.width), height = static_cast<float>(view.height);
        const float safeLeft = static_cast<float>(view.safeLeft), safeBottom = static_cast<float>(view.safeBottom);
        const float safeWidth = width - static_cast<float>(view.safeRight) - safeLeft;
        const float safeHeight = height - static_cast<float>(view.safeTop) - safeBottom;
        const float right = safeLeft + safeWidth;
        const float gap = Pixel(.026 * height);
        const float pointScale = std::max(.01f, view.pixelsPerPoint);
        const float pointsPerInch = static_cast<float>(view.handsetPixelsPerInch) / pointScale;
        const float baseText = view.handheld ? .18f * pointsPerInch * pointScale : 18.f * height / 1080.f;
        const float requested = baseText * std::clamp(textPercent, 100, 200) / 100.f / 9.f;
        float fit = std::min({.85f * height / HeightDots, (safeHeight - gap) / HeightDots, .92f * safeWidth / WidthDots});
        if (!view.handheld)
        {
            const float unit = std::sqrt(width / 1920.f * (height / 1080.f));
            const float tall = (safeHeight - gap - 3.f) / (HeightDots * (1.f + BelowGlass / 3.f));
            const float room = right - std::ceil(width * .5f + 20.f * unit) - 3.f;
            const float wide = room / (HeightDots * (EdgeGap + BodyRight + BodyLeft));
            fit = std::min({fit, tall, wide});
        }
        else if (view.capBodyToHalf)
        {
            const float room = right - width * .5f - 1.5f;
            const float dots = WidthDots * .5f + HeightDots * BodyLeft;
            fit = std::min(fit, std::floor(HeightDots * room / dots) / HeightDots);
        }

        const int typeScale = textPercent > 100 && requested > TextStepGrowth * fit ? 2 : 1;
        float dot = std::max(1.f, std::min(requested, fit));
        if (cjk && !view.handheld) dot = std::max(dot, std::min(2.f, fit));
        const float glassWidth = Pixel(WidthDots * static_cast<double>(dot));
        const float glassHeight = Pixel(HeightDots * static_cast<double>(dot));
        float left, bottom = Pixel(safeBottom + gap);
        if (view.handheld)
        {
            left = Pixel(right - glassWidth);
            const float glassLeft = left / pointScale, glassRight = (left + glassWidth) / pointScale;
            const float corner = view.bottomRightCornerPoints;
            float lift = 0.f;
            if (corner > 16.f)
            {
                const float dx = glassRight - (width / pointScale - corner);
                const float dy = corner - bottom / pointScale;
                const float room = corner - 16.f;
                if (dx > 0.f && dy > 0.f && dx * dx + dy * dy > room * room) lift = corner;
            }
            // Live platform data travels with this value; portable callers may borrow stable fixtures.
            const auto cutouts = view.ownedCutoutCount > 0
                ? std::span<const GlassCutout>(view.ownedCutouts).first(
                    std::min(static_cast<std::size_t>(view.ownedCutoutCount), view.ownedCutouts.size()))
                : view.cutouts;
            for (const auto& cutout : cutouts)
            {
                const float top = cutout.top + 12.f;
                if (cutout.right + 12.f > glassLeft && cutout.left - 12.f < glassRight &&
                    top <= height / pointScale * .5f)
                    lift = std::max(lift, top);
            }
            if (lift > 0.f) bottom = std::max(bottom, std::ceil(lift * pointScale));
        }
        else
        {
            const float ratio = glassWidth / std::max(1.f, glassHeight) / .75f;
            const float stretch = std::clamp(ratio, 1.f / 1.12f, 1.12f);
            const float viewHeight = std::max(1.f, height);
            const float panelHeight = std::clamp(std::max(glassHeight, glassWidth / (.75f * stretch)),
                .05f * viewHeight, 1.6f * viewHeight);
            left = Pixel(right - EdgeGap * glassHeight - BodyRight * panelHeight * stretch - glassWidth * .5);
            bottom = Pixel(safeBottom + BelowGlass * glassHeight / 3.);
        }
        return {{left, bottom, glassWidth, glassHeight}, requested, fit, dot, typeScale};
    }

    inline GlassPlacement PlaceGlass(const GlassViewport& view)
    {
        return MeasureGlass(view).glass;
    }

    struct GlassTextSteps final
    {
        std::array<int, TextPercents.size()> values{};
        int count = 0, doubleTypeFrom = 0;

        // The menu lists LARGE once, stored as 200 regardless of this display's first doubled step.
        int IndexFor(int textPercent) const
        {
            if (doubleTypeFrom > 0 && textPercent >= doubleTypeFrom) return count - 1;
            const int singles = count - (doubleTypeFrom > 0 ? 1 : 0);
            int index = 0;
            for (int i = 1; i < singles && values[i] <= textPercent; ++i) index = i;
            return index;
        }
    };

    // FrontRoomsPhoneView.TextSteps and FrontRoomsSettingsMenu.ReadPhoneSteps.
    inline GlassTextSteps TextSizeSteps(const GlassViewport& view, bool cjk = false)
    {
        GlassTextSteps steps;
        float last = -1.f;
        for (const int percent : TextPercents)
        {
            const auto metrics = MeasureGlass(view, percent, cjk);
            if (metrics.typeScale == 2)
            {
                steps.doubleTypeFrom = percent;
                steps.values[steps.count++] = TextPercents.back();
                break;
            }
            if (last > 0.f && metrics.dotPixels < last * TextStepGrowth) continue;
            steps.values[steps.count++] = percent;
            last = metrics.dotPixels;
        }
        return steps;
    }

    inline float Jerk(float x) { x = Unit(x); return x * x * x * (10.f + x * (6.f * x - 15.f)); }

    inline float KeyAside(float time)
    {
        if (time <= 0.f) return 0.f;
        if (time >= KeyAsideSeconds) return 1.f;
        return Unit(Jerk(.45f * time / KeyAsideSeconds) / Jerk(.45f));
    }

    inline float KeyBack(float time)
    {
        if (time <= 0.f) return 0.f;
        if (time >= KeyBackSeconds) return 1.f;
        return Unit((Jerk(1.f - .45f + .45f * time / KeyBackSeconds) - (1.f - Jerk(.45f))) / Jerk(.45f));
    }

    inline float ReduceKey(float time)
    {
        const float u = Unit(time / ReduceKeySeconds);
        return u * u * (3.f - 2.f * u);
    }

    enum class Curve { None, Out, In, KeyAside, KeyBack, ReduceAside, ReduceBack };

    struct Completion
    {
        Curve kind = Curve::None;
        float at = 0.f;
        float a0 = 0.f;
        float speed = 0.f;

        bool Running() const { return kind != Curve::None; }
        bool TowardRaised() const { return kind == Curve::In || kind == Curve::KeyBack || kind == Curve::ReduceBack; }
    };

    inline Completion Toward(bool raised, float lift, float liftVelocity, float now)
    {
        return {raised ? Curve::In : Curve::Out, now, 1.f - Unit(lift), std::max(0.f, raised ? liftVelocity : -liftVelocity)};
    }

    inline Completion Key(bool raised, bool reduce, float at)
    {
        return {raised ? (reduce ? Curve::ReduceBack : Curve::KeyBack) : (reduce ? Curve::ReduceAside : Curve::KeyAside),
            at, raised ? 1.f : 0.f, 0.f};
    }

    inline float Out(float a0, float speed, float time, bool& done)
    {
        a0 = Unit(a0);
        speed = std::max(0.f, speed);
        const float endSpeed = std::max(speed, 6.77f);
        const float span = 2.f * (1.f - a0) / (speed + endSpeed);
        done = !(span > 0.f) || time >= span;
        if (done) return 1.f;
        const float t = std::max(0.f, time);
        return Unit(a0 + speed * t + (endSpeed - speed) * t * t / (2.f * span));
    }

    inline float In(float a0, float speed, float time, bool& done)
    {
        a0 = Unit(a0);
        done = a0 <= 1e-6f;
        if (done) return 0.f;
        speed = std::max(0.f, speed);
        float span = std::clamp(.35f * std::sqrt(a0), .12f, .35f);
        float v = speed * span / a0;
        if (v > 2.5f)
        {
            span = 2.5f * a0 / speed;
            v = 2.5f;
        }
        const float t = std::max(0.f, time) / span;
        done = t >= 1.f;
        if (done) return 0.f;
        const float t2 = t * t;
        const float t3 = t2 * t;
        return Unit(a0 * (1.f - v * t + (6.f * v - 10.f) * t3 +
            (15.f - 8.f * v) * t3 * t + (3.f * v - 6.f) * t3 * t2));
    }

    inline float Step(Completion& c, float now)
    {
        const float t = now - c.at;
        bool done = false;
        float lift = 0.f;
        switch (c.kind)
        {
        case Curve::Out: lift = 1.f - Out(c.a0, c.speed, t, done); break;
        case Curve::In: lift = 1.f - In(c.a0, c.speed, t, done); break;
        case Curve::KeyAside: done = t >= KeyAsideSeconds; lift = 1.f - KeyAside(t); break;
        case Curve::KeyBack: done = t >= KeyBackSeconds; lift = KeyBack(t); break;
        case Curve::ReduceAside: done = t >= ReduceKeySeconds; lift = 1.f - ReduceKey(t); break;
        case Curve::ReduceBack: done = t >= ReduceKeySeconds; lift = ReduceKey(t); break;
        case Curve::None: return 0.f;
        }
        if (done)
        {
            lift = c.TowardRaised() ? 1.f : 0.f;
            c.kind = Curve::None;
        }
        return Unit(lift);
    }

    struct Input
    {
        float now = 0.f, lift = 0.f, liftVelocity = 0.f, keyAsideAt = 0.f;
        float driveValue = 0.f, driveEndVelocity = 0.f;
        bool raised = false, docked = false, live = false, reduce = false;
        bool driven = false, driveHeld = false, driveEnded = false;
    };

    struct Output { float lift = 0.f; bool held = false, settled = false; };

    struct Motion
    {
        Completion completion;
        int repairs = 0;
        bool wasRaised = false, fromDrive = false;

        Output Tick(const Input& input)
        {
            const float rest = input.raised ? 1.f : 0.f;
            float lift = Unit(input.lift);
            if (input.docked)
            {
                completion = {};
                lift = 0.f;
            }
            else if (input.driven)
            {
                completion = {};
                lift = Unit(input.driveValue);
            }
            else
            {
                const bool switched = input.raised != wasRaised;
                if (input.driveEnded || switched)
                {
                    const bool fromRest = !input.driveEnded && !completion.Running() && lift == (wasRaised ? 1.f : 0.f);
                    completion = switched && fromRest ?
                        Key(input.raised, input.reduce, input.raised ? input.now : input.keyAsideAt) :
                        Toward(input.raised, lift, input.driveEnded ? input.driveEndVelocity : input.liftVelocity, input.now);
                    fromDrive = input.driveEnded;
                }
                else if (!completion.Running() && lift != rest)
                {
                    ++repairs;
                    completion = Toward(input.raised, lift, 0.f, input.now);
                    fromDrive = true;
                }
                if (completion.Running())
                {
                    if (fromDrive && !input.live)
                    {
                        completion = {};
                        lift = rest;
                    }
                    else lift = Step(completion, input.now);
                }
            }
            wasRaised = input.raised;
            return {lift, !input.docked && input.driven && input.driveHeld, !input.driven && !completion.Running() && lift == rest};
        }
    };

    struct SwingPose
    {
        float pitch = 0.f, yaw = 0.f, roll = 0.f;
        float dropShare = 0.f, retreatMetres = 0.f;
    };

    // FrontRoomsPhoneBody.cs, default A78 Swing about the LCD's centre.
    inline SwingPose Swing(float aside, bool reduceMotion)
    {
        if (aside <= .12f || reduceMotion) return {};
        const float r = Unit((aside - .12f) / (1.f - .12f));
        const float turn = std::pow(r, 1.6f);
        const float lead = std::pow(r, 1.3f);
        return {16.f * turn, 34.f * turn, -5.f * lead, .12f * r * r, .10f * lead};
    }

    inline float Registration(float weight, bool movingAside)
    {
        return Unit(weight + (movingAside ? -1.f : 1.f) / 3.f);
    }

    inline double RightTravel(double viewWidth, double bodyLeft, double bodyWidth)
    {
        return std::max(0., viewWidth - bodyLeft + .03 * bodyWidth);
    }
}
