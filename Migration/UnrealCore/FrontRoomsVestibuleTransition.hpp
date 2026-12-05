#pragma once

#include "FrontRoomsWalkableStair.hpp"

namespace frontrooms::migration {

enum class VestibulePhase : std::uint8_t {
    Approaching, Sealing, Blackout, ChangingFloor, Relight, ExitOpen,
    ExitClosing, ExitSealed, Complete, SealRefused,
};

class VestibuleTransition final {
public:
    static constexpr float BlackoutSeconds = .30f;
    static constexpr float StartHoldSeconds = 3.f;
    static constexpr float StartShutMetres = 4.f;
    static constexpr float NorthRiseSeconds = .60f;
    static constexpr float SouthRiseSeconds = 1.20f;

    VestibulePhase Phase() const { return phase_; }

    bool CanSeal(bool allowed, bool inside, float depth, float catchDistance) const {
        return phase_ == VestibulePhase::Approaching && allowed && inside
            && depth >= std::max(WalkableStairGeometry::SealDepth, catchDistance + .10f);
    }

    void OnSealRequested(bool accepted) {
        if (phase_ != VestibulePhase::Approaching) return;
        phase_ = accepted ? VestibulePhase::Sealing : VestibulePhase::SealRefused;
    }

    void OnExitLatched() {
        if (phase_ != VestibulePhase::Sealing) return;
        phase_ = VestibulePhase::Blackout;
        seconds_ = 0.f;
    }

    bool BlocksMovement() const {
        return phase_ == VestibulePhase::Sealing || phase_ == VestibulePhase::Blackout
            || phase_ == VestibulePhase::ChangingFloor;
    }

    float ExitLampGain() const {
        if (phase_ == VestibulePhase::Blackout || phase_ == VestibulePhase::ChangingFloor)
            return std::clamp(1.f - seconds_ / BlackoutSeconds, 0.f, 1.f);
        return 1.f;
    }

    float ArrivalLampGain() const {
        return std::clamp(seconds_ / BlackoutSeconds, 0.f, 1.f);
    }

    StairEvent TickExit(float dt) {
        if (phase_ != VestibulePhase::Blackout) return StairEvent::None;
        seconds_ += std::max(dt, 0.f);
        if (seconds_ < BlackoutSeconds) return StairEvent::None;
        phase_ = VestibulePhase::ChangingFloor;
        return StairEvent::ChangeFloor;
    }

    void OnFloorStarted() {
        phase_ = VestibulePhase::Relight;
        seconds_ = 0.f;
    }

    StairEvent TickStart(float dt, bool inside, float doorDistance, bool ready, bool startAreaBuilt) {
        if (phase_ == VestibulePhase::Relight) {
            seconds_ += std::max(dt, 0.f);
            if (seconds_ < BlackoutSeconds || (!ready && seconds_ <= StartHoldSeconds)) return StairEvent::None;
            phase_ = VestibulePhase::ExitOpen;
            return StairEvent::OpenFarDoor;
        }
        if (phase_ == VestibulePhase::ExitOpen && !inside && doorDistance >= StartShutMetres) {
            phase_ = VestibulePhase::ExitClosing;
            return StairEvent::CloseFarDoor;
        }
        if (phase_ == VestibulePhase::ExitSealed && !startAreaBuilt) {
            phase_ = VestibulePhase::Complete;
            return StairEvent::ReleaseStartArea;
        }
        return StairEvent::None;
    }

    void OnArrivalDoorLatched() {
        if (phase_ == VestibulePhase::ExitClosing) phase_ = VestibulePhase::ExitSealed;
    }

private:
    VestibulePhase phase_ = VestibulePhase::Approaching;
    float seconds_ = 0.f;
};

} // namespace frontrooms::migration
