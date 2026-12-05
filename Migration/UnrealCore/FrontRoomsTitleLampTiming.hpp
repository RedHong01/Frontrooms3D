#pragma once

#include "FrontRoomsLampPerlin.hpp"
#include "FrontRoomsTitleProgramme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace frontrooms::migration {

enum class TitleLampRule : std::uint8_t { Standard, Shift, Office, Run, Exit };
enum class TitleLampPhase : std::uint8_t { Off, Waiting, Striking, Rising, Steady, Unstable, Dead };

struct TitleLampOdds final {
    float dead = .02f;
    float unstable = .10f;
};

struct TitleLampRoomProfile final {
    TitleLampRule rule = TitleLampRule::Standard;
    std::optional<TitleFamily> vignetteFamily;
    // Vignette JSON provides the actual odds, including different outcomes when authored lamps are absent.
    std::optional<TitleLampOdds> vignetteOdds;
    int vignetteLightCount = 0;
    bool ownLamps = false;
    bool chase = false;
    bool poolDoorReveal = false;
};

struct TitleLampProfile final {
    int channel = 0;
    int flickers = 0;
    float delay = 0.f;
    float period = .16f;
    float onFraction = .5f;
    float flickerPhase = 0.f;
    float riseSeconds = .4f;
    float noisePhase = 0.f;
    bool dead = false;
    bool unstable = false;
};

namespace title_lamp_detail {

constexpr TitleLampOdds RuleOdds(TitleLampRule rule) {
    switch (rule) {
    case TitleLampRule::Shift: return {.10f, .32f};
    case TitleLampRule::Office: return {.03f, .06f};
    case TitleLampRule::Run: return {.70f, .45f};
    case TitleLampRule::Exit: return {0.f, .05f};
    default: return {};
    }
}

constexpr float Hash01(std::uint32_t key, std::uint32_t salt) {
    constexpr std::uint32_t LightRandomSeed = 24017;
    std::uint32_t value = key * 92821u + salt * 68917u + LightRandomSeed;
    value ^= value >> 16;
    value *= 2246822519u;
    value ^= value >> 13;
    value *= 3266489917u;
    value ^= value >> 16;
    return static_cast<float>(value & 0x00ffffffu) / 16777215.f;
}

constexpr float Lerp(float first, float last, float position) {
    return first + (last - first) * std::clamp(position, 0.f, 1.f);
}

inline float Sin(float value) {
    return static_cast<float>(std::sin(static_cast<double>(value)));
}

} // namespace title_lamp_detail

// The original slot channel, including empty channels before it, determines the ballast seed.
constexpr TitleLampProfile MakeTitleLampProfile(std::int32_t sequence, int channel, const TitleLampRoomProfile& room,
    bool poolNiche = false) {
    using namespace title_lamp_detail;
    const auto key = static_cast<std::uint32_t>(std::max(0, sequence)) * 16u + static_cast<std::uint32_t>(channel);
    const TitleLampOdds odds = room.vignetteOdds.value_or(RuleOdds(room.rule));
    const float band = Hash01(key, 11);
    TitleLampProfile lamp;
    lamp.channel = channel;
    lamp.flickers = band < .27f ? 0 : band < .58f ? 1 :
        band < .87f ? 2 + static_cast<int>(Hash01(key, 23) * 3.f) : 2 + static_cast<int>(Hash01(key, 29) * 4.f);
    lamp.period = Lerp(.13f, .34f, Hash01(key, 37));
    lamp.onFraction = Lerp(.20f, .50f, Hash01(key, 41));
    lamp.flickerPhase = Hash01(key, 73) * lamp.period;
    lamp.riseSeconds = Lerp(.45f, 1.6f, Hash01(key, 47));
    lamp.noisePhase = Hash01(key, 53) * 19.f;
    lamp.delay = Lerp(.4f, 2.2f, Hash01(key, 59));
    lamp.dead = Hash01(key, 79) < odds.dead;
    lamp.unstable = !lamp.dead && Hash01(key, 83) < odds.unstable;

    if (room.poolDoorReveal) {
        lamp.flickers = 0;
        return lamp;
    }
    if (!room.vignetteFamily) return lamp;
    const TitleFamily family = *room.vignetteFamily;
    const bool isPool = family == TitleFamily::Pool || family == TitleFamily::DarkPool;
    const bool ownChannel = channel < room.vignetteLightCount;
    if (room.ownLamps && isPool) {
        if (ownChannel) {
            lamp.flickers = 0;
            lamp.unstable = false;
            if (poolNiche) lamp.dead = false;
        }
        return lamp;
    }
    if (family == TitleFamily::Dock) {
        if (ownChannel) {
            if (channel < 9) lamp.flickers = std::min(lamp.flickers, 1);
            else {
                lamp.flickers = 0;
                lamp.unstable = false;
                lamp.riseSeconds = channel == 9 ? .25f : .3f;
                if (channel > 9) {
                    lamp.delay = 0.f;
                    lamp.dead = false;
                }
            }
        }
        return lamp;
    }
    if (isPool || family == TitleFamily::Waiting) {
        lamp.flickers = std::min(lamp.flickers, 1);
        return lamp;
    }
    if (room.chase && ownChannel) {
        lamp.delay = .45f + .15f * static_cast<float>(channel);
        lamp.flickers = 1;
        lamp.period = .16f;
        lamp.onFraction = .5f;
        lamp.flickerPhase = 0.f;
        lamp.riseSeconds = .4f;
        lamp.dead = false;
        lamp.unstable = false;
    }
    return lamp;
}

class TitleLampTiming final {
public:
    explicit constexpr TitleLampTiming(TitleLampProfile profile = {})
        : profile_(profile), delay_(profile.delay) {}

    constexpr TitleLampPhase State() const { return state_; }
    constexpr float Level() const { return level_; }
    constexpr bool Enabled() const { return enabled_; }

    constexpr void Schedule() {
        if (state_ == TitleLampPhase::Off) state_ = TitleLampPhase::Waiting;
    }

    constexpr void ActivateImmediately() {
        if (profile_.dead) {
            state_ = TitleLampPhase::Dead;
            Output(0.f, false);
        } else if (profile_.unstable) {
            state_ = TitleLampPhase::Unstable;
            Output(.4f, true);
        } else {
            state_ = TitleLampPhase::Steady;
            Output(1.f, true);
        }
    }

    void Tick(float dt) {
        using namespace title_lamp_detail;
        switch (state_) {
        case TitleLampPhase::Waiting:
            delay_ -= dt;
            if (delay_ > 0.f) return;
            if (profile_.dead) {
                state_ = TitleLampPhase::Dead;
                Output(0.f, false);
                return;
            }
            flickerElapsed_ = 0.f;
            riseProgress_ = 0.f;
            riseFrom_ = 0.f;
            state_ = profile_.flickers > 0 ? TitleLampPhase::Striking : TitleLampPhase::Rising;
            return;
        case TitleLampPhase::Striking:
            flickerElapsed_ += dt;
            if (flickerElapsed_ < static_cast<float>(profile_.flickers) * profile_.period) {
                const float pulse = std::fmod(flickerElapsed_ + profile_.flickerPhase, profile_.period);
                Output(pulse < profile_.period * profile_.onFraction ? .92f : .035f, true);
                return;
            }
            riseFrom_ = .35f;
            riseProgress_ = 0.f;
            state_ = TitleLampPhase::Rising;
            return;
        case TitleLampPhase::Rising: {
            const float delta = dt / profile_.riseSeconds;
            riseProgress_ = 1.f - riseProgress_ <= delta ? 1.f : riseProgress_ + delta;
            const float eased = riseProgress_ * riseProgress_ * (3.f - 2.f * riseProgress_);
            float output = Lerp(riseFrom_, 1.f, eased);
            if (profile_.unstable) output *= Lerp(.72f, .30f, riseProgress_);
            Output(output, true);
            if (riseProgress_ >= 1.f) state_ = profile_.unstable ? TitleLampPhase::Unstable : TitleLampPhase::Steady;
            return;
        }
        case TitleLampPhase::Unstable: {
            unstableElapsed_ += dt;
            const float time = unstableElapsed_ + profile_.noisePhase;
            const float wave = .5f + .5f * Sin(time * 3.7f) * (.68f + .32f * Sin(time * 1.13f));
            const float channelPhase = profile_.noisePhase + static_cast<float>(profile_.channel) * 1.73f;
            const float dropout = lamps::UnityPerlin(time * .92f, channelPhase) > .77f ? .06f : 1.f;
            Output((.16f + .30f * std::clamp(wave, 0.f, 1.f)) * dropout, true);
            return;
        }
        default: return;
        }
    }

private:
    constexpr void Output(float level, bool enabled) {
        level_ = std::clamp(level, 0.f, 1.f);
        enabled_ = enabled && level_ > .0005f;
    }

    TitleLampProfile profile_;
    TitleLampPhase state_ = TitleLampPhase::Off;
    float delay_ = 0.f;
    float flickerElapsed_ = 0.f;
    float riseProgress_ = 0.f;
    float riseFrom_ = 0.f;
    float unstableElapsed_ = 0.f;
    float level_ = 0.f;
    bool enabled_ = false;
};

constexpr float AdvanceTitleLampPortalGain(float gain, bool seen, float dt) {
    return seen ? 1.f : std::max(0.f, gain - dt / .4f);
}

struct TitleLampOutput final {
    float lensLevel = 0.f;
    float directIntensity = 0.f;
    bool lensEnabled = false;
    bool directEnabled = false;
};

constexpr TitleLampOutput MeasureTitleLampOutput(const TitleLampTiming& lamp, float baseIntensity, bool authoredEnabled,
    float portalGain = 1.f, bool dimmed = false, float diffuseCoefficient = .82f) {
    if (!authoredEnabled) return {};
    const bool active = lamp.Enabled();
    const float diffuseScale = title_lamp_detail::Lerp(.45f, 1.f, diffuseCoefficient);
    return {active ? lamp.Level() : 0.f, baseIntensity * lamp.Level() * diffuseScale * portalGain,
        active, active && portalGain > 0.f && !dimmed};
}

} // namespace frontrooms::migration
