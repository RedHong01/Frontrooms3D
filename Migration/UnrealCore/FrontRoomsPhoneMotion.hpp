#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::phoneMotion
{
    // FrontRoomsPhoneGesture.cs, MS 1.4/1.5 and section 2.
    inline constexpr float KeyAsideSeconds = .30f, KeyBackSeconds = .35f, ReduceKeySeconds = .20f;
    inline constexpr float ScreenOffSeconds = .10f;
    inline constexpr float WakeFromAside = .15f, RedarkAside = .04f;

    inline float Unit(float value) { return std::clamp(value, 0.f, 1.f); }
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
