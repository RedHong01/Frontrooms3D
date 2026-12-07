#pragma once

#include "FrontRoomsRelayDirector.hpp"

namespace frontrooms::migration::relay {

// The director wrapper's clock keeps running through hidden Arrive and policy FADE.
// It is independent of the policy's pressure and elapsed encounter values.
class EncounterTiming final {
public:
    static constexpr float HardEndSeconds = 15.f;
    static constexpr float ChaseCapLoseSeconds = 1.f;

    void Advance(float seconds, bool present, bool chasing, const TierRules& tier) {
        if (present) {
            presentSeconds_ += seconds;
            hardEnded_ |= presentSeconds_ >= tier.onMapCap + HardEndSeconds;
        }
        if (chasing) {
            chaseSeconds_ += seconds;
            chaseCapped_ |= chaseSeconds_ >= tier.chaseCap;
        } else {
            chaseSeconds_ = 0.f;
            chaseCapped_ = false;
        }
    }

    bool HardEnded() const { return hardEnded_; }
    float LoseCapSeconds() const { return chaseCapped_ ? ChaseCapLoseSeconds : -1.f; }
    float PresentSeconds() const { return presentSeconds_; }

private:
    float presentSeconds_ = 0.f, chaseSeconds_ = 0.f;
    bool hardEnded_ = false, chaseCapped_ = false;
};

} // namespace frontrooms::migration::relay
