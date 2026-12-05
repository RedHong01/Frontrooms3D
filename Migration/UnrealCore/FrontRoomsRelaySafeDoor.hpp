#pragma once

namespace frontrooms::migration::relay {

enum class SafeDoorPhase { None, Approach, Stop, Leave };
enum class SafeDoorEvent { None, Stopped, Left };

// FrontRoomsMapHunter: L11 begins when a chase reaches X. The Relay stays on the map side.
class SafeDoorBeat {
public:
    static constexpr float FaceMetres = .45f;
    static constexpr float StallDistanceMetres = .30f;
    static constexpr float StopSeconds = 1.2f;
    static constexpr float LeaveMetres = 4.f;
    static constexpr float MaxSeconds = 8.f;

    void Begin() {
        phase_ = SafeDoorPhase::Approach;
        time_ = stopAt_ = 0.f;
    }

    void Clear() { phase_ = SafeDoorPhase::None; }

    bool Active() const { return phase_ != SafeDoorPhase::None; }
    bool HoldsExitSeal(bool chasing) const { return Active() || chasing; }
    SafeDoorPhase Phase() const { return phase_; }

    void Advance(float seconds) {
        if (!Active()) return;
        time_ += seconds;
        if (time_ > MaxSeconds) Clear();
    }

    SafeDoorEvent TickHunt(bool arrived, bool stalled) {
        if (phase_ == SafeDoorPhase::Approach && (arrived || stalled)) {
            phase_ = SafeDoorPhase::Stop;
            stopAt_ = time_;
            return SafeDoorEvent::Stopped;
        }
        if (phase_ == SafeDoorPhase::Stop && time_ - stopAt_ >= StopSeconds) {
            phase_ = SafeDoorPhase::Leave;
            return SafeDoorEvent::Left;
        }
        return SafeDoorEvent::None;
    }

    void MovedFromStop(float distanceMetres) {
        if (phase_ == SafeDoorPhase::Leave && distanceMetres >= LeaveMetres) Clear();
    }

private:
    SafeDoorPhase phase_ = SafeDoorPhase::None;
    float time_ = 0.f;
    float stopAt_ = 0.f;
};

enum class FootCue { Step, AlmostSeen, SafeDoorStop };
enum class FootCaption { None, HeavySteps, MuffledHeavySteps, StopsAndTurns };

constexpr FootCaption HeardFootCaption(FootCue cue, bool emitted, float muffle) {
    if (!emitted) return FootCaption::None;
    if (cue == FootCue::AlmostSeen) return FootCaption::StopsAndTurns;
    if (cue == FootCue::SafeDoorStop) return FootCaption::None;
    return muffle > .20f ? FootCaption::MuffledHeavySteps : FootCaption::HeavySteps;
}

} // namespace frontrooms::migration::relay
