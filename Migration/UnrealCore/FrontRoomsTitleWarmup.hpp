#pragma once

#include <algorithm>
#include <cstdint>

namespace frontrooms::migration {

enum class TitleWarmPhase : std::uint8_t { Ready, FirstTitleDraw, Prebuild, Render, CurtainFade, Playing, Dependencies };

struct TitleWarmOptions final {
    bool allowed = true;
    bool passRegistered = true;
    bool force = false;
    bool editor = false;
    bool retry = false;
    bool hasCurtain = true;
    bool behindTitle = false;
    std::int32_t profileRunSeed = 0;
    bool explicitRunSeed = false;
    bool stagedDependencies = false;
};

struct TitleWarmEvents final {
    bool prebuild = false, beginRender = false, discardPrebuilt = false;
    bool timedOut = false, becameReady = false, start = false, skippedRender = false;
    bool assetCap = false, phoneCap = false, shaderCap = false;
};

struct TitleWarmDependencies final {
    bool preloadsReady = true, phoneReady = true, shadersReady = true;
};

class TitleWarmup final {
public:
    static constexpr float CurtainSeconds = .6f, CurtainSettle = .65f, PromptDelay = 1.f, RenderCap = 60.f;
    static constexpr float PreloadCap = 20.f, PhoneCap = 30.f, ShaderCap = 60.f;
    static constexpr float SlotEastMetres = 384.f, SlotDoorMetres = 18.f;

    TitleWarmPhase Phase() const { return phase_; }
    float SecondsInPhase() const { return phaseTime_; }
    std::int32_t RunSeed() const { return seed_; }
    bool UsesStagedDependencies() const { return options_.behindTitle && options_.stagedDependencies; }
    bool HasReusableSlot() const { return slotBuilt_; }
    bool CanAcceptStart() const { return phase_ != TitleWarmPhase::Playing && (phase_ == TitleWarmPhase::Ready || options_.editor); }
    bool BuildingBehindTitle() const { return options_.behindTitle && phase_ == TitleWarmPhase::Prebuild; }
    bool TitleRunning() const {
        return phase_ == TitleWarmPhase::Ready || phase_ == TitleWarmPhase::Playing || BuildingBehindTitle() ||
            (UsesStagedDependencies() && (phase_ == TitleWarmPhase::Render || phase_ == TitleWarmPhase::Dependencies));
    }
    bool ShowPrompt() const { return phase_ == TitleWarmPhase::Ready && phaseTime_ >= PromptDelay; }
    float CurtainAlpha() const {
        if (TitleRunning() || !options_.hasCurtain) return 0.f;
        return phase_ == TitleWarmPhase::CurtainFade ? std::max(0.f, 1.f - phaseTime_ / CurtainSeconds) : 1.f;
    }

    void Begin(TitleWarmOptions options, std::int32_t launchSeed) {
        options_ = options;
        phase_ = options.allowed && !options.retry && (options.passRegistered || options.force) ? TitleWarmPhase::FirstTitleDraw : TitleWarmPhase::Ready;
        seed_ = options.explicitRunSeed || options.profileRunSeed != 0 ? options.profileRunSeed : std::max(1, launchSeed);
        phaseTime_ = 0.f;
        draws_ = 0;
        slotBuilt_ = false;
        preloadsResolved_ = phoneResolved_ = false;
        shaderWaitFrom_ = -1.f;
    }

    // Once an Editor begins handoff, stop background work without forgetting a complete slot.
    void SetReadyForHandoff() {
        if (phase_ != TitleWarmPhase::Ready) Set(TitleWarmPhase::Ready);
    }

    TitleWarmEvents Tick(float dt, bool titleFrameDrawn, bool prebuildFinished, bool slotBuilt,
        bool renderFinished, bool pressedStart, TitleWarmDependencies dependencies = {}) {
        TitleWarmEvents events;
        phaseTime_ += std::max(dt, 0.f);
        if (UsesStagedDependencies() && phase_ == TitleWarmPhase::Prebuild && prebuildFinished)
            slotBuilt_ = slotBuilt;
        if (pressedStart && phase_ == TitleWarmPhase::Ready) {
            phase_ = TitleWarmPhase::Playing;
            events.start = true;
            return events;
        }
        if (pressedStart && options_.editor && phase_ != TitleWarmPhase::Playing) {
            events.discardPrebuilt = UsesStagedDependencies() ? !slotBuilt_ : slotBuilt_;
            events.becameReady = events.start = true;
            phase_ = TitleWarmPhase::Playing;
            if (!UsesStagedDependencies()) slotBuilt_ = false;
            return events;
        }
        switch (phase_) {
        case TitleWarmPhase::FirstTitleDraw:
            draws_ = titleFrameDrawn ? draws_ + 1 : 0;
            if (draws_ >= 3) {
                if (options_.behindTitle && options_.hasCurtain) Set(TitleWarmPhase::CurtainFade);
                else {
                    Set(TitleWarmPhase::Prebuild);
                    events.prebuild = true;
                }
            }
            break;
        case TitleWarmPhase::Prebuild:
            if (!prebuildFinished) break;
            slotBuilt_ = slotBuilt;
            if (UsesStagedDependencies()) {
                if (slotBuilt_ && options_.passRegistered) {
                    Set(TitleWarmPhase::Render);
                    events.beginRender = true;
                } else {
                    events.skippedRender = true;
                    Set(TitleWarmPhase::Dependencies);
                }
            } else if (options_.behindTitle) {
                events.skippedRender = events.becameReady = true;
                Set(TitleWarmPhase::Ready);
            } else if (slotBuilt_ && options_.passRegistered && options_.hasCurtain) {
                Set(TitleWarmPhase::Render);
                events.beginRender = true;
            } else {
                events.skippedRender = true;
                FinishRender(events);
            }
            break;
        case TitleWarmPhase::Render:
            if (renderFinished) FinishRender(events);
            else if (!options_.editor && phaseTime_ > RenderCap) {
                events.timedOut = true;
                FinishRender(events);
            }
            break;
        case TitleWarmPhase::Dependencies:
            CheckDependencies(dependencies, events);
            break;
        case TitleWarmPhase::CurtainFade:
            if (phaseTime_ >= CurtainSettle) {
                if (options_.behindTitle) {
                    Set(TitleWarmPhase::Prebuild);
                    events.prebuild = true;
                } else {
                    Set(TitleWarmPhase::Ready);
                    events.becameReady = true;
                }
            }
            break;
        default: break;
        }
        return events;
    }

private:
    TitleWarmOptions options_;
    TitleWarmPhase phase_ = TitleWarmPhase::Ready;
    std::int32_t seed_ = 1;
    float phaseTime_ = 0.f;
    float shaderWaitFrom_ = -1.f;
    int draws_ = 0;
    bool slotBuilt_ = false;
    bool preloadsResolved_ = false, phoneResolved_ = false;

    void Set(TitleWarmPhase phase) { phase_ = phase; phaseTime_ = 0.f; }

    void CheckDependencies(TitleWarmDependencies in, TitleWarmEvents& out) {
        if (!preloadsResolved_) {
            if (!in.preloadsReady && phaseTime_ < PreloadCap) return;
            out.assetCap = !in.preloadsReady;
            preloadsResolved_ = true;
        }
        if (!phoneResolved_) {
            if (!in.phoneReady && (options_.editor || phaseTime_ <= PhoneCap)) return;
            out.phoneCap = !in.phoneReady;
            phoneResolved_ = true;
        }
        if (!options_.editor && !in.shadersReady) {
            if (shaderWaitFrom_ < 0.f) shaderWaitFrom_ = phaseTime_;
            if (phaseTime_ - shaderWaitFrom_ < ShaderCap) return;
            out.shaderCap = true;
        }
        Set(TitleWarmPhase::Ready);
        out.becameReady = true;
    }

    void FinishRender(TitleWarmEvents& events) {
        if (UsesStagedDependencies()) {
            Set(TitleWarmPhase::Dependencies);
            return;
        }
        events.discardPrebuilt = slotBuilt_;
        slotBuilt_ = false;
        if (options_.hasCurtain) Set(TitleWarmPhase::CurtainFade);
        else {
            Set(TitleWarmPhase::Ready);
            events.becameReady = true;
        }
    }
};

} // namespace frontrooms::migration
