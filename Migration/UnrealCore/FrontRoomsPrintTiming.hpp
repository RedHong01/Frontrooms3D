#pragma once

#include "FrontRoomsTitleProgramme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace frontrooms::migration::print_timing {

inline constexpr std::int32_t DefaultSeed = 1990;
inline constexpr double Tau = 2.0 * std::numbers::pi;

struct Range final {
    float low = 0.f, high = 0.f;
};

struct PrintState final {
    double frame = 0.0;
    int count = 0;
    double warpPhase = 0.0;
    float warpAmplitude = 0.f, warpWavelength = 0.f, warpEnable = 0.f;
};

inline double Wrap(double value, double range) {
    return range <= 0.0 ? 0.0 : value - range * std::floor(value / range);
}

inline double Smooth(double t) {
    return t * t * (3.0 - 2.0 * t);
}

inline double NextWait(title_detail::UnityRandom& rng, Range range) {
    return range.low + rng.NextDouble() * std::max(0.f, range.high - range.low);
}

class HoldAndJump final {
public:
    Range holdSeconds{45.f, 90.f};
    float blendSeconds = 1.2f;
    bool automatic = true;
    std::int32_t seed = DefaultSeed;

    void Reset() {
        progress_ = -1.0;
        holdLeft_ = NextHold();
    }

    void BeginBlend(const PrintState& state) {
        if (progress_ >= 0.0 || state.count < 2) return;
        const double roundedDown = std::floor(state.frame);
        const double fraction = state.frame - roundedDown;
        from_ = roundedDown + ((fraction > .5 || (fraction == .5 && std::fmod(roundedDown, 2.0) != 0.0)) ? 1.0 : 0.0);
        progress_ = 0.0;
    }

    void Tick(PrintState& state, double dt) {
        if (state.count < 2) return;
        if (progress_ >= 0.0) {
            progress_ = std::min(1.0, progress_ + dt / std::max(blendSeconds, .01f));
            state.frame = from_ + Smooth(progress_);
            if (progress_ >= 1.0) {
                state.frame = Wrap(from_ + 1.0, state.count);
                progress_ = -1.0;
                holdLeft_ = NextHold();
            }
        } else if (automatic && (holdLeft_ -= dt) <= 0.0) {
            BeginBlend(state);
        }
    }

    double HoldLeft() const { return holdLeft_; }

private:
    std::optional<title_detail::UnityRandom> rng_;
    double holdLeft_ = 0.0, from_ = 0.0, progress_ = -1.0;

    double NextHold() {
        if (!rng_) rng_.emplace(seed);
        return NextWait(*rng_, holdSeconds);
    }
};

enum class HoldReason : std::uint8_t { Warn, Chase, Cue, Reduce };

class HoldGate final {
public:
    explicit HoldGate(Range quiet = {3.f, 6.5f}, std::int32_t seed = DefaultSeed)
        : quiet_(quiet), rng_(seed) {}

    bool Held() const { return !holds_.empty() || resumeIn_ > 0.0; }
    bool AtK00() const { return ramp_ <= 0.0; }
    bool FullyLive() const { return !Held() && ramp_ >= 1.0; }
    double ResumeIn() const { return resumeIn_; }

    void SetHold(std::string_view reason, bool on) {
        const bool was = !holds_.empty();
        if (on) holds_.emplace(reason);
        else if (const auto found = holds_.find(reason); found != holds_.end()) holds_.erase(found);
        if (!holds_.empty()) resumeIn_ = -1.0;
        else if (was) resumeIn_ = NextWait(rng_, quiet_);
    }

    void SetHold(HoldReason reason, bool on) {
        static constexpr std::array<std::string_view, 4> names{"warn", "chase", "cue", "reduce"};
        SetHold(names[static_cast<std::size_t>(reason)], on);
    }

    void Clear() {
        holds_.clear();
        resumeIn_ = -1.0;
    }

    float Tick(double dt, float blendSeconds) {
        if (holds_.empty() && resumeIn_ > 0.0 && (resumeIn_ -= dt) <= 0.0) resumeIn_ = -1.0;
        const double rate = dt / std::max(blendSeconds, .01f);
        ramp_ = Held() ? std::max(0.0, ramp_ - rate) : std::min(1.0, ramp_ + rate);
        return static_cast<float>(Smooth(ramp_));
    }

private:
    std::set<std::string, std::less<>> holds_;
    Range quiet_;
    title_detail::UnityRandom rng_;
    double ramp_ = 1.0, resumeIn_ = -1.0;
};

struct Drift final {
    float amplitude = .004f, wavelength = 1.5f, phaseRate = .15f;
};

struct Config final {
    Range holdSeconds{45.f, 90.f}, quietSeconds{3.f, 6.5f};
    float blendSeconds = 1.2f;
    std::int32_t jumpSeed = DefaultSeed;
    bool automatic = true;
    Drift drift;
    float rollPhaseFrames = 0.f;
};

struct FrameOutput final {
    // The pinned shader only reads PrintClock; PrintWarp is preserved CPU output.
    std::array<float, 4> printClock{};
    std::array<float, 4> printWarp{};
};

enum class HunterState : std::uint8_t { Other, Chase, BreakDoor };

class Driver final {
public:
    explicit Driver(Config config = {}) : config_(config), gate_(config.quietSeconds) {
        jumps_.holdSeconds = config.holdSeconds;
        jumps_.blendSeconds = config.blendSeconds;
        jumps_.seed = config.jumpSeed;
        jumps_.automatic = config.automatic;
    }

    const PrintState& State() const { return state_; }
    const FrameOutput& Output() const { return output_; }
    const HoldGate& Gate() const { return gate_; }
    const HoldAndJump& Jumps() const { return jumps_; }
    bool Frozen() const { return frozen_; }

    void Bind(int count) {
        state_ = {};
        state_.count = count;
        jumps_.Reset();
        Push(count > 0 ? 1.f : 0.f);
    }

    void StartRun(bool hasHunter) {
        EndRun();
        hasHunter_ = hasHunter;
        frozen_ = false;
    }

    void EndRun() {
        if (hasHunter_) {
            hasHunter_ = false;
            state_.frame = 0.0;
            jumps_.Reset();
        }
        gate_.Clear();
        reduceHeld_ = false;
    }

    void SetPaused(bool paused) { paused_ = paused; }
    void Catch() { frozen_ = true; }

    void SetHold(std::string_view reason, bool on) { gate_.SetHold(reason, on); }
    void SetHold(HoldReason reason, bool on) { gate_.SetHold(reason, on); }
    void WarnStage(int stage) { SetHold(HoldReason::Warn, stage >= 1); }

    void SetHunterState(HunterState state) {
        if (state != HunterState::BreakDoor) SetHold(HoldReason::Chase, state == HunterState::Chase);
    }

    void JumpNext(bool reduceMotion) {
        if (!reduceMotion) jumps_.BeginBlend(state_);
    }

    void CutTo(int slice) {
        if (state_.count == 0) return;
        state_.frame = Wrap(slice, state_.count);
        jumps_.Reset();
    }

    const FrameOutput& Tick(float frameSeconds, bool reduceMotion) {
        if (state_.count == 0) return output_;
        const double dt = frozen_ || paused_ ? 0.0 : frameSeconds;
        if (reduceMotion != reduceHeld_) {
            reduceHeld_ = reduceMotion;
            gate_.SetHold(HoldReason::Reduce, reduceMotion);
        }
        // Under pause only the fade down to K00 may advance; Caught stops even that fade.
        const double gateDt = frozen_ || (paused_ && (!gate_.Held() || gate_.AtK00())) ? 0.0 : frameSeconds;
        const float live = gate_.Tick(gateDt, jumps_.blendSeconds);
        if (gate_.Held() && gate_.AtK00() && state_.frame != 0.0) CutTo(0);

        if (reduceMotion) state_.warpEnable = 0.f;
        else {
            if (gate_.FullyLive() && hasHunter_) jumps_.Tick(state_, dt);
            state_.warpAmplitude = config_.drift.amplitude * live;
            state_.warpWavelength = config_.drift.wavelength;
            state_.warpEnable = 1.f;
            state_.warpPhase += config_.drift.phaseRate * dt;
        }
        state_.frame = Wrap(state_.frame, state_.count);
        state_.warpPhase = Wrap(state_.warpPhase, Tau);
        Push(live);
        return output_;
    }

private:
    Config config_;
    PrintState state_;
    FrameOutput output_;
    HoldAndJump jumps_;
    HoldGate gate_;
    bool frozen_ = false, paused_ = false, reduceHeld_ = false, hasHunter_ = false;

    void Push(float live) {
        output_.printClock = {static_cast<float>(state_.frame), static_cast<float>(state_.count), config_.rollPhaseFrames, live};
        output_.printWarp = {state_.warpAmplitude, static_cast<float>(state_.warpPhase),
                             std::max(state_.warpWavelength, .05f), state_.warpEnable};
    }
};

} // namespace frontrooms::migration::print_timing
