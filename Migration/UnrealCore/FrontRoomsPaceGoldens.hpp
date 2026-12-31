#pragma once

#include "FrontRoomsRelayEncounterTiming.hpp"
#include "FrontRoomsRelayPace.hpp"
#include "FrontRoomsRuleGoldens.hpp"

#include <bit>

// Plays the runs of Unity's FrontRoomsUnrealRuleGoldens.Pace: one integer stream moves a scripted player and a scripted Relay,
// and the port's director, learning window and guarantee must send the same events in the same ticks.
namespace frontrooms::migration::rule_goldens {

class PaceRun final {
public:
    static constexpr int Runs = 320;

    explicit PaceRun(int run, std::vector<std::string>* events = nullptr)
        : run_(run), exact_(run < 240), unit_(exact_ ? 64 : 60), step_(exact_ ? 1 << (run % 5) : 1),
          guarantee_(run % 4 < 2), window_(run % 4 == 0 || run % 4 == 3), quiet_(run / 4 % 2 == 1), events_(events),
          rng_((static_cast<std::uint32_t>(run) * 2654435761u + 20656951u) | 1u) {
        pace_.Begin(director_, {true, guarantee_, window_});
        director_.SetEventSink([this](const relay::Event& event) { Receive(event); });
    }

    std::string Play() {
        constexpr int Seconds = 1500;
        const int ticks = Seconds * unit_ / step_;
        const bool station = run_ % 3 != 2;
        const float dt = exact_ ? step_ / 64.f : 1.f / 60.f;
        wait_ = (1 + Roll(10)) * unit_;
        nextSanctuary_ = (30 + Roll(90)) * unit_;
        nextDevice_ = (40 + Roll(120)) * unit_;
        for (tick_ = 0; tick_ < ticks; ++tick_) {
            if (!director_.Read().armed) {
                wait_ -= step_;
                if (wait_ <= 0) {
                    Arm(floor_ == 1 && station, station);
                    floorLeft_ = (240 + Roll(360)) * unit_;
                    gateLeft_ = (20 + Roll(60)) * unit_;
                }
            } else {
                floorLeft_ -= step_;
                if (floorLeft_ <= 0) {
                    Disarm();
                    ++floor_;
                    wait_ = (5 + Roll(15)) * unit_;
                } else if (director_.Read().firstCallHeld) {
                    gateLeft_ -= step_;
                    if (gateLeft_ <= 0) {
                        const auto spot = Spot();
                        director_.HoldFirstCall(false);
                        if (!director_.Read().pending) director_.ForceCall(spot, 0, relay::Cause::Gate, false);
                    }
                }
            }
            tier_ = std::min(5, 1 + tick_ / (240 * unit_ / step_));

            if (sanctuaryLeft_ > 0) sanctuaryLeft_ -= step_;
            else {
                nextSanctuary_ -= step_;
                if (nextSanctuary_ <= 0) {
                    sanctuaryLeft_ = (2 + Roll(10)) * unit_;
                    nextSanctuary_ = (30 + Roll(90)) * unit_;
                }
            }
            periodLeft_ -= step_;
            if (periodLeft_ <= 0) {
                noisy_ = Roll(quiet_ ? 25 : 5) < 2;
                periodLeft_ = (30 + Roll(90)) * unit_;
            }
            nextNoise_ -= step_;
            if (nextNoise_ <= 0) {
                nextNoise_ = 1 + Roll(3 * unit_);
                if (noisy_) {
                    const auto kind = static_cast<relay::Disturbance>(Roll(11));
                    const auto source = Roll(9) == 0 ? relay::Source::Relay : relay::Source::Player;
                    director_.Disturb(kind, Spot(), source, sanctuaryLeft_ > 0);
                }
            }
            nextDevice_ -= step_;
            if (nextDevice_ <= 0) {
                nextDevice_ = (40 + Roll(120)) * unit_ * (quiet_ ? 6 : 1);
                Device(Spot());
            }
            nextTurn_ -= step_;
            if (nextTurn_ <= 0) {
                nextTurn_ = (1 + Roll(12)) * unit_;
                walkX_ = Roll(3) - 1;
                walkZ_ = Roll(3) - 1;
                constexpr relay::Point looks[]{{0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, {-1.f, 0.f, 0.f}};
                forward_ = looks[Roll(4)];
            }
            feet_.x += walkX_ * step_ / 32.f;
            feet_.z += walkZ_ * step_ / 32.f;

            TickDirector(dt);
            TickRelay();
            if (exact_ && tick_ % 16 == 0) {
                const auto& state = director_.Read();
                clocks_.Add(state.phase, Bits(state.attention), Bits(state.pressure), Bits(state.drySpell), Bits(state.relaxRemaining),
                    Bits(state.pendingTime), Bits(state.encounterTime));
            }
        }
        std::string line = Line(run_, unit_, step_, guarantee_, window_, ticks, floor_);
        for (const int count : counts_) line += " " + Line(count);
        return line + " " + Line(opened_, closed_, pace_.Window().ClosedBy()) + " " + digest_.Text() + " " + clocks_.Text();
    }

private:
    enum class State { Dormant, Away, Arrive, Listen, Wander, Hunt, Search, Chase, BreakDoor, Withdraw };

    const int run_;
    const bool exact_;
    const int unit_, step_;
    // Half the runs make hardly a sound, so that the dry spell sends the sweeps.
    const bool guarantee_, window_, quiet_;
    std::vector<std::string>* events_;
    std::uint32_t rng_;
    Digest digest_, clocks_;
    std::array<int, 19> counts_{};
    relay::Director director_;
    relay::RunPace pace_;
    relay::EncounterTiming timing_;
    relay::RecentHeading heading_;
    int tick_ = 0, opened_ = -1, closed_ = -1;

    int Roll(int n) {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return static_cast<int>(rng_ % static_cast<std::uint32_t>(n));
    }

    relay::Point Spot() {
        const int x = Roll(64), z = Roll(64);
        return {static_cast<float>(x), 0.f, static_cast<float>(z)};
    }

    static std::int32_t Bits(float value) { return std::bit_cast<std::int32_t>(value); }
    static std::int32_t Thousandths(float value) { return static_cast<std::int32_t>(std::floor(value * 1000.0 + .5)); }

    template<class... Values> void Log(int code, Values... values) {
        ++counts_[code];
        digest_.Add(tick_, code);
        digest_.Add(values...);
        if (events_) events_->push_back(Line(tick_, code) + " " + Line(values...));
    }

    void Receive(const relay::Event& event) {
        using relay::EventKind;
        const int code = static_cast<int>(event.kind);
        if (event.kind == EventKind::PendingDropped) {
            tries_ = 0;
            sinceDrop_ = 0.f;
        }
        if (event.kind == EventKind::PhaseChanged) {
            if (event.phase == relay::Phase::Pending) retry_ = 0.f;
            Log(code, event.phase);
        } else if (event.call) {
            const auto& call = *event.call;
            Log(code, call.cause, call.errorCells, (call.explicitCall ? 1 : 0) + (call.queued ? 2 : 0), exact_ ? Bits(call.attention) : 0,
                Bits(call.estimate.x), Bits(call.estimate.z));
        } else if (event.kind == EventKind::SendAwayRequested) {
            if (event.reason != relay::AwayReason::GiveUp) Fade(false);
            Log(code, event.reason);
        } else if (event.kind == EventKind::Perceived) {
            Log(code, director_.Read().noticed);
        } else if (event.kind == EventKind::GuaranteeStepped) {
            Log(code, director_.SweepStep(), event.perceived, event.skipRelax);
        } else Log(code);
    }

    // ---------- Round the director, as the game's component and world do it ----------

    float retry_ = 0.f, sinceDrop_ = 0.f;
    bool firstSendNext_ = false, firstSendDone_ = false;

    bool OnMap() const { return state_ != State::Dormant && state_ != State::Away && state_ != State::Arrive; }

    void Arm(bool hold, bool gentle) {
        ResetEncounter();
        retry_ = sinceDrop_ = 0.f;
        director_.Arm();
        director_.HoldFirstCall(hold);
        firstSendNext_ = gentle && !firstSendDone_;
        heading_ = {};
        state_ = State::Away;
    }

    void Disarm() {
        director_.Disarm();
        state_ = State::Dormant;
        Calm();
        firstSendNext_ = false;
        ResetEncounter();
        retry_ = sinceDrop_ = 0.f;
    }

    void ResetEncounter() {
        pace_.EndVisit();
        timing_ = {};
    }

    void NoteWindow(bool wasOpen) {
        const auto& window = pace_.Window();
        if (wasOpen == window.IsOpen()) return;
        (window.IsOpen() ? opened_ : closed_) = tick_;
        Log(11, window.IsOpen(), window.ClosedBy(), window.Episodes());
    }

    relay::PaceFrame Frame() const {
        return {OnMap(), state_ == State::Chase, state_ == State::BreakDoor, lockedOn_, perceived_, warnStage_, spotting_};
    }

    void TickDirector(float dt) {
        const bool wasOpen = pace_.Window().IsOpen();
        pace_.Tick(director_, dt, Frame());
        NoteWindow(wasOpen);
        if (!director_.Read().armed) return;
        heading_.Sample(dt, feet_);
        director_.SetTier(tier_);
        director_.SetSanctuary(sanctuaryLeft_ > 0);
        const State state = state_;
        const bool present = state == State::Arrive || OnMap();
        director_.SetOnMap(present);
        pace_.Observe(director_, Frame());
        const auto before = timing_;
        timing_.Advance(dt, present, pace_.Chasing(), director_.Numbers().At(tier_));
        if (timing_.LoseCapSeconds() > 0.f && before.LoseCapSeconds() < 0.f) {
            Log(16, Thousandths(timing_.LoseCapSeconds()));
            chaseLeft_ = std::min(chaseLeft_, static_cast<int>(timing_.LoseCapSeconds() * unit_));
        }
        if (timing_.HardEnded() && !before.HardEnded()) Fade(true);

        const auto& read = director_.Read();
        if (read.phase == relay::Phase::Pending && state == State::Away) {
            retry_ -= dt;
            if (read.pendingTime + std::min(dt, 1.f) > director_.Numbers().pendingTimeout) TryPlace(true);
            else if (retry_ <= 0.f) {
                retry_ = .5f;
                TryPlace(false);
            }
        } else if (read.hasQueuedDevice && !read.firstCallHeld && state == State::Away &&
            (read.phase == relay::Phase::Relax || read.phase == relay::Phase::BuildUp)) {
            sinceDrop_ += dt;
            if (sinceDrop_ >= 10.f) {
                sinceDrop_ = 0.f;
                director_.ReleaseQueued();
            }
        }
        director_.Tick(dt);
    }

    void TryPlace(bool relaxed) {
        relay::Call call = *director_.Read().pending;
        const int placement = firstSendNext_ ? 2 : relaxed ? 1 : 0;
        const bool sweep = call.cause == relay::Cause::Sweep && placement != 2;
        const bool found = Finds();
        if (sweep) {
            const auto heading = heading_.Direction(forward_);
            Log(found ? 12 : 13, 1, relaxed, pace_.Sweep(director_).nearest, Thousandths(heading.x), Thousandths(heading.z));
        } else Log(found ? 12 : 13, 0, placement, 0, 0, 0);
        if (!found) return;
        if (sweep) {
            const auto spot = Spot();
            call.estimate = {spot.x + 1.f, 1.f, spot.z + 1.f};
            call.errorCells = 0;
        } else if (call.cause == relay::Cause::Sweep) {
            call.estimate = {feet_.x + forward_.x * 24.f, 0.f, feet_.z + forward_.z * 24.f};
            call.errorCells = 1;
        }
        Come(sweep);
        if (placement == 2) firstSendDone_ = true;
        firstSendNext_ = false;
        ResetEncounter();
        director_.SetOnMap(true);
        director_.ResolvePending(true, call.estimate, call.errorCells);
        const bool wasOpen = pace_.Window().IsOpen();
        pace_.Placed(director_);
        NoteWindow(wasOpen);
    }

    void Device(relay::Point spot) {
        const auto& read = director_.Read();
        if (read.armed && !read.firstCallHeld && OnMap()) {
            const bool canGo = state_ != State::Chase && state_ != State::BreakDoor && state_ != State::Withdraw && !fading_;
            const bool handoffKind = canGo && Roll(2) != 0;
            if (canGo && director_.CanRedispatch()) {
                bool handoff = false;
                if (handoffKind) {
                    handoff = Roll(4) != 0;
                    Log(14, 1, handoff);
                    if (handoff) Come(false);
                }
                director_.RedispatchDevice(spot, handoff);
                if (!handoff) {
                    Log(14, 0, 1);
                    sweeping_ = gaveUp_ = false;
                    Go(State::Hunt, (10 + Roll(20)) * unit_);
                }
                return;
            }
        }
        director_.DeviceTrigger(spot, "glass");
    }

    // ---------- The player ----------

    relay::Point feet_{8.f, 0.f, 8.f}, forward_{0.f, 0.f, 1.f};
    int floor_ = 1, floorLeft_ = 0, wait_ = 0, gateLeft_ = 0, tier_ = 1, nextSanctuary_ = 0, sanctuaryLeft_ = 0, periodLeft_ = 0;
    int nextNoise_ = 0, nextDevice_ = 0, nextTurn_ = 0, walkX_ = 0, walkZ_ = 0;
    bool noisy_ = false;

    // ---------- The Relay ----------

    State state_ = State::Dormant;
    int left_ = 0, beat_ = 0, kind_ = 0, hold_ = 0, chaseLeft_ = 0, tries_ = 0, warnStage_ = 0;
    bool sweeping_ = false, gaveUp_ = false, fading_ = false, hard_ = false, looked_ = false, blocked_ = false;
    bool perceived_ = false, lockedOn_ = false;
    float spotting_ = 0.f;

    void Calm() {
        warnStage_ = 0;
        perceived_ = lockedOn_ = false;
        spotting_ = 0.f;
    }

    bool Finds() {
        if (tries_ == 0) blocked_ = Roll(5) == 0;
        ++tries_;
        if (blocked_ || Roll(3) == 0) return false;
        tries_ = 0;
        return true;
    }

    void Come(bool sweep) {
        state_ = State::Arrive;
        Calm();
        sweeping_ = sweep;
        gaveUp_ = fading_ = hard_ = looked_ = false;
        kind_ = Roll(8);
        left_ = (1 + Roll(4)) * unit_;
        beat_ = hold_ = 0;
    }

    void Fade(bool hard) {
        Log(15, hard);
        fading_ = true;
        hard_ |= hard;
    }

    void Go(State next, int units) {
        state_ = next;
        left_ = units;
    }

    void TickRelay() {
        if (!OnMap() && state_ != State::Arrive) return;
        left_ -= step_;
        switch (state_) {
        case State::Arrive:
            if (left_ <= 0) Go(State::Listen, unit_ * 3 / 2);
            return;
        case State::Chase:
        case State::BreakDoor:
            chaseLeft_ -= step_;
            if (chaseLeft_ <= 0) {
                Calm();
                Go(State::Search, (5 + Roll(8)) * unit_);
            } else if (left_ <= 0) {
                if (state_ == State::Chase) Go(State::BreakDoor, (1 + Roll(4)) * unit_);
                else Go(State::Chase, (3 + Roll(20)) * unit_);
            }
            return;
        case State::Withdraw: {
            if (!looked_ && !hard_ && Roll(6 * unit_) < step_) {
                looked_ = true;
                director_.NotifyWayOutLook();
            }
            if (hard_) left_ = std::min(left_, unit_ / 2);
            if (left_ > 0) return;
            Calm();
            state_ = State::Away;
            const auto why = static_cast<relay::AwayReason>(Roll(7));
            Log(18, why);
            ResetEncounter();
            director_.NotifyAway(why);
            return;
        }
        default: break;
        }
        if (hold_ > 0) {
            hold_ -= step_;
            if (hold_ > 0) return;
            chaseLeft_ = (4 + Roll(40)) * unit_;
            Go(State::Chase, (3 + Roll(20)) * unit_);
            return;
        }
        if ((fading_ && !gaveUp_) || hard_) {
            Go(State::Withdraw, (3 + Roll(12)) * unit_);
            return;
        }
        beat_ -= step_;
        if (beat_ <= 0) {
            beat_ = unit_ / 4 + Roll(2 * unit_);
            Beat();
            if (hold_ > 0) return;
        }
        if (left_ > 0) return;
        if (state_ == State::Listen && !gaveUp_) Go(sweeping_ ? State::Wander : State::Hunt, (10 + Roll(30)) * unit_);
        else if (state_ == State::Listen && Roll(2) == 0) Go(State::Wander, Roll(20) * unit_ + unit_);
        else if (gaveUp_ || Roll(4) == 0) Go(State::Withdraw, (3 + Roll(12)) * unit_);
        else {
            gaveUp_ = true;
            Go(State::Listen, 3 * unit_);
            Log(17);
            director_.NotifyGaveUp();
        }
    }

    void Beat() {
        if (kind_ < 3) return;
        warnStage_ = Roll(kind_ == 3 ? 2 : 3);
        if (kind_ == 5) perceived_ = Roll(2) == 0;
        if (kind_ == 6 && Roll(6) == 0 && director_.Guarantee()) director_.NotePerceived(relay::Noticed::Brownout);
        if (kind_ < 6) return;
        spotting_ = Roll(4) * .25f;
        if (kind_ != 7 || Roll(3) != 0) return;
        lockedOn_ = true;
        spotting_ = 1.f;
        hold_ = unit_ / 2;
        director_.NotifyTargetAcquired();
    }
};

inline std::vector<std::string> PlayPace() {
    std::vector<std::string> lines;
    for (int run = 0; run < PaceRun::Runs; ++run) lines.push_back(PaceRun(run).Play());
    return lines;
}

} // namespace frontrooms::migration::rule_goldens
