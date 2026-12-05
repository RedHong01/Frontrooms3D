#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration {

struct GlassMotionVector final {
    float x = 0.f, y = 0.f, z = 0.f;

    GlassMotionVector operator+(GlassMotionVector other) const { return {x + other.x, y + other.y, z + other.z}; }
    GlassMotionVector operator*(float factor) const { return {x * factor, y * factor, z * factor}; }
    float Length() const { return std::sqrt(x * x + y * y + z * z); }
    GlassMotionVector Unit() const {
        const float length = Length();
        return length > 1.e-5f ? *this * (1.f / length) : GlassMotionVector{};
    }
};

inline GlassMotionVector Cross(GlassMotionVector a, GlassMotionVector b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct GlassShardLaunch final {
    static constexpr float ObjectStop = .050f;
    float seconds = 0.f;
    GlassMotionVector velocity, spin;
    bool backward = false;
};

// The independent keyed roll used by the authored per-shard launch rules in
// FrontRoomsGlassDebrisWorld.PlanRelease and FrontRoomsGlassFractureMeshes.Rand01.
inline float GlassLookRoll(std::uint32_t seed, unsigned salt, unsigned a, unsigned b = 0) {
    std::uint64_t z = std::uint64_t(seed) * 0x9E3779B97F4A7C15ull ^
        std::uint64_t(salt) * 0xC2B2AE3D27D4EB4Full ^
        std::uint64_t(a) * 0x165667B19E3779F9ull ^
        std::uint64_t(b) * 0x27D4EB2F165667C5ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<float>(static_cast<double>(z >> 11) * (1.0 / 9007199254740992.0));
}

inline GlassShardLaunch PlanGlassShard(std::uint32_t seed, unsigned id, int wave,
    float centroidX, float centroidY, float impactX, float impactY, float squareMetres,
    float releaseMilliseconds, float releaseSpeed, int side, GlassMotionVector strike)
{
    GlassShardLaunch result;
    wave = std::clamp(wave, 0, 2);
    const float area = squareMetres * 1.e4f;
    constexpr float Backward[] = {.06f, .22f, .48f};
    const float share = Backward[wave] * (area > 80.f ? .1f : area > 25.f ? .5f : 1.4f);
    result.backward = GlassLookRoll(seed, 151, id) < std::min(.7f, share);
    result.seconds = GlassShardLaunch::ObjectStop + releaseMilliseconds * .001f;
    const GlassMotionVector radial = GlassMotionVector{centroidX - impactX, centroidY - impactY, 0}.Unit();
    const float sign = side >= 0 ? 1.f : -1.f;
    if (result.backward) {
        const float speed = .15f + .35f * GlassLookRoll(seed, 154, id);
        result.velocity = GlassMotionVector{radial.x * .15f, radial.y * .15f + .05f, -sign}.Unit() * speed;
    } else {
        const float speed = std::max(releaseSpeed, .12f + .23f * GlassLookRoll(seed, 152, id, 1));
        const float spread = .18f * (.6f + .8f * GlassLookRoll(seed, 153, id));
        const float sweep = wave == 0 ? .05f : 0.f;
        result.velocity = GlassMotionVector{radial.x * spread + strike.x * sweep,
            radial.y * spread + strike.y * sweep, sign}.Unit() * speed;
    }
    const auto axis = GlassMotionVector{GlassLookRoll(seed, 155, id) - .5f,
        GlassLookRoll(seed, 155, id, 1) - .5f, (GlassLookRoll(seed, 155, id, 2) - .5f) * .4f}.Unit();
    result.spin = axis * ((1.5f + 5.5f * GlassLookRoll(seed, 156, id))
        * std::clamp(result.velocity.Length() / 1.5f, .25f, 1.4f));

    const float toLeft = centroidX + .6835f, toRight = .6835f - centroidX;
    const float toBottom = centroidY + .8085f, toTop = .8085f - centroidY;
    const float closest = std::min({toLeft, toRight, toBottom, toTop});
    if (closest < .15f) {
        const GlassMotionVector edge = closest == toLeft ? GlassMotionVector{-1, 0, 0} :
            closest == toRight ? GlassMotionVector{1, 0, 0} :
            closest == toBottom ? GlassMotionVector{0, -1, 0} : GlassMotionVector{0, 1, 0};
        result.spin = result.spin + Cross({0, 0, result.velocity.z >= 0.f ? 1.f : -1.f}, edge)
            * (std::abs(result.velocity.z) / std::max(.06f, closest) * .5f);
    }
    return result;
}

inline float SashDropSeconds(float riseMetres, float launchMetresPerSecond) {
    const float rise = std::max(0.f, riseMetres);
    return std::max(.05f, (launchMetresPerSecond + std::sqrt(launchMetresPerSecond * launchMetresPerSecond
        + 2.f * 9.81f * rise)) / 9.81f);
}

inline float SashDropBounce(float ageAfterContact, float dropMetres) {
    if (ageAfterContact < 0.f || ageAfterContact >= .1f) return 0.f;
    return std::sin(ageAfterContact * 31.4159265359f) * std::min(.008f, .08f * dropMetres);
}

}  // namespace frontrooms::migration
