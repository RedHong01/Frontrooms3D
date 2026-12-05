#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace frontrooms::migration::phoneHand {

struct Vector {
    float x = 0.f, y = 0.f, z = 0.f;
    constexpr Vector operator-(Vector b) const { return {x - b.x, y - b.y, z - b.z}; }
    constexpr Vector operator*(float b) const { return {x * b, y * b, z * b}; }
    constexpr float LengthSquared() const { return x*x + y*y + z*z; }
    constexpr float Dot(Vector b) const { return x*b.x + y*b.y + z*b.z; }
};

// Authored camera convention, in metres: X right, Y up, Z forward.
struct SwayInput {
    Vector eye, forward{0.f, 0.f, 1.f}, up{0.f, 1.f, 0.f};
    float yaw = 0.f, pitch = 0.f, seconds = 0.f;
    float glassWidth = 0.f, glassHeight = 0.f, pixelsPerMetre = 0.f;
    float cameraMotion = 1.f;
    bool drawn = false, panelReady = false;
};

struct SwaySample {
    Vector position, euler;
    float gate = 0.f, registeredWeight = 1.f;
    bool registered = true;

    constexpr Vector Position() const { return position * gate; }
    constexpr Vector Euler() const { return euler * gate; }
};

namespace detail {
    inline constexpr float Pi = std::numbers::pi_v<float>;
    constexpr float Limit01(float v) { return std::clamp(v, 0.f, 1.f); }
    constexpr float Lerp(float a, float b, float t) { return a + (b - a) * t; }
    inline float Repeat(float value, float length) {
        return std::clamp(value - std::floor(value / length) * length, 0.f, length);
    }
    inline float DeltaAngle(float current, float target) {
        const float delta = Repeat(target - current, 360.f);
        return delta > 180.f ? delta - 360.f : delta;
    }
    inline float Tanh(float x) {
        if (x > 9.f) return 1.f;
        if (x < -9.f) return -1.f;
        const float exp = std::exp(2.f * x);
        return (exp - 1.f) / (exp + 1.f);
    }
    inline float Approach(float from, float to, float seconds, float tau) {
        return Lerp(from, to, 1.f - std::exp(-seconds / tau));
    }
}

// FrontRoomsPhoneBody: Update's three-frame registration hand-off, then Pose's SwayStep.
class Sway {
public:
    SwaySample Step(const SwayInput& in) {
        using namespace detail;
        const float amount = in.drawn ? Limit01(in.cameraMotion) : 0.f;
        const float dt = std::max(0.f, in.seconds);
        if (dt > 0.f) {
            const float handover = 1.f / 3.f;
            current_.registeredWeight = current_.registered ? std::min(1.f, current_.registeredWeight + handover)
                                                            : std::max(0.f, current_.registeredWeight - handover);
        }
        if (!initialized_ || amount <= 0.f) {
            ResetPose(in, amount > 0.f);
            return current_;
        }
        if (dt > 0.f && !Integrate(in, dt)) return current_;

        viewYaw_ = in.yaw;
        viewPitch_ = in.pitch;
        const float turnYaw = Tanh(DeltaAngle(yaw_, in.yaw) / 15.f);
        const float turnPitch = Tanh(DeltaAngle(pitch_, in.pitch) / 15.f);
        const float halfSine = std::sin(phase_ * .5f);
        const float side = halfSine * envelope_;
        const float bob = Lerp(-std::cos(phase_), 2.f * std::abs(halfSine) - 1.f, .5f) * envelope_;
        const float sideShare = std::sqrt(std::max(0.f, 1.f - forwardShare_ * forwardShare_));
        const float bobAmp = .016f * (.4f + .6f * forwardShare_) * (1.f + .5f * runShare_);
        const float sideAmp = .006f * forwardShare_ + .014f * sideShare;
        const float rockAmp = .5f * forwardShare_ + sideShare;
        const auto g = in.glassHeight;
        current_.position = Vector{g * (-.026f * turnYaw + sideAmp * side), g * (.018f * turnPitch + bobAmp * bob), 0.f} * amount;
        current_.euler = Vector{-1.2f * turnPitch, -1.5f * turnYaw, 2.f * turnYaw - rockAmp * side} * amount;
        const float halfDiagonal = .5f * std::sqrt(in.glassWidth * in.glassWidth + g * g);
        const float angle = std::max(std::abs(current_.euler.x), std::max(std::abs(current_.euler.y), std::abs(current_.euler.z)));
        const float pixels = (std::max(std::abs(current_.position.x), std::abs(current_.position.y)) +
            angle * (Pi / 180.f) * halfDiagonal) * in.pixelsPerMetre;
        const bool within = pixels < .25f && angle < .05f;

        if (dt > 0.f) registeredFrames_ = within ? registeredFrames_ + 1 : 0;
        if (within && (current_.registered || registeredFrames_ >= 2)) {
            ResetPose(in, true);
            return current_;
        }
        current_.registered = false;
        if (dt > 0.f)
            current_.gate = current_.registeredWeight <= 0.f && in.panelReady ? std::min(1.f, current_.gate + dt / .1f) : 0.f;
        return current_;
    }

private:
    SwaySample current_;
    Vector eye_;
    bool initialized_ = false;
    int registeredFrames_ = 0;
    float yaw_ = 0.f, pitch_ = 0.f, yawVelocity_ = 0.f, pitchVelocity_ = 0.f, viewYaw_ = 0.f, viewPitch_ = 0.f;
    float envelope_ = 0.f, phase_ = 0.f, forwardShare_ = 1.f, runShare_ = 0.f;

    void ResetPose(const SwayInput& in, bool init) {
        initialized_ = init;
        yaw_ = viewYaw_ = in.yaw;
        pitch_ = viewPitch_ = in.pitch;
        yawVelocity_ = pitchVelocity_ = envelope_ = 0.f;
        eye_ = in.eye;
        current_.position = current_.euler = {};
        current_.gate = 0.f;
        current_.registered = true;
        registeredFrames_ = 0;
    }

    bool Integrate(const SwayInput& in, float dt) {
        using namespace detail;
        const float dYaw = DeltaAngle(viewYaw_, in.yaw), dPitch = DeltaAngle(viewPitch_, in.pitch);
        if (std::abs(DeltaAngle(yaw_, in.yaw)) > 120.f || std::abs(DeltaAngle(pitch_, in.pitch)) > 120.f ||
            std::abs(dYaw) > 45.f || std::abs(dPitch) > 45.f) {
            ResetPose(in, true);
            return false;
        }
        constexpr float Frequency = 16.f, Damping = .8f;
        const int substeps = static_cast<int>(std::clamp(std::ceil(dt * 120.f), 1.f, 12.f));
        const float h = dt / float(substeps);
        for (int i = 1; i <= substeps; ++i) {
            const float yc = viewYaw_ + dYaw * float(i) / float(substeps);
            const float pc = viewPitch_ + dPitch * float(i) / float(substeps);
            yawVelocity_ += (Frequency * Frequency * DeltaAngle(yaw_, yc) - 2.f * Damping * Frequency * yawVelocity_) * h;
            yaw_ += yawVelocity_ * h;
            pitchVelocity_ += (Frequency * Frequency * DeltaAngle(pitch_, pc) - 2.f * Damping * Frequency * pitchVelocity_) * h;
            pitch_ += pitchVelocity_ * h;
        }

        auto walked = in.eye - eye_;
        walked.y = 0.f;
        eye_ = in.eye;
        float distance = std::sqrt(walked.LengthSquared());
        if (distance > 1.f) distance = 0.f;
        const float speed = distance / dt;
        const float target = Limit01(speed / 1.44f);
        envelope_ = Approach(envelope_, target, dt, target > envelope_ ? .15f : .06f);
        auto ahead = in.forward;
        ahead.y = 0.f;
        if (ahead.LengthSquared() < 1e-6f) {
            ahead = in.up;
            ahead.y = 0.f;
        }
        const float aheadSquared = ahead.LengthSquared();
        float forward = forwardShare_;
        if (distance > 1e-5f && aheadSquared > 1e-6f)
            forward = std::abs((walked * (1.f / distance)).Dot(ahead * (1.f / std::sqrt(aheadSquared))));
        forwardShare_ = Approach(forwardShare_, forward, dt, .15f);
        runShare_ = Approach(runShare_, Limit01((speed - 1.44f) / (3.2f - 1.44f)), dt, .1f);
        phase_ = Repeat(phase_ + distance / Lerp(.62f, 1.1f, runShare_) * Pi * 2.f, Pi * 4.f);
        return true;
    }
};

// The held light follows FrontRoomsPhoneBody.ScreenLightRules and FrontRoomsPhoneLcd.Tick.
// Warning and dead-panel rendering are applied by the presenter after this base light.
struct BacklightInput {
    float seconds = 0.f, lift = 0.f;
    bool drawn = false, wanted = false, dead = false;
    bool asideAxis = false;
};

class Backlight {
public:
    float Step(const BacklightInput& in) {
        const bool raise = in.wanted && !wanted_;
        const bool lower = !in.wanted && wanted_;
        const bool falling = in.lift < previousLift_ - 1e-5f;
        const bool rising = in.lift > previousLift_ + 1e-5f;
        const bool aside = in.asideAxis && in.lift > 0.f && in.lift < 1.f;
        const float a = aside ? 1.f - in.lift : 0.f;
        const float dt = std::max(0.f, in.seconds);
        clock_ += dt;
        wanted_ = in.wanted;
        previousLift_ = in.lift;

        if (in.dead) {
            ForceDark();
        } else if (!in.drawn) {
            if (raise && !in.asideAxis && CanWake()) Wake();
            else if (wake_ < 0.f) ForceDark();
        } else if (lit_) {
            if (lower || (falling && (!aside || a > wakeAside_ + (wakeAside_ > 0.f ? .04f : 0.f)))) Off();
        } else if (aside) {
            if (rising && a <= .15f && CanWake()) {
                Wake();
                wakeAside_ = a;
            }
        } else if (in.wanted && (!drawn_ || raise || rising || in.lift >= 1.f) && CanWake()) {
            Wake();
        }
        if (lit_ && in.lift >= 1.f) wakeAside_ = 0.f;
        drawn_ = in.drawn;

        if (off_ >= 0.f) {
            const float remaining = 1.f - detail::Limit01(off_ / .10f);
            level_ = offFrom_ * remaining * remaining;
            off_ += dt;
            if (remaining <= 0.f) ForceDark();
        } else if (dark_) {
            level_ = 0.f;
        } else if (wake_ >= 0.f) {
            level_ = wake_ < .08f ? .5f * wake_ / .08f : .5f + .5f * detail::Limit01((wake_ - .08f) / .07f);
            wake_ += dt;
            if (wake_ > .15f) wake_ = -1.f;
        } else {
            level_ = 1.f;
        }
        return level_;
    }

private:
    float clock_ = 0.f, lastWake_ = -10.f, level_ = 0.f, previousLift_ = 0.f, offFrom_ = 0.f, off_ = -1.f, wake_ = -1.f;
    float wakeAside_ = 0.f;
    bool lit_ = false, dark_ = true, wanted_ = false, drawn_ = false;

    bool CanWake() const { return clock_ - lastWake_ >= .34f; }

    void Wake() {
        // A reversed fade picks the time with matching brightness on the wake curve.
        wake_ = off_ < 0.f ? 0.f : level_ <= .5f ? level_ / .5f * .08f : .08f + (level_ - .5f) / .5f * .07f;
        off_ = -1.f;
        dark_ = false;
        lit_ = true;
        lastWake_ = clock_;
    }

    void Off() {
        if (off_ < 0.f && !dark_) {
            offFrom_ = level_;
            off_ = 0.f;
            wake_ = -1.f;
        }
        lit_ = false;
    }

    void ForceDark() {
        off_ = wake_ = -1.f;
        level_ = 0.f;
        dark_ = true;
        lit_ = false;
    }
};

} // namespace frontrooms::migration::phoneHand
