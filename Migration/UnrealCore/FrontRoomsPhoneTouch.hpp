#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace frontrooms::migration::phoneTouch
{
    // Coordinates are display points with a bottom-left origin, as in FrontRoomsTouchControls.
    struct Point
    {
        float x = 0.f, y = 0.f;
        Point operator-(Point rhs) const { return {x - rhs.x, y - rhs.y}; }
        float Magnitude() const { return std::sqrt(x * x + y * y); }
    };

    struct Rect
    {
        float left = 0.f, bottom = 0.f, right = 0.f, top = 0.f;
        bool Contains(Point p) const
        {
            return p.x >= left && p.x < right && p.y >= bottom && p.y < top;
        }
    };

    enum class Region { None, Plan, Glass, Margin, Plastic, Cue };
    enum class Verdict { Pending, Push, BringBack, Theirs, Look };
    enum class BandKind { Play, Dock, CloseUp };

    inline constexpr float PushCone = 40.f, ListCone = 30.f, PlasticSlop = 8.f, BandSlop = 8.f;
    inline constexpr float VelocityWindow = .08f, DeliberateWindow = .06f;

    inline bool InCone(Point d, float sign, float degrees)
    {
        constexpr float RadToDeg = 57.29577951308232f;
        return d.x * sign > 0.f && std::atan2(std::abs(d.y), std::abs(d.x)) * RadToDeg <= degrees;
    }

    inline Verdict ClassifyUp(Region region, Point d, float age, float slop, float recentSpeed, float cone, bool company)
    {
        if (region == Region::None || region == Region::Plan) return Verdict::Theirs;
        if (company) return region == Region::Glass || region == Region::Margin ? Verdict::Theirs : Verdict::Look;
        if (d.Magnitude() < slop) return Verdict::Pending;
        const bool outward = InCone(d, 1.f, cone);
        if (outward && age <= .25f) return Verdict::Push;
        if (region == Region::Plastic) return Verdict::Look;
        if (outward && recentSpeed >= 90.f) return Verdict::Push;
        return region == Region::Cue ? Verdict::Look : Verdict::Theirs;
    }

    inline Verdict ClassifyBand(Point d, float age, float sinceLookLift, float lookLiftSpeed, bool lookHeld)
    {
        if (lookHeld || (sinceLookLift >= 0.f && sinceLookLift <= .4f && lookLiftSpeed <= -100.f)) return Verdict::Look;
        if (d.Magnitude() < BandSlop) return Verdict::Pending;
        return age <= .25f && InCone(d, -1.f, PushCone) ? Verdict::BringBack : Verdict::Look;
    }

    inline float CommitPoint(float travelPoints)
    {
        return travelPoints > 0.f ? std::min(.35f * travelPoints, 110.f) : 110.f;
    }

    inline float FlickSpeed(float travelPoints)
    {
        return travelPoints > 0.f ? std::min(.8f * travelPoints, 300.f) : 300.f;
    }

    inline bool EdgeCommit(float travel, float edgeRoom)
    {
        return edgeRoom <= 8.f && travel >= 24.f;
    }

    struct Decision { bool commit = false, cancelled = false; };

    inline Decision Release(float travel, float speedToward, float travelPoints, float edgeRoom, bool setAside)
    {
        const float flick = FlickSpeed(travelPoints);
        if (speedToward <= -flick) return {false, true};
        return {travel >= CommitPoint(travelPoints) || speedToward >= flick || (setAside && EdgeCommit(travel, edgeRoom)), false};
    }

    inline float DriveLift(float startLift, float travel, float slop, float travelPoints, bool setAside)
    {
        if (!(travelPoints > 0.f)) return std::clamp(startLift, 0.f, 1.f);
        const float p = std::max(0.f, travel - slop) / travelPoints;
        return std::clamp(setAside ? startLift - p : startLift + p, 0.f, 1.f);
    }

    struct Sample { float time, value; };

    inline float Slope(std::span<const Sample> samples, float since, float fallback = 0.f)
    {
        int n = 0;
        float st = 0.f, sv = 0.f;
        for (const auto& sample : samples)
        {
            if (sample.time < since) continue;
            ++n;
            st += sample.time;
            sv += sample.value;
        }
        if (n < 2) return fallback;
        const float meanTime = st / n, meanValue = sv / n;
        float numerator = 0.f, denominator = 0.f;
        for (const auto& sample : samples)
        {
            if (sample.time < since) continue;
            const float dt = sample.time - meanTime;
            numerator += dt * (sample.value - meanValue);
            denominator += dt * dt;
        }
        return denominator > 1e-9f ? numerator / denominator : 0.f;
    }

    // FrontRoomsTouchControls.SpeedTrace includes the event at the gap's floating-point edge.
    template<std::size_t Capacity = 32>
    class Trace
    {
    public:
        void Clear() { head = count = 0; }
        void Add(float time, float value)
        {
            samples[head] = {time, value};
            head = (head + 1) % samples.size();
            count = std::min(count + 1, samples.size());
        }
        float Speed(float now, float window, float fallback = 0.f, bool touchEventTolerance = true) const
        {
            const float since = now - window - (touchEventTolerance ? 1e-4f : 0.f);
            return Slope(std::span<const Sample>(samples.data(), count), since, fallback);
        }

    private:
        std::array<Sample, Capacity> samples{};
        std::size_t head = 0, count = 0;
    };

    struct BandLayout
    {
        Point frame;
        float safeBottom = 0.f, topBandBottom = 0.f;
        float pauseCenterY = 0.f, pauseHitSize = 0.f;
        float bottomRightRadius = 0.f, topRightRadius = 0.f;
        std::span<const Rect> cutouts;
    };

    inline float CornerKeep(float radius)
    {
        return radius > 0.f ? radius * (1.f - 1.f / std::sqrt(2.f)) : 0.f;
    }

    inline Rect Band(const BandLayout& layout)
    {
        const float left = layout.frame.x - 30.f;
        const float middle = layout.frame.y * .5f;
        float bottom = std::max(std::max(layout.safeBottom, 20.f) + 8.f, CornerKeep(layout.bottomRightRadius));
        for (const auto& cutout : layout.cutouts)
            if (cutout.right + 12.f > left && cutout.top + 12.f <= middle)
                bottom = std::max(bottom, cutout.top + 12.f);
        const float pause = layout.pauseCenterY - layout.pauseHitSize * .5f - 8.f;
        const float top = std::min(layout.topBandBottom, std::min(pause, layout.frame.y - CornerKeep(layout.topRightRadius)));
        return {left, bottom, layout.frame.x, std::max(bottom, top)};
    }
}
