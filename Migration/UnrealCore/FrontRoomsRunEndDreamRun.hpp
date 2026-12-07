#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::dream_run {

constexpr float Rest = 27.f, FD1 = 9.f, FD2 = 18.f, CorridorEnd = 42.f, HalfWidth = 1.42f;
constexpr float NearPlate = 9.1f, NearHinge = 9.5f, Near = 9.58f, NearTip = 9.68f;
constexpr float FarTip = 26.32f, Far = 26.42f, FarHinge = 26.5f, FarPlate = 26.893f;
constexpr float StaticNear = 9.3f, StaticFar = 26.7f, Pitch = .3f, TextureRepeat = 1.2f;
constexpr float SkirtGap = .003f, PalletBottom = -.02f, Bevel = .003f, ReducedBevel = .0015f;
constexpr float PlateHalf = 1.40f, CombTop = .020f;

inline float Smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline float Lerp(float a, float b, float t) {
    return a + (b - a) * std::clamp(t, 0.f, 1.f);
}

enum class Alarm { Armed, Tripped, Resetting };
enum class Belt { Locked, Running, Stopping };
enum class Variant { R9, R15 };

struct Rig {
    float riseStart = .45f, cellSeconds = .15f, cellLength = 3.f, rise = .4f, reducedEnvelope = .5f;

    float WhiteStart(float z, bool reduced) const {
        return (reduced ? 0.f : riseStart) + std::floor(std::max(0.f, z) / std::max(.1f, cellLength)) * cellSeconds;
    }

    float ResetEnd(bool reduced) const {
        return riseStart + cellSeconds * std::ceil(Rest / std::max(.1f, cellLength)) + (reduced ? reducedEnvelope : rise) + .2f;
    }
};

struct Frame {
    float dt = 0.f, clock = 0.f, across = 0.f, height = 0.f, forward = 0.f, ownForward = 0.f;
    bool grounded = false;
    Alarm alarm = Alarm::Armed;
};

struct Step {
    float push = 0.f;
    bool arrived = false, locked = false;
};

class Cycle {
public:
    explicit Cycle(float baseY = 0.f) : baseY_(baseY) {}

    void Enter() { lastArrive_ = lastPlain_ = -1.f; }

    void Reset() {
        ApplyPending();
        state_ = Belt::Locked;
        speed_ = target_ = speedAtStop_ = travel_ = grace_ = 0.f;
        ClearAttempt();
    }

    void Trip(Variant variant) {
        state_ = Belt::Running;
        target_ = (variant == Variant::R9 ? 1.f : 1.25f) * (gentle_ ? .7f : 1.f);
        ClearAttempt();
    }

    void StartReset(const Rig& rig, bool reduced) {
        if (state_ != Belt::Running) return;
        state_ = Belt::Stopping;
        speedAtStop_ = speed_;
        cellSeconds_ = rig.cellSeconds;
        cellLength_ = std::max(.1f, rig.cellLength);
        stopTime_ = std::max(.9f, rig.WhiteStart(Near, reduced) - .05f);
        settleT0_ = std::max(rig.WhiteStart(0.f, reduced) + cellSeconds_ * Near / cellLength_ + .10f, stopTime_ + .05f);
    }

    void Rearmed() {
        ApplyPending();
        state_ = Belt::Locked;
        speed_ = speedAtStop_ = 0.f;
    }

    bool Toggle(Alarm phase) {
        const bool next = !(pending_ ? pendingGentle_ : gentle_);
        if (phase == Alarm::Armed) {
            gentle_ = next;
            pending_ = false;
        } else {
            pendingGentle_ = next;
            pending_ = true;
        }
        return next;
    }

    Step Tick(const Frame& frame) {
        Step result;
        const float dt = std::clamp(frame.dt, 0.f, .1f);
        switch (state_) {
        case Belt::Running:
            speed_ = target_ * Smooth((frame.clock - .10f) / 1.f);
            break;
        case Belt::Stopping:
            speed_ = speedAtStop_ * (1.f - Smooth(frame.clock / stopTime_));
            if (frame.clock >= CombDown(true) + .08f + .02f) {
                state_ = Belt::Locked;
                speed_ = 0.f;
                result.locked = true;
            }
            break;
        case Belt::Locked:
            speed_ = 0.f;
            break;
        }
        travel_ += speed_ * dt;
        if (travel_ > 1200.f) travel_ -= 1200.f;
        grace_ = frame.grounded ? .15f : grace_ - dt;
        if (speed_ >= 1.e-4f && grace_ > 0.f && dt > 0.f &&
            frame.height <= baseY_ + .15f && frame.height >= -.2f && std::abs(frame.across) <= HalfWidth) {
            const float share = PushShare(frame.forward);
            if (share > 0.f) result.push = -speed_ * share * dt;
        }
        if (frame.alarm == Alarm::Tripped && !arrived_) {
            if (!hasTrip_) {
                tripZ_ = frame.forward;
                hasTrip_ = true;
            }
            legs_ += frame.ownForward * dt;
            if (frame.forward >= Near && frame.forward < Far) onBelt_ = true;
            if (onBelt_ && frame.forward >= Far && frame.forward <= Far + 1.f && std::abs(frame.across) <= HalfWidth) {
                arrived_ = result.arrived = true;
                lastArrive_ = frame.clock;
                const float mean = frame.clock > .05f ? legs_ / frame.clock : 0.f;
                lastPlain_ = mean > .3f && tripZ_ < Near - .3f ? (Far - tripZ_) / mean : -1.f;
            }
        }
        return result;
    }

    static float PushShare(float z) {
        if (z <= Near || z >= Far) return 0.f;
        return std::min(Smooth((z - Near) / .5f), Smooth((Far - z) / .5f));
    }

    float PalletLift(float centre, float clock) const {
        switch (state_) {
        case Belt::Running: {
            const float t = clock - .01f;
            if (t <= 0.f) return 0.f;
            if (t < .05f) return .013f * Smooth(t / .05f);
            if (t < .05f + .10f) return Lerp(.013f, .010f, Smooth((t - .05f) / .10f));
            return .010f;
        }
        case Belt::Stopping: {
            const float t = clock - SettleAt(centre);
            if (t <= 0.f) return .010f;
            if (t < .045f) return Lerp(.010f, -.0012f, Smooth(t / .045f));
            if (t < .045f + .075f) return Lerp(-.0012f, 0.f, Smooth((t - .045f) / .075f));
            return 0.f;
        }
        default: return 0.f;
        }
    }

    float CombAngle(bool far, float clock) const {
        switch (state_) {
        case Belt::Running: return Lerp(4.f, 0.f, Smooth(clock / .05f));
        case Belt::Stopping: return Lerp(0.f, 4.f, Smooth((clock - CombDown(far)) / .08f));
        default: return 4.f;
        }
    }

    float ColliderLift(float clock) const {
        switch (state_) {
        case Belt::Running: return .010f * Smooth((clock - .01f) / (.05f + .10f));
        case Belt::Stopping: {
            const float first = SettleAt(Near);
            return .010f * (1.f - Smooth((clock - first) / std::max(.05f, SettleAt(Far) - first + .045f)));
        }
        default: return 0.f;
        }
    }

    float SettleAt(float z) const { return settleT0_ + cellSeconds_ * (z - Near) / cellLength_; }
    float CombDown(bool far) const { return SettleAt(far ? Far + Pitch * .5f : Near + Pitch) + .03f; }
    Belt State() const { return state_; }
    bool Gentle() const { return gentle_; }
    bool Pending() const { return pending_; }
    bool PendingGentle() const { return pendingGentle_; }
    float BaseHeight() const { return baseY_; }
    float Travel() const { return travel_; }
    float Target() const { return target_; }
    float Speed() const { return speed_; }
    float StopTime() const { return stopTime_; }
    float LastArrive() const { return lastArrive_; }
    float LastPlain() const { return lastPlain_; }

private:
    void ApplyPending() {
        if (pending_) {
            gentle_ = pendingGentle_;
            pending_ = false;
        }
    }

    void ClearAttempt() {
        hasTrip_ = onBelt_ = arrived_ = false;
        legs_ = 0.f;
    }

    Belt state_ = Belt::Locked;
    float baseY_ = 0.f, speed_ = 0.f, target_ = 0.f, speedAtStop_ = 0.f, travel_ = 0.f;
    float stopTime_ = .9f, settleT0_ = 1.f, cellSeconds_ = .15f, cellLength_ = 3.f;
    bool gentle_ = false, pending_ = false, pendingGentle_ = false;
    bool hasTrip_ = false, onBelt_ = false, arrived_ = false;
    float grace_ = 0.f, tripZ_ = 0.f, legs_ = 0.f, lastArrive_ = -1.f, lastPlain_ = -1.f;
};

}
