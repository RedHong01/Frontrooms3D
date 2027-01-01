#pragma once

#include "FrontRoomsRelayDirector.hpp"

namespace frontrooms::migration::relay {

enum class PursuitMotion { Dormant, Away, Arrive, Listen, Hunt, Search, Wander, Chase, BreakDoor, Withdraw };
enum class GateEnd { None, Met, SightLost, LockOn, Ended };
enum class LostPursuit { None, Sight, Distance };

struct PursuitFrame final {
    float seconds = 0.f;
    int tier = 1;
    PursuitMotion motion = PursuitMotion::Dormant;
    PursuitMotion breakResume = PursuitMotion::Hunt;
    Point playerFeet;
    float eyeMetres = std::numeric_limits<float>::infinity();
    float straightMetres = std::numeric_limits<float>::infinity();
    float flatMetres = std::numeric_limits<float>::infinity();
    float pathMetres = std::numeric_limits<float>::infinity();
    float chaseFieldMetres = std::numeric_limits<float>::infinity();
    float loseCapSeconds = std::numeric_limits<float>::infinity();
    float catchMetres = .7f;
    // The gate before a lock-on: seconds of warning, and of them in stage 2. The encounter pace shortens both.
    float gateWarningSeconds = 3.f, gateStage2Seconds = 1.f;
    bool released = false;
    bool built = false;
    bool sees = false;
    bool clearTouch = false;
    bool sanctuary = false;
    bool exitArea = false;
    bool atSafeDoor = false;
    bool windowStepping = false;
    bool fading = false;
    bool hardEnd = false;
    bool gateOpenForTools = false;
    bool fullSightSearch = false;
    bool cautiousAlreadyUsed = false;
    // The run's learning window is open: no lock-on beyond CloseLockOnMetres.
    bool learningWindow = false;
};

class WarningMeter final {
public:
    int Stage() const { return stage_; }
    float RunSeconds() const { return runSeconds_; }
    float Stage2Seconds() const { return stage2Seconds_; }

    bool Clear() { return Enter(0); }

    // W is already the lesser of the grid path and three times straight distance.
    bool Step(float w, float dt) {
        if (w == std::numeric_limits<float>::infinity()) return Clear();
        const int band = w <= 18.f ? 2 : w <= 30.f ? 1 : 0;
        if (band > stage_) return Enter(band);
        if (stage_ == 0) return false;
        stageSeconds_ += dt;
        runSeconds_ += dt;
        if (stage_ == 2) stage2Seconds_ += dt;
        pastExit_ = w > (stage_ == 2 ? 24.f : 36.f) ? pastExit_ + dt : 0.f;
        pastClear_ = w > 36.f ? pastClear_ + dt : 0.f;
        if (stageSeconds_ < (stage_ == 2 ? 3.f : 4.f) || pastExit_ < 1.f) return false;
        return Enter(stage_ == 2 && pastClear_ >= 1.f ? 0 : stage_ - 1);
    }

private:
    int stage_ = 0;
    float runSeconds_ = 0.f, stage2Seconds_ = 0.f;
    float stageSeconds_ = 0.f, pastExit_ = 0.f, pastClear_ = 0.f;

    bool Enter(int next) {
        if (next == 0 || stage_ == 0) runSeconds_ = 0.f;
        stage2Seconds_ = stageSeconds_ = pastExit_ = pastClear_ = 0.f;
        const bool changed = next != stage_;
        stage_ = next;
        return changed;
    }
};

struct PursuitEvents final {
    bool warningChanged = false;
    bool almost = false;
    bool gateStarted = false;
    GateEnd gateEnded = GateEnd::None;
    bool lookAtGlimpse = false;
    bool glimpseIsCautious = false;
    bool acquired = false;
    bool stopDoorBreak = false;
    bool chaseStarted = false;
    bool replan = false;
    bool exitApproach = false;
    LostPursuit lost = LostPursuit::None;
    bool caught = false;
};

struct PursuitState final {
    PursuitMotion motion = PursuitMotion::Dormant;
    WarningMeter warning;
    PursuitEvents events;
    float warningMetres = std::numeric_limits<float>::infinity();
    float spotting = 0.f;
    float holdSeconds = 0.f;
    float loseSeconds = 0.f;
    float farUnseenSeconds = 0.f;
    float chaseSpeedMetres = 0.f;
    float lastGateHoldSeconds = 0.f;
    float gateHoldSecondsTotal = 0.f;
    float lastLockOnMetres = 0.f;
    float lastLockOnHoldSeconds = 0.f;
    float lastLockOnStage1Seconds = 0.f;
    float lastLockOnStage2Seconds = 0.f;
    float lastChaseStartMetres = 0.f;
    int lastLockOnStage = 0;
    int gateHolds = 0;
    int targetAcquisitions = 0;
    int longLockHolds = 0;
    bool touching = false;
    bool sees = false;
    bool lockedOn = false;
    bool almostStopped = false;
    bool inChase = false;
    bool lastLockOnTouch = false;
    bool lastLockOnReacquired = false;
    bool fading = false;
    bool cautiousUsed = false;

    bool LockingOn() const { return holdSeconds > 0.f; }
    bool BodyHeld() const { return LockingOn() || almostStopped; }
};

class Pursuit final {
public:
    static constexpr float AlmostLevel = .5f;
    static constexpr float GateLevel = .9f;
    static constexpr float TouchMetres = 1.5f;
    static constexpr float ChaseRampSeconds = .6f;
    static constexpr float ChaseExitMetres = 24.f;
    static constexpr float CloseLockOnMetres = 9.f;

    static float SpotSeconds(float metres, float multiplier) { return (.30f + .04f * metres) * multiplier; }
    static float LockOnHold(bool reacquired, float straightMetres) {
        return reacquired ? .35f : straightMetres <= CloseLockOnMetres ? .7f + 1.f : .7f;
    }

    // How fast it runs at its fastest.
    static constexpr float ChaseMetres(int tier) { return ChaseTiers[static_cast<std::size_t>(std::clamp(tier, 1, 5) - 1)]; }

    const PursuitState& Read() const { return state_; }

    // A handoff begins another arrival within the same encounter, retaining its acquisition latch.
    void ResetVisit(bool handoff = false) {
        EndLock();
        state_.warning.Clear();
        state_.warningMetres = std::numeric_limits<float>::infinity();
        state_.motion = PursuitMotion::Dormant;
        state_.events = {};
        state_.touching = state_.sees = state_.inChase = state_.fading = state_.cautiousUsed = false;
        state_.chaseSpeedMetres = stillSeconds_ = chaseClock_ = replanSeconds_ = 0.f;
        if (!handoff) acquiredThisVisit_ = false;
        hasFeet_ = movePending_ = advanceLose_ = beganFadeOnWithdrawal_ = false;
    }

    // LoseTrack, the exit or a handoff let go without forgetting this visit's prior lock-on.
    void EndLock() {
        state_.lockedOn = state_.almostStopped = false;
        state_.holdSeconds = state_.spotting = spotIdle_ = capHeld_ = 0.f;
        state_.loseSeconds = state_.farUnseenSeconds = 0.f;
        drainLooked_ = almostFired_ = stareDropped_ = false;
        if (gateHolding_) EndGate(GateEnd::Ended);
    }

    // This is the original warning/sight order. Geometry and actual movement stay with the host.
    const PursuitState& BeginFrame(PursuitFrame input) {
        state_.events = {};
        state_.chaseSpeedMetres = 0.f;
        movePending_ = advanceLose_ = false;
        if (!std::isfinite(input.seconds) || input.seconds < 0.f) return state_;
        frame_ = input;
        state_.motion = input.motion;
        state_.fading = input.fading || beganFadeOnWithdrawal_;
        state_.cautiousUsed = state_.cautiousUsed || input.cautiousAlreadyUsed;
        state_.warningMetres = input.released && input.built
            ? std::min(input.pathMetres, 3.f * input.straightMetres)
            : std::numeric_limits<float>::infinity();
        state_.events.warningChanged = state_.warning.Step(state_.warningMetres, input.seconds);
        state_.sees = state_.touching = state_.almostStopped = false;
        state_.inChase = Chasing();
        if (!input.released || !input.built) return state_;

        clock_ += input.seconds;
        if (input.exitArea && state_.motion == PursuitMotion::Chase) {
            EndLock();
            state_.events.exitApproach = true;
            state_.motion = PursuitMotion::Hunt;
            frame_.atSafeDoor = true;
        }

        NoteStill(input.playerFeet, input.seconds);
        state_.sees = !input.sanctuary && input.sees;
        state_.touching = !input.sanctuary && input.clearTouch && input.flatMetres <= TouchMetres;
        if (state_.LockingOn()) {
            state_.holdSeconds -= input.seconds;
            if (state_.holdSeconds <= TimeSlack) StartChase();
        } else if (!Chasing()) {
            StepSpotting();
        }
        state_.almostStopped = AlmostStops();
        state_.inChase = Chasing();
        movePending_ = state_.motion == PursuitMotion::Chase;
        if (!movePending_ || state_.BodyHeld() || input.windowStepping) return state_;

        chaseClock_ += input.seconds;
        state_.chaseSpeedMetres = ChaseTiers[TierIndex()] * std::clamp(chaseClock_ / ChaseRampSeconds, 0.f, 1.f);
        replanSeconds_ -= input.seconds;
        if (replanSeconds_ <= 0.f) {
            replanSeconds_ = .35f;
            state_.events.replan = true;
        }
        advanceLose_ = true;
        return state_;
    }

    // Unity only updates the lose meter after following if locomotion stayed in Chase.
    const PursuitState& EndMovement(bool remainsInChase,
        float flatAfterMetres = std::numeric_limits<float>::infinity()) {
        if (!movePending_) return state_;
        movePending_ = false;
        if (!remainsInChase) return state_;

        const bool perceived = state_.sees || state_.touching;
        if (!advanceLose_) {
            state_.events.caught = perceived && !frame_.sanctuary && flatAfterMetres < frame_.catchMetres;
            return state_;
        }
        const float dt = frame_.seconds;
        state_.loseSeconds = perceived ? std::max(0.f, state_.loseSeconds - .5f * dt) : state_.loseSeconds + dt;
        const float loseLimit = frame_.hardEnd ? .5f : frame_.loseCapSeconds >= 0.f ? std::min(2.f, frame_.loseCapSeconds) : 2.f;
        if (state_.loseSeconds + TimeSlack >= loseLimit) {
            Lose(LostPursuit::Sight);
            return state_;
        }
        state_.farUnseenSeconds = !perceived && frame_.chaseFieldMetres > ChaseExitMetres
            ? state_.farUnseenSeconds + dt : 0.f;
        if (state_.farUnseenSeconds + TimeSlack >= 1.f) {
            Lose(LostPursuit::Distance);
            return state_;
        }
        state_.events.caught = perceived && !frame_.sanctuary && flatAfterMetres < frame_.catchMetres;
        return state_;
    }

private:
    static constexpr float TimeSlack = 1e-4f;
    static constexpr std::array<float, 5> SpotTiers{1.f, .95f, .9f, .85f, .8f};
    static constexpr std::array<float, 5> ChaseTiers{4.2f, 4.3f, 4.4f, 4.4f, 4.4f};

    PursuitState state_;
    PursuitFrame frame_;
    Point lastFeet_;
    float clock_ = 0.f, stillSeconds_ = 0.f, spotIdle_ = 0.f, capHeld_ = 0.f, gateBegan_ = 0.f;
    float chaseClock_ = 0.f, replanSeconds_ = 0.f;
    bool hasFeet_ = false, drainLooked_ = false, almostFired_ = false, stareDropped_ = false;
    bool gateHolding_ = false, acquiredThisVisit_ = false, beganFadeOnWithdrawal_ = false;
    bool movePending_ = false, advanceLose_ = false;

    int TierIndex() const { return std::clamp(frame_.tier, 1, 5) - 1; }

    bool Chasing() const {
        return state_.motion == PursuitMotion::Chase ||
            (state_.motion == PursuitMotion::BreakDoor && frame_.breakResume == PursuitMotion::Chase);
    }

    bool AlmostStops() const {
        return state_.spotting >= AlmostLevel && !stareDropped_ && !frame_.atSafeDoor &&
            (state_.motion == PursuitMotion::Listen || state_.motion == PursuitMotion::Hunt ||
             state_.motion == PursuitMotion::Search || state_.motion == PursuitMotion::Wander);
    }

    void NoteStill(Point feet, float dt) {
        const float x = feet.x - lastFeet_.x, z = feet.z - lastFeet_.z;
        const float travel = hasFeet_ ? std::sqrt(x * x + z * z) : std::numeric_limits<float>::infinity();
        stillSeconds_ = travel <= .05f * dt ? stillSeconds_ + dt : 0.f;
        lastFeet_ = feet;
        hasFeet_ = true;
    }

    float FillRate() const {
        float rate = 0.f;
        if (state_.sees) {
            float seconds = SpotSeconds(frame_.eyeMetres, SpotTiers[TierIndex()]);
            if (state_.motion == PursuitMotion::Withdraw || state_.fading) seconds *= 2.f;
            rate = 1.f / std::max(.01f, seconds);
            if (stillSeconds_ >= .5f && frame_.eyeMetres > 6.f) rate *= .5f;
        }
        return state_.touching ? std::max(rate, 4.f) : rate;
    }

    bool GateOpen() const {
        return frame_.gateOpenForTools ||
            (state_.warning.RunSeconds() + TimeSlack >= frame_.gateWarningSeconds &&
             state_.warning.Stage2Seconds() + TimeSlack >= frame_.gateStage2Seconds);
    }

    bool ChaseAllowed() const {
        if (state_.motion != PursuitMotion::Withdraw && !state_.fading) return true;
        if (state_.motion == PursuitMotion::Withdraw && frame_.hardEnd) return false;
        return frame_.flatMetres <= 6.f;
    }

    void StepSpotting() {
        const float dt = frame_.seconds;
        const float rate = FillRate();
        const bool gated = !state_.touching && !GateOpen();
        const bool capped = gated || !ChaseAllowed() ||
            (frame_.learningWindow && frame_.straightMetres > CloseLockOnMetres);
        const float cap = capped ? GateLevel : 1.f;
        if (rate > 0.f) {
            state_.spotting = std::min(cap, state_.spotting + rate * dt);
            spotIdle_ = 0.f;
            drainLooked_ = false;
        } else {
            spotIdle_ += dt;
            if (spotIdle_ + TimeSlack >= .3f) {
                if (state_.spotting >= AlmostLevel && !drainLooked_) {
                    drainLooked_ = true;
                    Glimpse();
                }
                state_.spotting = std::max(0.f, state_.spotting - .5f * dt);
            }
        }

        if (capped && rate > 0.f && state_.spotting >= cap - 1e-4f) {
            capHeld_ += dt;
            if (gated && !gateHolding_) {
                gateHolding_ = true;
                gateBegan_ = clock_;
                ++state_.gateHolds;
                state_.events.gateStarted = true;
            } else if (!gated && gateHolding_) {
                // Another cap still holds the meter, but the gate itself is met.
                EndGate(GateEnd::Met);
            }
            if (capHeld_ > 1.5f && !stareDropped_) {
                stareDropped_ = true;
                if (gated) Glimpse();
            }
        } else {
            if (gateHolding_) EndGate(rate > 0.f ? GateEnd::Met : GateEnd::SightLost);
            capHeld_ = 0.f;
        }
        if (state_.spotting < AlmostLevel) almostFired_ = stareDropped_ = false;
        else if (!almostFired_ && rate > 0.f) {
            almostFired_ = true;
            state_.events.almost = AlmostStops();
        }
        if (state_.spotting >= 1.f - 1e-5f) StartLock();
    }

    void EndGate(GateEnd reason) {
        gateHolding_ = false;
        state_.lastGateHoldSeconds = clock_ - gateBegan_;
        state_.gateHoldSecondsTotal += state_.lastGateHoldSeconds;
        state_.events.gateEnded = reason;
    }

    void Glimpse() {
        stareDropped_ = true;
        if (state_.motion == PursuitMotion::BreakDoor || state_.motion == PursuitMotion::Withdraw ||
            state_.LockingOn() || frame_.atSafeDoor) return;
        if (state_.fading) {
            if (state_.cautiousUsed) return;
            state_.cautiousUsed = true;
        }
        state_.events.lookAtGlimpse = true;
        state_.events.glimpseIsCautious = !(frame_.fullSightSearch &&
            (state_.motion == PursuitMotion::Hunt || state_.motion == PursuitMotion::Search));
        state_.motion = PursuitMotion::Hunt;
    }

    void StartLock() {
        if (gateHolding_) EndGate(GateEnd::LockOn);
        state_.lastLockOnReacquired = acquiredThisVisit_;
        state_.lastLockOnMetres = frame_.straightMetres;
        state_.lastLockOnStage = state_.warning.Stage();
        state_.lastLockOnStage1Seconds = state_.warning.RunSeconds();
        state_.lastLockOnStage2Seconds = state_.warning.Stage2Seconds();
        state_.lastLockOnTouch = state_.touching;
        state_.lastLockOnHoldSeconds = state_.holdSeconds = LockOnHold(acquiredThisVisit_, frame_.straightMetres);
        if (!acquiredThisVisit_ && frame_.straightMetres <= CloseLockOnMetres) ++state_.longLockHolds;
        acquiredThisVisit_ = state_.lockedOn = true;
        state_.spotting = 1.f;
        capHeld_ = 0.f;
        if (state_.motion == PursuitMotion::BreakDoor) {
            state_.events.stopDoorBreak = true;
            state_.motion = frame_.breakResume;
        }
        if (state_.motion == PursuitMotion::Withdraw) state_.fading = beganFadeOnWithdrawal_ = true;
        frame_.atSafeDoor = false;
        ++state_.targetAcquisitions;
        state_.events.acquired = true;
    }

    void StartChase() {
        state_.holdSeconds = state_.loseSeconds = state_.farUnseenSeconds = chaseClock_ = replanSeconds_ = 0.f;
        state_.lastChaseStartMetres = frame_.flatMetres;
        state_.motion = PursuitMotion::Chase;
        frame_.atSafeDoor = false;
        state_.events.chaseStarted = true;
    }

    void Lose(LostPursuit reason) {
        EndLock();
        state_.motion = PursuitMotion::Hunt;
        state_.inChase = false;
        state_.events.lost = reason;
    }
};

} // namespace frontrooms::migration::relay
