#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::relay {

enum class LensMotion { IdleListen, Walk, Run, BreakDoor, Stagger, Search };

class Lens final {
public:
    static constexpr float Standby = .06f;
    // In a dark room of its own the standby is higher, so that its one lamp still reads: far below a ceiling lamp, below a transition.
    static constexpr float DarkStandby = .15f;
    static constexpr float DarkRiseSeconds = .8f;
    static constexpr float DarkFallSeconds = 1.f;
    static constexpr float WalkLevel = .25f;
    static constexpr float Full = 1.f;
    static constexpr float TransitionThreshold = .1f;
    static constexpr float ReducedEnvelopeSeconds = .5f;
    static constexpr int MaxTransitions = 3;

    float Level() const { return lens_.Output(); }
    float Envelope() const { return envelope_; }
    float LightLevel() const { return light_.Output(); }
    bool LightOn() const { return LightLevel() > .02f; }
    float LightIntensity() const { return LightLevel() * 1.6f; }
    float LightRangeMetres() const {
        return Lerp(1.f, 3.f, std::clamp((Level() - WalkLevel) / (Full - WalkLevel), 0.f, 1.f));
    }
    int TransitionsInWindow() { return lens_.CountInWindow(clock_); }

    void Reset() {
        ClearQueue();
        state_ = LensMotion::IdleListen;
        hasState_ = true;
        stateTime_ = 0.f;
        base_ = envelope_ = standby_ = Standby;
        approachSeconds_ = 1.f;
        lens_.Reset(Standby);
        light_.Reset(0.f);
        searchPulses_ = 0;
        reducedSearchSwell_ = false;
    }

    void SearchSnap(bool reduced) {
        if (state_ != LensMotion::Search) return;
        if (reduced) {
            if (!reducedSearchSwell_) {
                reducedSearchSwell_ = true;
                base_ = WalkLevel;
                approachSeconds_ = ReducedEnvelopeSeconds;
            }
            return;
        }
        if (stateTime_ > 2.5f || searchPulses_ >= 3) return;
        ++searchPulses_;
        ClearQueue();
        Push(.35f, .12f);
        Push(base_, .35f);
    }

    void DoorBlow(bool final, bool reduced) {
        ClearQueue();
        if (final && reduced) {
            Push(.6f, ReducedEnvelopeSeconds);
            Push(Full, ReducedEnvelopeSeconds);
        } else if (final) {
            Push(.2f, .06f);
            Push(.2f, .3f, true);
            Push(Full, .08f);
        } else if (!reduced) {
            Push(std::max(envelope_, .5f) * .92f, .05f);
            Push(base_, .15f);
        }
    }

    // inTheDark: the lamps of the cell it stands in are out. Its own cell only, never the player's place or the warning's stage.
    void Tick(float dt, LensMotion next, bool reduced, bool allowWalkLight = true, bool inTheDark = false) {
        dt = std::max(0.f, dt);
        clock_ += dt;
        if (!hasState_) {
            hasState_ = true;
            state_ = next;
            EnterState(next, reduced);
        } else if (next != state_) {
            EnterState(next, reduced);
        }
        stateTime_ += dt;

        const float standbyTo = inTheDark ? DarkStandby : Standby;
        const float standbyStep = (DarkStandby - Standby) * dt / (standbyTo > standby_ ? DarkRiseSeconds : DarkFallSeconds);
        standby_ = std::abs(standbyTo - standby_) <= standbyStep ? standbyTo : standby_ + std::copysign(standbyStep, standbyTo - standby_);
        if (state_ == LensMotion::IdleListen || (state_ == LensMotion::Search && !reducedSearchSwell_)) base_ = standby_;

        float remaining = dt;
        while (remaining > 0.f) {
            if (!segmentActive_) {
                if (queueCount_ == 0) break;
                segment_ = queue_[queueHead_];
                queueHead_ = (queueHead_ + 1) % queue_.size();
                --queueCount_;
                segmentActive_ = true;
                segmentFrom_ = envelope_;
                segmentElapsed_ = 0.f;
            }
            const float step = std::min(remaining, segment_.seconds - segmentElapsed_);
            segmentElapsed_ += step;
            remaining -= step;
            envelope_ = segment_.hold ? segment_.target : Lerp(segmentFrom_, segment_.target, segmentElapsed_ / segment_.seconds);
            if (segmentElapsed_ >= segment_.seconds - 1e-6f) {
                envelope_ = segment_.target;
                segmentActive_ = false;
            }
        }
        if (!segmentActive_ && queueCount_ == 0 && remaining > 0.f) {
            const float rate = .94f / std::max(approachSeconds_, 1e-3f);
            envelope_ += std::clamp(base_ - envelope_, -rate * remaining, rate * remaining);
        }

        lens_.Step(envelope_, dt, clock_, reduced, approachSeconds_);
        light_.Step(AllowsLight(allowWalkLight) ? Level() : 0.f, dt, clock_, reduced, .3f);
    }

private:
    static float Lerp(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.f, 1.f); }

    struct Segment { float target, seconds; bool hold; };

    class Limiter final {
    public:
        explicit Limiter(float start) { Reset(start); }
        float Output() const { return output_; }

        void Reset(float level) {
            output_ = extremum_ = last_ = rampTo_ = level;
            direction_ = 0;
            counted_ = false;
            head_ = count_ = 0;
            ramping_ = false;
        }

        int CountInWindow(float clock) {
            Prune(clock);
            return static_cast<int>(count_);
        }

        void Step(float desired, float dt, float clock, bool reduced, float approachSeconds) {
            if (reduced) Ramp(desired, dt, approachSeconds);
            else Limit(desired, clock);
            Track(clock);
        }

    private:
        float output_ = 0.f, extremum_ = 0.f, last_ = 0.f;
        float rampFrom_ = 0.f, rampTo_ = 0.f, rampElapsed_ = 0.f, rampSeconds_ = 0.f;
        int direction_ = 0;
        bool counted_ = false, ramping_ = false;
        std::array<float, 16> times_{};
        std::size_t head_ = 0, count_ = 0;

        void Prune(float clock) {
            while (count_ > 0 && clock - times_[head_] > 1.f - 1e-4f) {
                head_ = (head_ + 1) % times_.size();
                --count_;
            }
        }

        void Ramp(float desired, float dt, float approachSeconds) {
            if (!ramping_ && std::abs(desired - output_) > .004f) {
                ramping_ = true;
                rampFrom_ = output_;
                rampTo_ = desired;
                rampElapsed_ = 0.f;
                rampSeconds_ = std::max(ReducedEnvelopeSeconds + .02f, std::abs(rampTo_ - rampFrom_) / .94f * approachSeconds);
            }
            if (!ramping_) return;
            rampElapsed_ += dt;
            output_ = Lerp(rampFrom_, rampTo_, rampElapsed_ / rampSeconds_);
            if (rampElapsed_ >= rampSeconds_) {
                output_ = rampTo_;
                ramping_ = false;
            }
        }

        void Limit(float desired, float clock) {
            const int direction = desired > output_ + 1e-5f ? 1 : desired < output_ - 1e-5f ? -1 : 0;
            if (direction != 0) {
                const bool fresh = direction_ == 0 || direction != direction_;
                const float from = fresh ? output_ : extremum_;
                const bool wouldCount = std::abs(desired - from) >= TransitionThreshold && (fresh || !counted_);
                Prune(clock);
                if (wouldCount && count_ >= MaxTransitions)
                    desired = from + static_cast<float>(direction) * (TransitionThreshold - .002f);
            }
            output_ = desired;
        }

        void Track(float clock) {
            const float level = output_;
            if (direction_ == 0 && std::abs(level - extremum_) > 1e-5f) {
                direction_ = level > extremum_ ? 1 : -1;
                counted_ = false;
            } else if ((direction_ > 0 && level < last_ - 1e-5f) || (direction_ < 0 && level > last_ + 1e-5f)) {
                extremum_ = last_;
                direction_ = -direction_;
                counted_ = false;
            }
            if (direction_ != 0 && !counted_ && std::abs(level - extremum_) >= TransitionThreshold) {
                counted_ = true;
                times_[(head_ + count_) % times_.size()] = clock;
                if (count_ < times_.size()) ++count_;
                else head_ = (head_ + 1) % times_.size();
            }
            last_ = level;
        }
    };

    LensMotion state_ = LensMotion::IdleListen;
    bool hasState_ = false, reducedSearchSwell_ = false;
    float stateTime_ = 0.f, clock_ = 0.f;
    float base_ = Standby, approachSeconds_ = 1.f, envelope_ = Standby, standby_ = Standby;
    int searchPulses_ = 0;
    std::array<Segment, 8> queue_{};
    std::size_t queueHead_ = 0, queueCount_ = 0;
    float segmentFrom_ = 0.f, segmentElapsed_ = 0.f;
    bool segmentActive_ = false;
    Segment segment_{};
    Limiter lens_{Standby}, light_{0.f};

    void ClearQueue() {
        queueHead_ = queueCount_ = 0;
        segmentActive_ = false;
    }

    void Push(float target, float seconds, bool hold = false) {
        if (queueCount_ >= queue_.size()) return;
        queue_[(queueHead_ + queueCount_) % queue_.size()] = {target, std::max(seconds, 1e-4f), hold};
        ++queueCount_;
    }

    void EnterState(LensMotion next, bool reduced) {
        const LensMotion previous = state_;
        const float previousBase = base_;
        state_ = next;
        stateTime_ = 0.f;
        searchPulses_ = 0;
        reducedSearchSwell_ = false;
        ClearQueue();
        switch (next) {
        case LensMotion::IdleListen:
        case LensMotion::Search:
            base_ = standby_;
            approachSeconds_ = 1.f;
            break;
        case LensMotion::Walk:
            base_ = WalkLevel;
            approachSeconds_ = .3f;
            break;
        case LensMotion::Run:
            base_ = Full;
            approachSeconds_ = .3f;
            if (previous != LensMotion::BreakDoor && previous != LensMotion::Stagger && envelope_ < .85f) {
                if (reduced) Push(Full, ReducedEnvelopeSeconds);
                else {
                    Push(.9f, .08f);
                    Push(.4f, .12f);
                    Push(Full, .08f);
                }
            }
            break;
        case LensMotion::BreakDoor:
            base_ = Full;
            approachSeconds_ = .3f;
            break;
        case LensMotion::Stagger:
            approachSeconds_ = .3f;
            if (reduced) {
                Push(std::max(.1f, previousBase * .5f), ReducedEnvelopeSeconds);
                Push(previousBase, ReducedEnvelopeSeconds);
            } else {
                Push(.1f, .05f);
                Push(.1f, .3f, true);
                Push(previousBase, .08f);
            }
            break;
        }
    }

    bool AllowsLight(bool walk) const {
        return (walk && state_ == LensMotion::Walk) || state_ == LensMotion::Run ||
            state_ == LensMotion::Stagger;
    }
};

} // namespace frontrooms::migration::relay
