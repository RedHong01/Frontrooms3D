#pragma once

#include "FrontRoomsPoolRingRuntime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>

namespace frontrooms::migration::pool_planar {

// World axes and metres follow Unity: x east, y up, z north. Camera space looks down -z.
using Point = pool_rings::Position;
inline constexpr float Overscan = 1.15f;
inline constexpr float ClipOffset = .005f;

enum class Tier { Probe, High, Ultra };

struct Bounds { Point min, max; };

struct Body {
    float waterY;
    Bounds rendererBounds, roomBounds;
    bool enabled, active, inFrustum, refracts;
};

struct FrameSelection {
    std::array<int, 2> heights{};
    std::size_t count = 0;
    bool refracts = false;

    std::span<const int> Picked() const { return {heights.data(), count}; }
};

struct RenderSize { int width, height; };
struct Rect { float minX, minY, maxX, maxY; };
struct Frustum { float left, bottom, right, top, nearPlane, farPlane; };
struct Projected { float x, y, w; };
struct Pose { Point eye, forward, up; };
using Matrix = std::array<std::array<float, 4>, 4>;

inline int RoundEven(float value) {
    const int lower = static_cast<int>(std::floor(value));
    const float fraction = value - static_cast<float>(lower);
    return lower + (fraction > .5f || (fraction == .5f && lower % 2 != 0));
}

inline int HeightKey(float y) { return RoundEven(y * 1000.f); }
inline float PlaneHeight(int key) { return static_cast<float>(key) / 1000.f; }

inline float Distance(Point a, Point b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

inline float DistanceToBounds(Point eye, const Bounds& bounds) {
    const Point nearest{std::clamp(eye.x, bounds.min.x, bounds.max.x),
        std::clamp(eye.y, bounds.min.y, bounds.max.y), std::clamp(eye.z, bounds.min.z, bounds.max.z)};
    return Distance(eye, nearest);
}

// Input is the active source registration budget (at most 12 Scene 4 water bodies).
inline FrameSelection Select(std::span<const Body> bodies, Point eye, Tier tier) {
    FrameSelection frame;
    if (tier == Tier::Probe) return frame;
    struct HeightScore { int key; float distance; };
    std::array<HeightScore, pool_rings::BodyLimit> scores{};
    std::size_t count = 0;
    for (const Body& body : bodies.first(std::min(bodies.size(), scores.size()))) {
        if (!body.enabled || !body.active || eye.y <= body.waterY + .01f || !body.inFrustum) continue;
        const int key = HeightKey(body.waterY);
        const float distance = DistanceToBounds(eye, body.rendererBounds);
        const auto existing = std::find_if(scores.begin(), scores.begin() + count,
            [key](const HeightScore& score) { return score.key == key; });
        if (existing == scores.begin() + count) scores[count++] = {key, distance};
        else existing->distance = std::min(existing->distance, distance);
        frame.refracts |= body.refracts;
    }
    frame.count = std::min(count, tier == Tier::Ultra ? std::size_t{2} : std::size_t{1});
    // Unity's distance-only List.Sort preserves insertion order for the at-most-12 height groups.
    for (std::size_t i = 0; i < frame.count; ++i) {
        auto closest = std::min_element(scores.begin(), scores.begin() + count,
            [](const HeightScore& a, const HeightScore& b) { return a.distance < b.distance; });
        frame.heights[i] = closest->key;
        closest->distance = std::numeric_limits<float>::infinity();
    }
    return frame;
}

inline float Scale(Tier tier, int rows) {
    if (tier == Tier::Probe) return 0.f;
    return tier == Tier::Ultra ? .5f : (rows > 1440 ? .25f : 1.f / 3.f);
}

inline RenderSize TargetSize(Tier tier, int width, int height) {
    const float scale = Scale(tier, height);
    if (scale <= 0.f) return {};
    return {std::max(64, RoundEven(static_cast<float>(width) * scale * Overscan)),
        std::max(64, RoundEven(static_cast<float>(height) * scale * Overscan))};
}

inline bool NeedsCapture(Tier tier, int frame, int lastRendered, bool valid) {
    return tier == Tier::Ultra || (tier == Tier::High && (!valid || frame < lastRendered || frame - lastRendered >= 2));
}

inline bool Expired(bool picked, int frame, int lastRendered) { return !picked && frame - lastRendered > 120; }

inline Pose Mirror(Pose viewer, float y) {
    return {{viewer.eye.x, 2.f * y - viewer.eye.y, viewer.eye.z},
        {viewer.forward.x, -viewer.forward.y, viewer.forward.z}, {-viewer.up.x, viewer.up.y, -viewer.up.z}};
}

inline float FarFor(std::span<const Body> bodies, int key, Point mirrorEye, Tier tier, float viewerFar) {
    float far = 0.f;
    for (const Body& body : bodies) {
        if (HeightKey(body.waterY) != key) continue;
        const Bounds& box = body.roomBounds;
        for (int i = 0; i < 8; ++i) {
            const Point corner{(i & 1) == 0 ? box.min.x : box.max.x,
                (i & 2) == 0 ? box.min.y : box.max.y, (i & 4) == 0 ? box.min.z : box.max.z};
            far = std::max(far, Distance(mirrorEye, corner));
        }
    }
    return std::min({viewerFar, far + 2.f, tier == Tier::Ultra ? 60.f : 40.f});
}

// The caller evaluates the actual viewer frustum and supplies its projection with up-positive NDC.
template <class WorldToView, class Projection>
Rect WaterRect(std::span<const Body> bodies, int key, float nearPlane, float scale,
               WorldToView worldToView, Projection project) {
    const float y = PlaneHeight(key);
    constexpr float High = std::numeric_limits<float>::max();
    Rect rect{High, High, -High, -High};
    auto include = [&](Point p) {
        const Projected h = project(p);
        if (h.w <= 1.e-5f) return;
        const float x = h.x / h.w, screenY = h.y / h.w;
        rect.minX = std::min(rect.minX, x);
        rect.maxX = std::max(rect.maxX, x);
        rect.minY = std::min(rect.minY, screenY);
        rect.maxY = std::max(rect.maxY, screenY);
    };

    for (const Body& body : bodies) {
        if (HeightKey(body.waterY) != key || !body.enabled || !body.inFrustum) continue;
        const Bounds& box = body.rendererBounds;
        const std::array<Point, 4> quad = {worldToView(Point{box.min.x, y, box.min.z}),
            worldToView(Point{box.max.x, y, box.min.z}), worldToView(Point{box.max.x, y, box.max.z}),
            worldToView(Point{box.min.x, y, box.max.z})};
        for (int i = 0; i < 4; ++i) {
            const Point a = quad[i], b = quad[(i + 1) & 3];
            const float da = -a.z - nearPlane, db = -b.z - nearPlane;
            if (da >= 0.f) include(a);
            if ((da >= 0.f) != (db >= 0.f)) {
                const float t = da / (da - db);
                include({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t});
            }
        }
    }

    rect.minX = std::max(rect.minX, -1.f);
    rect.minY = std::max(rect.minY, -1.f);
    rect.maxX = std::min(rect.maxX, 1.f);
    rect.maxY = std::min(rect.maxY, 1.f);
    if (rect.minX >= rect.maxX || rect.minY >= rect.maxY) return {-Overscan, -Overscan, Overscan, Overscan};
    const float minHalf = std::min(scale * Overscan, Overscan);
    const float cx = (rect.minX + rect.maxX) * .5f, cy = (rect.minY + rect.maxY) * .5f;
    const float hx = std::max((rect.maxX - rect.minX) * .5f * Overscan + .05f, minHalf);
    const float hy = std::max((rect.maxY - rect.minY) * .5f * Overscan + .05f, minHalf);
    return {std::max(cx - hx, -Overscan), std::max(cy - hy, -Overscan),
        std::min(cx + hx, Overscan), std::min(cy + hy, Overscan)};
}

inline Frustum CaptureFrustum(Rect rect, float verticalFovRadians, float aspect, float nearPlane, float farPlane) {
    const float ty = std::tan(verticalFovRadians * .5f) * nearPlane;
    const float tx = ty * aspect;
    return {rect.minX * tx, -rect.maxY * ty, rect.maxX * tx, -rect.minY * ty, nearPlane, farPlane};
}


// Unity's camera-space convention here is -Z forward and [-1,1] depth. Unreal's adapter
// must convert the basis and take (w - z) / 2 for reversed [0,1] device depth.
inline Matrix ObliqueCapture(Frustum f, Point clipPoint, Point clipNormal) {
    const float x = 2.f * f.nearPlane / (f.right - f.left);
    const float y = 2.f * f.nearPlane / (f.top - f.bottom);
    const float shiftX = (f.right + f.left) / (f.right - f.left);
    const float shiftY = (f.top + f.bottom) / (f.top - f.bottom);
    const float bias = -(clipPoint.x * clipNormal.x + clipPoint.y * clipNormal.y + clipPoint.z * clipNormal.z);
    const float qx = ((clipNormal.x >= 0.f ? 1.f : -1.f) + shiftX) / x;
    const float qy = ((clipNormal.y >= 0.f ? 1.f : -1.f) + shiftY) / y;
    const float scale = 2.f / (clipNormal.x * qx + clipNormal.y * qy - clipNormal.z + bias / f.farPlane);
    return {{{x, 0.f, shiftX, 0.f}, {0.f, y, shiftY, 0.f},
        {clipNormal.x * scale, clipNormal.y * scale, clipNormal.z * scale + 1.f, bias * scale},
        {0.f, 0.f, -1.f, 0.f}}};
}

}
