#pragma once

#include "FrontRoomsPlayerMovement.hpp"
#include <optional>

namespace frontrooms::migration {

enum class FootContact : std::uint8_t { Walk, Run, Stop };

/** The audible contact clock follows horizontal motion, independently of Relay hearing. */
class PlayerFootsteps final {
public:
    std::optional<FootContact> Advance(float stepCm, float seconds, bool grounded, PlayerGait gait) {
        if (!std::isfinite(seconds) || seconds <= 0.0f || !std::isfinite(stepCm) || stepCm < 0.0f) return {};
        if (stepCm > 200.0f) {
            distance = 0.0f;
            return {};
        }
        speed += (stepCm / seconds - speed) * (1.0f - std::exp(-12.0f * seconds));
        shoe *= std::exp(-seconds / 30.0f);
        if (grounded && speed > 40.0f) {
            const float speedShare = std::clamp((speed - PlayerMovement::WalkCm) /
                (PlayerMovement::RunCm - PlayerMovement::WalkCm), 0.0f, 1.0f);
            const float stride = std::lerp(145.0f, 172.0f, speedShare);
            if (!wasMoving) distance = stride * 0.6f;
            distance += stepCm;
            wasMoving = true;
            if (distance >= stride) {
                distance -= stride;
                return gait == PlayerGait::Run ? FootContact::Run : FootContact::Walk;
            }
        } else if (wasMoving && speed < 25.0f) {
            wasMoving = false;
            distance = 0.0f;
            return FootContact::Stop;
        }
        return {};
    }

    float ContactDampness(float ground) {
        shoe = std::max(shoe, std::clamp(ground, 0.0f, 1.0f));
        return shoe;
    }

private:
    float distance = 0.0f;
    float speed = 0.0f;
    float shoe = 0.0f;
    bool wasMoving = false;
};

} // namespace frontrooms::migration
