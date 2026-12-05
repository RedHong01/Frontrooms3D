#pragma once

#include <algorithm>
#include <cstdint>

namespace frontrooms::migration {

enum class TitleWarmPhase : std::uint8_t { Ready, FirstTitleDraw, Prebuild, Render, CurtainFade, Playing };

struct TitleWarmOptions final {
    bool allowed = true;
    bool passRegistered = true;
    bool force = false;
    bool editor = false;
    bool retry = false;
    bool hasCurtain = true;
    std::int32_t profileRunSeed = 0;
    bool explicitRunSeed = false;
};

struct TitleWarmEvents final {
    bool prebuild = false, beginRender = false, discardPrebuilt = false;
    bool timedOut = false, becameReady = false, start = false, skippedRender = false;
};

class TitleWarmup final {
public:
    static constexpr float CurtainSeconds = .6f, CurtainSettle = .65f, PromptDelay = 1.f, RenderCap = 60.f;
    static constexpr float SlotEastMetres = 384.f, SlotDoorMetres = 18.f;

    TitleWarmPhase Phase() const { return phase_; }
    std::int32_t RunSeed() const { return seed_; }
    bool TitleRunning() const { return phase_ == TitleWarmPhase::Ready || phase_ == TitleWarmPhase::Playing; }
    bool ShowPrompt() const { return phase_ == TitleWarmPhase::Ready && phaseTime_ >= PromptDelay; }
    float CurtainAlpha() const {
        if (phase_ == TitleWarmPhase::Ready || phase_ == TitleWarmPhase::Playing || !options_.hasCurtain) return 0.f;
        return phase_ == TitleWarmPhase::CurtainFade ? std::max(0.f, 1.f - phaseTime_ / CurtainSeconds) : 1.f;
    }

    void Begin(TitleWarmOptions options, std::int32_t launchSeed) {
        options_ = options;
        phase_ = options.allowed && !options.retry && (options.passRegistered || options.force) ? TitleWarmPhase::FirstTitleDraw : TitleWarmPhase::Ready;
        seed_ = options.explicitRunSeed || options.profileRunSeed != 0 ? options.profileRunSeed : std::max(1, launchSeed);
        phaseTime_ = 0.f;
        draws_ = 0;
        slotBuilt_ = false;
    }

    TitleWarmEvents Tick(float dt, bool titleFrameDrawn, bool prebuildFinished, bool slotBuilt, bool renderFinished, bool pressedStart) {
        TitleWarmEvents events;
        phaseTime_ += std::max(dt, 0.f);
        if (pressedStart && phase_ == TitleWarmPhase::Ready) {
            phase_ = TitleWarmPhase::Playing;
            events.start = true;
            return events;
        }
        if (pressedStart && options_.editor && phase_ != TitleWarmPhase::Playing) {
            events.discardPrebuilt = slotBuilt_;
            events.becameReady = events.start = true;
            phase_ = TitleWarmPhase::Playing;
            slotBuilt_ = false;
            return events;
        }
        switch (phase_) {
        case TitleWarmPhase::FirstTitleDraw:
            if (titleFrameDrawn && ++draws_ >= 3) {
                Set(TitleWarmPhase::Prebuild);
                events.prebuild = true;
            }
            break;
        case TitleWarmPhase::Prebuild:
            if (!prebuildFinished) break;
            slotBuilt_ = slotBuilt;
            if (slotBuilt_ && options_.passRegistered && options_.hasCurtain) {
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
        case TitleWarmPhase::CurtainFade:
            if (phaseTime_ >= CurtainSettle) {
                Set(TitleWarmPhase::Ready);
                events.becameReady = true;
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
    int draws_ = 0;
    bool slotBuilt_ = false;

    void Set(TitleWarmPhase phase) { phase_ = phase; phaseTime_ = 0.f; }

    void FinishRender(TitleWarmEvents& events) {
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
