#pragma once

#include "FrontRoomsRelayAcoustics.hpp"
#include "FrontRoomsRelayDirector.hpp"

namespace frontrooms::migration::phone_relay {

inline constexpr float HumEverySeconds = 2.f;

// Ticked only by running map play. A long frame keeps its debt but emits one pulse.
class HumClock final {
public:
    void Reset() { remaining_ = HumEverySeconds; }

    bool Tick(int floor, bool docked, float seconds) {
        if (floor != floor_) {
            floor_ = floor;
            Reset();
        }
        if (!docked) {
            Reset();
            return false;
        }
        remaining_ -= seconds;
        if (remaining_ > 0.f) return false;
        remaining_ += HumEverySeconds;
        return true;
    }

private:
    int floor_ = 0;
    float remaining_ = HumEverySeconds;
};

template <class Hear, class Disturb>
void Emit(relay::NoiseKind kind, bool sourceInStairwell, Hear&& hear, Disturb&& disturb) {
    if (sourceInStairwell) return;
    hear(kind);
    if (kind == relay::NoiseKind::PhoneDock) disturb(relay::Disturbance::PhoneDock);
    if (kind == relay::NoiseKind::PhoneBeep) disturb(relay::Disturbance::PhoneBeep);
}

} // namespace frontrooms::migration::phone_relay
