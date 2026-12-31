#pragma once

#include "FrontRoomsLampPerlin.hpp"
#include "FrontRoomsRelayWay.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration::lamps {

// What one lens does because the Relay is near (FrontRoomsWarnLook.Lamps.cs): a function of the metres of the Relay's way to
// it and of time. Within 27 m it flickers, the nearer the more wrong; within 7.5 m the tube dies, and it strikes again once
// the Relay has left. A ring lets go 1.5 m farther out than it took hold and is remembered for 3 s. The shares multiply the
// lamp's own level. Every lens has its own health and its own draws, and at most three deep changes a second.
// Unity's editor computes an expression in double and rounds to float where a value is kept or passed: in a variable or a field,
// as a call's argument and as its result.
class WarnBulb final {
public:
    using Way = relay::RelayWay;
    enum Event { Twitch, Flutter, Dropout, Stutter, Brownout };

    // The lens's cell and its place on the map in metres: its draws come from them.
    WarnBulb(GridCoord cell, float x, float z)
        : rng_((static_cast<std::uint32_t>(cell.x) * 73856093u ^ static_cast<std::uint32_t>(cell.y) * 19349663u ^
                static_cast<std::uint32_t>(static_cast<std::int32_t>(double(x) * 1013.)) ^
                static_cast<std::uint32_t>(static_cast<std::int32_t>(double(z) * 7919.))) | 1u) {
        phase_ = Draw();
        health_ = Draw();
    }

    // One frame. `way` is infinite while the Relay is away; `clock` is the look's own, the sum of every dt so far. Reduce
    // flashing (`calm`) leaves out the flicker, the dying and the strike: the lens only sinks and comes back slowly.
    void Tick(float way, float clock, float dt, bool calm) {
        const int raw = RingOf(way, 0.f), loose = RingOf(way, Way::Hysteresis), was = held_;
        ring_ = std::min(std::max(ring_, raw), loose);
        if (ring_ >= held_) {
            held_ = ring_;
            heldUntil_ = clock + Memory;
        } else if (clock >= heldUntil_) {
            held_ = std::max(held_ - 1, ring_);
            heldUntil_ = clock + Memory * .5f;
        }
        if (held_ == 3 && was < 3) diedAt_ = clock;
        if (held_ < 3 && was == 3) backAt_ = clock;

        // How near it is, as this lens remembers it: 0 at 27 m, 1 at 7.5 m.
        const float reach = std::isinf(way) ? 0.f : Clamp01(Round((double(Way::Alert) - way) / (Way::Alert - Way::Core)));
        if (reach >= close_) {
            close_ = reach;
            closeUntil_ = clock + Memory;
        } else if (clock >= closeUntil_) {
            close_ = std::max(reach, Round(close_ - .25 * dt));
        }

        const bool wrong = held_ < 3 && close_ > 0.f;
        const Zone zone = wrong ? ZoneAt(close_) : Zone{};
        const float target = held_ == 3 ? 0.f : wrong ? zone[Level] : 1.f;
        const float tau = target < now_ ? (calm ? 1.f : .1f) : 1.6f;
        now_ = Round(now_ + (double(target) - now_) * (1. - Exp(-dt / tau)));
        float shown = now_;
        if (!calm) {
            if (wrong) shown = Flicker(shown, zone, clock);
            shown = DeathAndReturn(shown, clock);
        }
        lens_ = Clamp01(shown);
        light_ = target > 1e-3f ? Clamp01(Round(double(shown) * (wrong ? zone[Road] : 1.f) / target)) : lens_;
    }

    // Shares of the lamp's own level: what the lens shows, and the light it throws. The flicker rides on both, but the light
    // of a lens that still burns lies on a level never under the one at 15 m, so the way stays readable.
    float LensShare() const { return lens_; }
    float LightShare() const { return light_; }

    bool Out() const { return held_ == 3; }
    // The Relay still shows in it: it is near, or was a moment ago. 14 s after it has left no lamp shows it any more.
    bool Felt() const { return held_ > 0 || close_ > 0.f || now_ <= .995f || lens_ <= .99f; }
    // When Unity forgets it. One lamp in twelve never gets there: its last event was cut short as the Relay left.
    bool Rested(float clock) const { return !Felt() && start_ < 0.f && double(clock) - backAt_ > .5f; }

    // 0 none, 1 within 27 m, 2 within 15 m, 3 within 7.5 m; as it remembers it, and the event it plays, -1 between two.
    int Ring() const { return held_; }
    int Playing() const { return start_ < 0.f ? -1 : event_; }

private:
    enum Field { Level, Road, Rate, DepthMin, DepthMax, FirstChance };
    using Zone = std::array<float, FirstChance + 5>;
    // At 27 m, half way to 15 m, at 15 m and at 7.5 m: level, light, events a second, their depths, and the chance of each kind.
    static constexpr Zone Far{.97f, .97f, .08f, .15f, .3f, .85f, .15f, 0.f, 0.f, 0.f};
    static constexpr Zone Tired{.85f, .85f, .425f, .3f, .6f, .45f, .3f, .175f, .075f, 0.f};
    static constexpr Zone Failing{.38f, .38f, 1.15f, .5f, .97f, .125f, .3f, .25f, .2f, .125f};
    static constexpr Zone Worst{.18f, .38f, 1.6f, .7f, 1.f, .05f, .25f, .35f, .2f, .15f};
    static constexpr float Memory = 3.f, Temper = .825f;
    static constexpr float Middle = (Way::Alert - Way::Near) / (Way::Alert - Way::Core);

    std::uint32_t rng_;
    float phase_ = 0.f, health_ = 0.f, now_ = 1.f, lens_ = 1.f, light_ = 1.f;
    int ring_ = 0, held_ = 0;
    float heldUntil_ = -1.f, diedAt_ = -9.f, backAt_ = -9.f;
    float close_ = 0.f, closeUntil_ = -1.f, waitRate_ = 0.f, waitFrom_ = 0.f;
    // The event under way and the next one.
    float start_ = -1.f, next_ = -1.f, length_ = 0.f, depth_ = 0.f, strike_ = 0.f, deepWindow_ = -9.f;
    int event_ = Twitch, tries_ = 0, deep_ = 0;
    std::array<float, 5> t_{};
    std::array<float, 3> hertz_{}, turn_{};

    static float Round(double value) { return static_cast<float>(value); }
    static float Clamp01(float value) { return std::clamp(value, 0.f, 1.f); }
    static float Exp(float value) { return Round(std::exp(double(value))); }
    static float Sin(double value) { return Round(std::sin(double(Round(value)))); }
    static float Lerp(float a, float b, float t) { return Round(a + (double(b) - a) * Clamp01(t)); }
    static float Ease(double value) {
        const double t = Clamp01(Round(value));
        return Round(t * t * (3. - 2. * t));
    }
    static int RingOf(float way, float more) {
        return way <= Way::Core + more ? 3 : way <= Way::Near + more ? 2 : way <= Way::Alert + more ? 1 : 0;
    }

    static Zone Mix(const Zone& a, const Zone& b, float t) {
        Zone zone{};
        for (std::size_t i = 0; i < zone.size(); ++i) zone[i] = Lerp(a[i], b[i], t);
        return zone;
    }

    static Zone ZoneAt(float close) {
        constexpr float half = Middle * .5f, rest = 1.f - Middle;
        if (close < half) return Mix(Far, Tired, close / half);
        if (close < Middle) return Mix(Tired, Failing, Round((double(close) - half) / half));
        return Mix(Failing, Worst, Round((double(close) - Middle) / rest));
    }

    float Draw() {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xffffffu) / 16777216.f;
    }
    float Wait() { return -Round(std::log(double(std::max(1e-4f, Round(1. - Draw()))))); }
    float Around(float mean) {
        const float by = Lerp(.25f, .9f, Temper);
        return Round(double(mean) * Exp(Round(by * (Draw() * 2. - 1.))));
    }

    // A lamp the Relay reaches dies as a tube does, a dropout, one try, out; one it leaves comes back with a strike.
    float DeathAndReturn(float shown, float clock) const {
        const float dying = clock - diedAt_, back = clock - backAt_;
        if (dying >= 0.f && dying < .05f) return .06f;
        if (dying >= .05f && dying < .12f) return std::max(shown, .55f);
        if (back >= 0.f && back < .14f) return 0.f;
        if (back >= .14f && back < .2f) return .7f;
        if (back >= .2f && back < .32f) return .12f;
        return shown;
    }

    float Flicker(float level, const Zone& zone, float clock) {
        const float bad = 1.f - health_, own = Lerp(1.f, Lerp(.25f, 2.2f, bad * bad), Temper);
        constexpr float swing = Temper * .9f;
        const float storm = Round(1. + swing * (UnityPerlin(phase_ * 97.f, clock * .28f) * 2. - 1.));
        const float rate = std::max(.02f, Round(double(zone[Rate]) * own * storm));
        if (start_ < 0.f) {
            if (next_ < 0.f) {
                next_ = Round(clock + double(Wait()) / rate);
                waitRate_ = rate;
                waitFrom_ = clock;
            } else if (clock < next_ && waitRate_ > 0.f && rate > 1.5 * waitRate_) {
                // The Relay is coming: a wait drawn while it was far is drawn again at the new rate.
                next_ = Round(std::max(clock, waitFrom_) + double(Wait()) / rate);
                waitRate_ = rate;
            }
            if (clock < next_) return level;
            Begin(zone, clock);
        }
        const float t = clock - start_;
        if (t < length_) return level * Shape(t);
        start_ = -1.f;
        waitFrom_ = Round(clock + double(Lerp(.25f, .05f, Temper)) * (.5 + Draw()));
        next_ = Round(waitFrom_ + double(Wait()) / rate);
        waitRate_ = rate;
        return level;
    }

    void Begin(const Zone& zone, float clock) {
        const auto chance = [&](int kind) { return zone[static_cast<std::size_t>(FirstChance + kind)]; };
        const float all = Round(double(chance(Twitch)) + chance(Flutter) + chance(Dropout) + chance(Stutter) + chance(Brownout));
        const float draw = Draw();
        float left = draw * std::max(1e-4f, all);
        int kind = Twitch;
        for (; kind < Brownout && left >= chance(kind); ++kind) left -= chance(kind);

        if (double(clock) - deepWindow_ > 1.) {
            deepWindow_ = clock;
            deep_ = 0;
        }
        if (kind == Stutter) {
            tries_ = 2 + (Draw() < .5f ? 0 : 1);
            if (deep_ + tries_ > 3) kind = deep_ < 3 ? Dropout : Twitch;
        }
        if (kind == Dropout && deep_ >= 3) kind = Twitch;
        event_ = kind;
        start_ = clock;
        switch (kind) {
        case Twitch:  // One shallow dip.
            depth_ = Lerp(zone[DepthMin], zone[DepthMax], Draw()) * .7f;
            t_[0] = Round(.02f + double(.02f) * Draw());
            t_[1] = Around(.07f);
            t_[2] = Round(.05f + double(.08f) * Draw());
            length_ = Round(double(t_[0]) + t_[1] + t_[2]);
            break;
        case Flutter:  // Shallow, 5 to 15 times a second.
            depth_ = Lerp(.15f, .4f, Draw());
            length_ = Around(.35f);
            hertz_[0] = Round(5. + 10. * Draw());
            hertz_[1] = Round(5. + 10. * Draw());
            hertz_[2] = Round(2. + 3. * Draw());
            for (float& turn : turn_) turn = Draw() * 6.2832f;
            break;
        case Dropout:  // Out, then perhaps a try or two.
            ++deep_;
            depth_ = Lerp(.8f, .97f, Draw());
            t_[0] = .02f;
            t_[1] = Around(.16f);
            tries_ = Draw() < .55f ? (Draw() < .5f ? 1 : 2) : 0;
            t_[2] = Round(.05f + double(.1f) * Draw());
            t_[3] = Round(.03f + double(.03f) * Draw());
            t_[4] = .07f;
            strike_ = Lerp(.55f, .95f, Draw());
            length_ = Round(double(t_[0]) + t_[1] + tries_ * (double(t_[2]) + t_[3]) + t_[4]);
            break;
        case Stutter: {  // Two or three quick dips at uneven gaps.
            deep_ += tries_;
            depth_ = Lerp(.5f, .95f, Draw());
            float at = 0.f;
            for (int k = 0; k < tries_; ++k) {
                t_[static_cast<std::size_t>(k)] = at;
                at = Round(at + (double(.07f) + Lerp(.08f, .25f, Draw())));
            }
            length_ = at;
            break;
        }
        default:  // A slow sag.
            depth_ = Lerp(.35f, .7f, Draw());
            t_[0] = Lerp(.2f, .6f, Draw());
            t_[1] = Around(.45f);
            t_[2] = Lerp(.3f, .9f, Draw());
            length_ = Round(double(t_[0]) + t_[1] + t_[2]);
            break;
        }
    }

    float Shape(float t) const {
        const auto& w = t_;
        const double held = double(w[0]) + w[1];
        switch (event_) {
        case Twitch:
            return Round(1. - double(depth_) * Ease(t < w[0] ? double(t) / w[0] : t < held ? 1. : 1. - (double(t) - w[0] - w[1]) / w[2]));
        case Flutter: {
            const auto wave = [&](std::size_t i) { return double(Sin(double(6.2832f) * hertz_[i] * t + turn_[i])); };
            const float fade = Clamp01(t / .04f) * Clamp01(Round((double(length_) - t) / .04f));
            const float sway = Round((wave(0) + wave(1) + double(.6f) * wave(2)) / 2.6f);
            return Round(1. - double(depth_) * fade * (.5 + .5 * sway));
        }
        case Dropout: {
            if (t < w[0]) return Round(1. - depth_ * (double(t) / w[0]));
            if (t < held) return Round(1. - depth_);
            float left = Round(double(t) - w[0] - w[1]);
            for (int k = 0; k < tries_; ++k) {
                if (left < w[2]) return Round(1. - depth_);
                left -= w[2];
                if (left < w[3]) return strike_;
                left -= w[3];
            }
            return Round(1. - depth_ * (1. - Clamp01(left / w[4])));
        }
        case Stutter: {
            float level = 1.f;
            for (int k = 0; k < tries_; ++k) {
                const float d = t - w[static_cast<std::size_t>(k)];
                if (d < 0.f || d >= .07f) continue;
                level = std::min(level, Round(1. - double(depth_) * Ease(d < .02f ? double(d) / .02f : 1. - (double(d) - .02f) / .05f)));
            }
            return level;
        }
        default:
            return Round(1. - depth_ * (t < w[0] ? double(Ease(double(t) / w[0])) : t < held ? 1. :
                1. - Ease((double(t) - w[0] - w[1]) / w[2])));
        }
    }
};

} // namespace frontrooms::migration::lamps
