#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace frontrooms::migration::relay {

enum class Phase : std::uint8_t { Dormant, Relax, BuildUp, Pending, Encounter, Sustain, Fade };
enum class Cause : std::uint8_t { Attention, Device, Sweep, Handoff, Gate, Summon };
enum class Disturbance : std::uint8_t { Walk, Sprint, EaseDoor, Unlock, Barge, Slam, Pry, Other, Rattle, PhoneDock, PhoneBeep };
enum class Source : std::uint8_t { Player, Relay, World };
enum class AwayReason : std::uint8_t { ExitReached, BuildEdge, UnbuiltCell, Watched, Timeout, GiveUp, Test };
enum class EventKind : std::uint8_t { PhaseChanged, DeviceTriggered, CallQueued, Called, DispatchRequested, PendingDropped, SweepRequested, SendAwayRequested, Restore };

struct Point final {
    float x = 0.f, y = 0.f, z = 0.f;
};

struct Call final {
    Point estimate;
    int errorCells = 0;
    Cause cause = Cause::Attention;
    bool explicitCall = false;
    bool queued = false;
    float attention = 0.f;
};

struct Event final {
    EventKind kind;
    Phase phase;
    AwayReason reason = AwayReason::Timeout;
    std::optional<Call> call;
};

struct TierRules final {
    float callThreshold, attentionDecay, peak, onMapCap;
    int redispatchBudget, lockOnCap;
    float chaseCap, relaxSeconds, drySpellSeconds, hearing;
};

struct Rules final {
    // FrontRoomsTierRules.DefaultsV2, used by the pinned Level 0 profile.
    std::array<TierRules, 5> tiers{{
        {60.f, 3.f,    100.f, 75.f,  1, 2, 25.f, 100.f, 240.f, 1.f},
        {56.f, 2.75f, 105.f, 80.f,  1, 2, 27.f, 90.f,  210.f, 1.07f},
        {52.f, 2.5f,  110.f, 90.f,  2, 2, 30.f, 80.f,  180.f, 1.14f},
        {48.f, 2.25f, 115.f, 100.f, 2, 3, 32.f, 70.f,  160.f, 1.21f},
        {45.f, 2.f,   120.f, 110.f, 3, 3, 35.f, 60.f,  140.f, 1.3f},
    }};
    float firstRunGrace = 60.f, pendingTimeout = 10.f, pendingDropAttention = 20.f;
    float sustainSeconds = 4.f, initialAttention = 20.f, maximumAttention = 100.f;

    const TierRules& At(int tier) const { return tiers[std::clamp(tier, 1, static_cast<int>(tiers.size())) - 1]; }
};

struct DirectorState final {
    Phase phase = Phase::Dormant;
    AwayReason fadeReason = AwayReason::Timeout;
    int tier = 1, stage = 0, redispatches = 0, lockOns = 0;
    bool armed = false, onMap = false, inSanctuary = false, firstRunGrace = false, firstCallHeld = false;
    bool warningFelt = false, almostSeen = false, perceived = false;
    std::optional<Call> pending;
    bool hasQueuedDevice = false;
    Point queuedPoint;
    std::string queuedDeviceId;
    float attention = 20.f, pressure = 0.f, phaseTime = 0.f, pendingTime = 0.f, drySpell = 0.f;
    float relaxRemaining = 0.f, encounterTime = 0.f, sustainRemaining = 0.f, chasingTime = 0.f;
};

class Director final {
public:
    using EventSink = std::function<void(const Event&)>;

    explicit Director(Rules rules = {}, int tier = 1) : rules_(std::move(rules)) {
        SetTier(tier);
        state_.attention = rules_.initialAttention;
    }

    const DirectorState& Read() const { return state_; }
    void SetEventSink(EventSink sink) { sink_ = std::move(sink); }
    void SetTier(int tier) { state_.tier = std::clamp(tier, 1, static_cast<int>(rules_.tiers.size())); }
    void SetOnMap(bool value) { state_.onMap = value; }
    void SetSanctuary(bool value) { state_.inSanctuary = value; }

    void Arm() {
        if (state_.armed) return;
        state_.armed = true;
        state_.firstRunGrace = true;
        state_.attention = rules_.initialAttention;
        state_.pressure = 0.f;
        state_.drySpell = 0.f;
        state_.relaxRemaining = std::max(0.f, rules_.firstRunGrace);
        SetPhase(Phase::Relax);
    }

    void Disarm() {
        DirectorState reset;
        // The source does not rewind its internal clock or the last reason on a floor change.
        reset.phase = state_.phase;
        reset.phaseTime = state_.phaseTime;
        reset.fadeReason = state_.fadeReason;
        reset.tier = state_.tier;
        reset.attention = rules_.initialAttention;
        state_ = std::move(reset);
        lastGain_ = -std::numeric_limits<float>::infinity();
        memories_.clear();
        SetPhase(Phase::Dormant);
    }

    void HoldFirstCall(bool value) {
        if (state_.firstCallHeld == value) return;
        state_.firstCallHeld = value;
        if (!value) ReleaseQueued();
    }

    bool ForceCall(Point point, int errorCells, Cause cause, bool explicitCall) {
        if (!AwayCanCall()) return false;
        BeginPending(MakeCall(point, errorCells, cause, explicitCall, false));
        return true;
    }

    bool ReleaseQueued() {
        if (!state_.hasQueuedDevice || !AwayCanCall()) return false;
        const Call queued = MakeCall(state_.queuedPoint, 0, Cause::Device, true, true);
        state_.hasQueuedDevice = false;
        state_.queuedDeviceId.clear();
        BeginPending(queued);
        return true;
    }

    void Tick(float deltaTime) {
        if (!state_.armed || !(deltaTime > 0.f)) return;
        const float dt = std::min(deltaTime, 1.f);
        clock_ += dt;
        state_.phaseTime += dt;
        Prune();
        const TierRules& tier = rules_.At(state_.tier);

        if (state_.phase == Phase::Relax) {
            state_.relaxRemaining = std::max(0.f, state_.relaxRemaining - dt);
            if (state_.relaxRemaining == 0.f) {
                state_.firstRunGrace = false;
                state_.drySpell = 0.f;
                SetPhase(Phase::BuildUp);
            }
        } else if (state_.phase == Phase::BuildUp) {
            if (lastGain_ != -std::numeric_limits<float>::infinity() && clock_ - lastGain_ >= 3.f)
                state_.attention = std::max(0.f, state_.attention - tier.attentionDecay * dt);
            if (!state_.inSanctuary && !state_.firstCallHeld) {
                state_.drySpell += dt;
                if (state_.drySpell >= tier.drySpellSeconds) RequestSweep();
            }
            if (state_.attention >= tier.callThreshold) RequestAttention();
        } else if (state_.phase == Phase::Pending) {
            state_.pendingTime += dt;
            if (state_.pendingTime > rules_.pendingTimeout) DropPending();
        } else if (state_.phase == Phase::Encounter || state_.phase == Phase::Sustain) {
            TickEncounter(dt, tier);
        }
    }

    void Disturb(Disturbance kind, Point point, Source source = Source::Player, bool sanctuary = false) {
        if (!state_.armed || source != Source::Player || state_.phase != Phase::BuildUp || state_.onMap ||
            sanctuary || state_.inSanctuary) return;
        const float gain = Gain(kind);
        if (gain <= 0.f) return;

        state_.attention = std::clamp(state_.attention + gain, 0.f, rules_.maximumAttention);
        lastGain_ = clock_;
        memories_.push_back({point, gain, kind == Disturbance::Sprint ? 2 : 1, clock_});
        if (state_.attention >= rules_.At(state_.tier).callThreshold) RequestAttention();
    }

    bool DeviceTrigger(Point point, std::string deviceId = {}) {
        if (!state_.armed) return false;
        const Call call = MakeCall(point, 0, Cause::Device, true, false);
        Emit(EventKind::DeviceTriggered, call);
        if (!state_.onMap && !state_.firstCallHeld && state_.phase != Phase::Pending && state_.phase != Phase::Fade) {
            BeginPending(call);
            return true;
        }
        state_.hasQueuedDevice = true;
        state_.queuedPoint = point;
        state_.queuedDeviceId = std::move(deviceId);
        Emit(EventKind::CallQueued, MakeCall(point, 0, Cause::Device, true, true));
        return false;
    }

    bool ResolvePending(bool accepted, Point estimate = {}, int errorCells = 0) {
        if (!accepted || state_.phase != Phase::Pending || !state_.pending) return false;
        Call call = *state_.pending;
        if (estimate.x * estimate.x + estimate.y * estimate.y + estimate.z * estimate.z >= 1e-10f) {
            call.estimate = estimate;
            call.errorCells = std::max(0, errorCells);
        }
        state_.pending.reset();
        state_.pendingTime = 0.f;
        state_.drySpell = 0.f;
        SetPhase(Phase::Encounter);
        state_.encounterTime = 0.f;
        if (call.cause == Cause::Handoff) ++state_.redispatches;
        Dispatch(call);
        if (call.cause == Cause::Sweep) Emit(EventKind::SweepRequested, call);
        return true;
    }

    void NotifyStage(int stage) {
        if (!state_.armed || !state_.onMap) return;
        state_.stage = std::clamp(stage, 0, 3);
        if (state_.stage >= 1) state_.warningFelt = true;
    }

    void NotifyPlayerPerceivesRelay(bool value) { state_.perceived = value; }
    void NotifyAlmostSeen(bool value) { state_.almostSeen = value; }

    void NotifyTargetAcquired() {
        if (!OnMapEncounter()) return;
        state_.warningFelt = true;
        state_.pressure = std::min(rules_.At(state_.tier).peak, state_.pressure + 15.f);
    }

    void NotifyChaseStarted() {
        if (!OnMapEncounter()) return;
        lockOnCounted_ = false;
        state_.chasingTime = .0001f;
    }

    void NotifyWayOutLook() {
        if (state_.armed && state_.onMap) ++state_.lockOns;
    }

    void NotifyChaseEnded() {
        state_.chasingTime = 0.f;
        lockOnCounted_ = false;
        if (state_.lockOns >= rules_.At(state_.tier).lockOnCap &&
            (state_.phase == Phase::Encounter || state_.phase == Phase::Sustain)) EnterFade();
    }

    bool CanRedispatch() const {
        return state_.armed && state_.onMap && !state_.firstCallHeld &&
            state_.redispatches < rules_.At(state_.tier).redispatchBudget &&
            (state_.phase == Phase::Encounter || state_.phase == Phase::Sustain ||
             (state_.phase == Phase::Fade && state_.fadeReason == AwayReason::GiveUp));
    }

    std::optional<Call> RedispatchDevice(Point point, bool handoff) {
        if (!CanRedispatch()) return std::nullopt;
        ++state_.redispatches;
        const Call device = MakeCall(point, 0, Cause::Device, true, false);
        Emit(EventKind::DeviceTriggered, device);
        if (state_.phase == Phase::Fade) SetPhase(Phase::Encounter);
        const Call next = handoff ? MakeCall(point, 0, Cause::Handoff, true, false) : device;
        Dispatch(next);
        return next;
    }

    bool RequestHandoff(Point estimate, int errorCells = 0) {
        if (!state_.armed || !state_.onMap || state_.phase != Phase::Encounter || state_.stage != 0 ||
            state_.redispatches >= rules_.At(state_.tier).redispatchBudget) return false;
        ++state_.redispatches;
        Dispatch(MakeCall(estimate, errorCells, Cause::Handoff, true, false));
        return true;
    }

    void NotifyGaveUp() {
        if (state_.armed && (state_.phase == Phase::Encounter || state_.phase == Phase::Fade)) EnterFade(AwayReason::GiveUp);
    }

    void NotifyAway(AwayReason reason) {
        if (!state_.armed) return;
        const bool shouldRestore = state_.warningFelt;
        state_.onMap = state_.warningFelt = state_.almostSeen = state_.perceived = false;
        state_.stage = state_.lockOns = state_.redispatches = 0;
        state_.pressure = state_.encounterTime = state_.sustainRemaining = state_.chasingTime = state_.drySpell = 0.f;
        state_.attention = rules_.initialAttention;
        state_.relaxRemaining = rules_.At(state_.tier).relaxSeconds;
        if (reason == AwayReason::UnbuiltCell) state_.relaxRemaining *= .5f;
        SetPhase(Phase::Relax);
        if (shouldRestore) Emit(EventKind::Restore);
        if (state_.hasQueuedDevice && !state_.firstCallHeld) {
            const Call queued = MakeCall(state_.queuedPoint, 0, Cause::Device, true, true);
            state_.hasQueuedDevice = false;
            state_.queuedDeviceId.clear();
            BeginPending(queued);
        }
    }

private:
    struct Memory final { Point point; float gain; int errorCells; float at; };
    Rules rules_;
    DirectorState state_;
    EventSink sink_;
    std::vector<Memory> memories_;
    float clock_ = 0.f, lastGain_ = -std::numeric_limits<float>::infinity();
    bool lockOnCounted_ = false;

    bool OnMapEncounter() const {
        return state_.armed && state_.onMap && (state_.phase == Phase::Encounter || state_.phase == Phase::Sustain);
    }

    bool AwayCanCall() const {
        return state_.armed && !state_.onMap && !state_.pending && !state_.firstCallHeld &&
            (state_.phase == Phase::Relax || state_.phase == Phase::BuildUp);
    }

    void Emit(EventKind kind, std::optional<Call> call = {}, AwayReason reason = AwayReason::Timeout) const {
        if (sink_) sink_(Event{kind, state_.phase, reason, call});
    }

    void SetPhase(Phase phase) {
        if (state_.phase == phase) return;
        state_.phase = phase;
        state_.phaseTime = 0.f;
        Emit(EventKind::PhaseChanged);
    }

    Call MakeCall(Point point, int errorCells, Cause cause, bool explicitCall, bool queued) const {
        return Call{point, std::max(0, errorCells), cause, explicitCall, queued, state_.attention};
    }

    void Dispatch(Call call) {
        Emit(EventKind::Called, call);
        Emit(EventKind::DispatchRequested, call);
    }

    void BeginPending(Call call) {
        state_.pending = call;
        state_.pendingTime = 0.f;
        SetPhase(Phase::Pending);
        Emit(EventKind::CallQueued, call);
    }

    void DropPending() {
        if (!state_.pending) return;
        const Call dropped = *state_.pending;
        state_.pending.reset();
        state_.pendingTime = 0.f;
        state_.attention = std::max(0.f, rules_.At(state_.tier).callThreshold - rules_.pendingDropAttention);
        SetPhase(Phase::BuildUp);
        Emit(EventKind::PendingDropped, dropped);
        if (dropped.cause == Cause::Device) {
            state_.hasQueuedDevice = true;
            state_.queuedPoint = dropped.estimate;
        }
    }

    void EnterFade(AwayReason reason = AwayReason::Timeout) {
        if (state_.phase == Phase::Fade) return;
        state_.fadeReason = reason;
        SetPhase(Phase::Fade);
        Emit(EventKind::SendAwayRequested, {}, reason);
    }

    void TickEncounter(float dt, const TierRules& tier) {
        state_.encounterTime += dt;
        float rate = state_.stage >= 2 ? 2.5f : state_.stage == 1 ? 1.f : 0.f;
        if (state_.perceived) rate = std::max(rate, 4.f);
        if (state_.almostSeen && (state_.stage >= 2 || state_.perceived)) rate = std::max(rate, 5.f);
        if (state_.chasingTime > 0.f) rate = std::max(rate, 6.f);
        state_.pressure = std::min(tier.peak, state_.pressure + rate * dt);

        if (state_.phase == Phase::Encounter) {
            if (state_.pressure >= tier.peak || state_.encounterTime >= tier.onMapCap) {
                state_.sustainRemaining = std::max(0.f, rules_.sustainSeconds);
                SetPhase(Phase::Sustain);
            }
        } else {
            state_.sustainRemaining = std::max(0.f, state_.sustainRemaining - dt);
            if (state_.sustainRemaining == 0.f) EnterFade();
        }
        if (state_.chasingTime > 0.f) {
            state_.chasingTime += dt;
            if (!lockOnCounted_ && state_.chasingTime >= 5.f) {
                lockOnCounted_ = true;
                ++state_.lockOns;
            }
            if (state_.chasingTime >= tier.chaseCap) EnterFade();
        }
    }

    void RequestAttention() {
        if (state_.phase != Phase::BuildUp || !AwayCanCall()) return;
        const auto [point, error] = Estimate();
        BeginPending(MakeCall(point, error, Cause::Attention, false, false));
    }

    void RequestSweep() {
        if (state_.phase != Phase::BuildUp || !AwayCanCall()) return;
        state_.drySpell = 0.f;
        BeginPending(MakeCall(Estimate().first, 0, Cause::Sweep, false, false));
    }

    void Prune() {
        std::erase_if(memories_, [this](const Memory& memory) { return clock_ - memory.at > 10.f; });
    }

    std::pair<Point, int> Estimate() {
        Prune();
        Point sum;
        float total = 0.f;
        int error = 0;
        for (const Memory& memory : memories_) {
            sum.x += memory.point.x * memory.gain;
            sum.y += memory.point.y * memory.gain;
            sum.z += memory.point.z * memory.gain;
            total += memory.gain;
            error = std::max(error, memory.errorCells);
        }
        if (total > 0.f) return {{sum.x / total, sum.y / total, sum.z / total}, error};
        return {{}, 0};
    }

    static float Gain(Disturbance kind) {
        switch (kind) {
        case Disturbance::Sprint: return 3.f;
        case Disturbance::EaseDoor:
        case Disturbance::Unlock:
        case Disturbance::Rattle:
        case Disturbance::PhoneDock:
        case Disturbance::PhoneBeep: return 1.f;
        case Disturbance::Barge:
        case Disturbance::Pry: return 8.f;
        case Disturbance::Slam: return 12.f;
        default: return 0.f;
        }
    }
};

}  // namespace frontrooms::migration::relay
