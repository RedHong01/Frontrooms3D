#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration {

enum class PlayerGait : std::uint8_t { Still, Slow, Walk, Run };

struct PlayerMoveInput final {
    float forward = 0.0f;
    float right = 0.0f;
    bool sprintHeld = false;
    bool slowHeld = false;
    bool phoneSlow = false;
    bool blocked = false;
    bool freezeClock = false;
};

struct PlayerMoveFrame final {
    float forward = 0.0f;
    float right = 0.0f;
    float speedCm = 0.0f;
    PlayerGait gait = PlayerGait::Still;
};

class PlayerMovement final {
public:
    static constexpr float WalkCm = 320.0f;
    static constexpr float RunCm = 550.0f;
    static constexpr float SlowCm = 144.0f;
    static constexpr double FullSeconds = 5.0;
    static constexpr double RecoverDelay = 1.0;
    static constexpr double RecoverPerSecond = 1.0;
    static constexpr int SegmentCount = 5;

    PlayerMoveFrame Advance(PlayerMoveInput input, double seconds) {
        if (!std::isfinite(seconds) || seconds < 0.0) return Frame;
        if (input.freezeClock) {
            Frame = {};
            return Frame;
        }
        if (input.blocked || !std::isfinite(input.forward) || !std::isfinite(input.right)) {
            input.forward = 0.0f;
            input.right = 0.0f;
        }
        const float magnitude = std::hypot(input.forward, input.right);
        const bool moving = magnitude > 0.001f;
        const bool slowTilt = magnitude < 0.5f;
        // Unity RunAhead: start inside a 70° cone, then allow any forward move until sideways or backward.
        constexpr float runConeCosine = 0.3420201433f;
        const bool ahead = wasSprinting ? input.forward > 0.01f : input.forward >= magnitude * runConeCosine;
        const bool sprinting = moving && ahead && !slowTilt && !input.phoneSlow && input.sprintHeld && !winded && stamina > 0.0;
        const bool slow = moving && !sprinting && (input.phoneSlow || input.slowHeld || slowTilt);

        if (seconds > 0.0) {
            if (sprinting) {
                stamina = std::max(0.0, stamina - seconds);
                if (stamina < 1e-6) stamina = 0.0;
                sinceSprint = 0.0;
                if (stamina <= 0.0) winded = true;
            } else {
                // Only the time after the breather counts, including in a frame straddling the deadline.
                const double before = sinceSprint;
                sinceSprint = std::min(RecoverDelay + FullSeconds, sinceSprint + seconds);
                const double recharged = std::max(0.0, sinceSprint - RecoverDelay)
                    - std::max(0.0, before - RecoverDelay);
                stamina = std::min(FullSeconds, stamina + recharged * RecoverPerSecond);
                if (winded && stamina >= FullSeconds / SegmentCount - 1e-6) winded = false;
            }
        }

        wasSprinting = sprinting;
        if (!moving) Frame = {};
        else {
            const auto gait = sprinting ? PlayerGait::Run : slow ? PlayerGait::Slow : PlayerGait::Walk;
            const float speed = sprinting ? RunCm : slow ? SlowCm : WalkCm;
            Frame = {input.forward / magnitude, input.right / magnitude, speed, gait};
        }
        return Frame;
    }

    float Stamina01() const { return static_cast<float>(stamina / FullSeconds); }
    bool Winded() const { return winded; }
    PlayerGait Gait() const { return Frame.gait; }
    int Segments() const {
        return std::clamp(static_cast<int>(stamina / (FullSeconds / SegmentCount) + 0.5), 0, SegmentCount);
    }
    bool MeterVisible() const { return stamina < FullSeconds - 0.01; }

private:
    double stamina = FullSeconds;
    double sinceSprint = 0.0;
    bool winded = false;
    bool wasSprinting = false;
    PlayerMoveFrame Frame;
};

} // namespace frontrooms::migration
