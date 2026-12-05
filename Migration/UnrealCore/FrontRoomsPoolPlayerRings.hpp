#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>

namespace frontrooms::migration::pool_rings {

// Unity world axes and metres. Rectangles arrive in FrontRoomsWaterSurface registration order.
struct Position final {
    float x, y, z;
};

struct WaterBody final {
    std::int32_t id;
    float minX, minZ, maxX, maxZ, surfaceY;
};

enum class Kind : std::uint8_t { Footstep = 1, Wade = 2 };

struct Emission final {
    Kind kind;
    std::int32_t waterId;
    Position point;
    float born, strength;
    float volume, radius, splashRadius, splashShare, life, agitation;
};

// Scene 4's default U1 player contact and Spawn hooks from FrontRoomsWaterRings.cs.
// The caller supplies the last published ripple clock, as Unity reports the body before rendering updates it.
class PlayerContact final {
public:
    std::optional<Emission> Report(Position feet, float clock, std::span<const WaterBody> waters,
                                   bool reduceMotion, float bodyRadius = .3f) {
        const auto* water = At(waters, feet, .05f);
        if (!mover.seen || !water || reduceMotion) {
            mover.seen = true;
            mover.inWater = water != nullptr;
            mover.last = feet;
            mover.distance = 0.f;
            mover.lastTime = clock;
            mover.idle = 0.f;
            return std::nullopt;
        }

        const float depth = water->surfaceY - feet.y;
        const float dx = feet.x - mover.last.x;
        const float dz = feet.z - mover.last.z;
        const float dt = std::max(clock - mover.lastTime, 1e-4f);
        const float distance = std::sqrt(dx * dx + dz * dz);
        if (distance > 2.f) {
            mover.last = feet;
            mover.lastTime = clock;
            return std::nullopt;
        }

        const float speed = distance / dt;
        const float dirX = distance > 1e-5f ? dx / distance : 0.f;
        const float dirZ = distance > 1e-5f ? dz / distance : 0.f;
        const float scale = std::clamp(bodyRadius / .25f, .5f, 2.f);
        const bool shallow = depth < .45f;
        const auto kind = shallow ? Kind::Footstep : Kind::Wade;
        std::optional<Emission> event;
        mover.distance += distance;
        if (!mover.inWater && depth > .02f) {
            event = Spawn(waters, kind, feet, clock, 1.2f * scale);
            mover.distance = 0.f;
        } else if (speed > .15f) {
            mover.idle = 0.f;
            const float pace = std::clamp(speed / 1.4f, .4f, 1.8f);
            if (shallow && mover.distance >= .7f) {
                mover.otherFoot = !mover.otherFoot;
                const float lateral = mover.otherFoot ? .1f : -.1f;
                const Position foot{feet.x - dirZ * lateral, feet.y, feet.z + dirX * lateral};
                event = Spawn(waters, kind, foot, clock, pace * scale * std::clamp(depth / .06f + .3f, 0.f, 1.f));
                mover.distance = 0.f;
            } else if (!shallow && mover.distance >= .3f) {
                const float ahead = bodyRadius * .6f;
                const Position point{feet.x + dirX * ahead, feet.y, feet.z + dirZ * ahead};
                event = Spawn(waters, kind, point, clock, pace * scale);
                mover.distance = 0.f;
            }
        } else {
            mover.idle += dt;
            // The original draws a new threshold on every idle report, even when no ripple is emitted.
            if (mover.idle > 1.5f + 1.5f * NextIdleRandom()) {
                event = Spawn(waters, kind, feet, clock, .15f * scale);
                mover.idle = 0.f;
            }
        }
        mover.inWater = true;
        mover.last = feet;
        mover.lastTime = clock;
        return event;
    }

    // FrontRoomsWaterRings.Clear resets movers but keeps the process's random sequence.
    void ClearContact() { mover = {}; }

private:
    struct Mover final {
        Position last{};
        float distance{}, lastTime{}, idle{};
        bool seen{}, inWater{}, otherFoot{};
    };

    static const WaterBody* At(std::span<const WaterBody> waters, Position point, float above) {
        for (const auto& water : waters) {
            if (point.x >= water.minX && point.x < water.maxX && point.z >= water.minZ && point.z < water.maxZ &&
                point.y <= water.surfaceY + above) return &water;
        }
        return nullptr;
    }

    static std::optional<Emission> Spawn(std::span<const WaterBody> waters, Kind kind, Position point, float clock,
                                         float strength) {
        if (strength <= 0.f) return std::nullopt;
        // The offset foot or wake can land in a different rectangle than the player, or on dry ground.
        const auto* water = At(waters, point, 2.5f);
        if (!water) return std::nullopt;
        const float agitation = std::min(strength, 2.f);
        if (kind == Kind::Footstep)
            return Emission{kind, water->id, point, clock, strength, 2.965e-4f * strength, .04f, .008f, .25f, 7.f, .6f * agitation};
        return Emission{kind, water->id, point, clock, strength, 1.010e-2f * strength, .18f, .02f, .04f, 6.f, .8f * agitation};
    }

    float NextIdleRandom() {
        idleRandom ^= idleRandom << 13;
        idleRandom ^= idleRandom >> 17;
        idleRandom ^= idleRandom << 5;
        return static_cast<float>(idleRandom & 0xFFFFFFu) / 16777216.f;
    }

    Mover mover;
    std::uint32_t idleRandom{2463534242u};
};

} // namespace frontrooms::migration::pool_rings
