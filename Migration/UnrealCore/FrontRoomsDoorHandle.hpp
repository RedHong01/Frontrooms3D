#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::door_handle {

struct Pose final {
    /// The grip's turn down, in degrees.
    float lever = 0.f;
    /// The share of the latch that is drawn into the leaf.
    float latch = 0.f;
    /// How much less open the drawn leaf stands than the door's own angle, in degrees.
    float behind = 0.f;
};

/// FrontRoomsDoorRig's beats for a lever and its latch, and the leaf that an unlocked latch lets go.
class Motion final {
public:
    static constexpr float OpenDegrees = 35.f, RattleDegrees = 20.f, CrackDegrees = 10.f;

    /// A hand opens the door: down at once, and back when the leaf has left the frame.
    void Press() { Start(Beat::Press); }
    /// A hand tries a locked one.
    void Rattle() { Start(Beat::Rattle); }
    /// A shoulder goes through a latched one.
    void Burst() { Start(Beat::Burst); }
    /// The leaf has shut.
    void Click() { click_ = 0.f; }
    /// The unlocked leaf springs open by CrackDegrees.
    void Crack() { crack_ = 0.f; }

    bool IsStill() const { return beat_ == Beat::None && click_ < 0.f && crack_ < 0.f; }

    Pose Tick(float seconds, float leafDegrees) {
        Pose pose;
        clock_ += seconds;
        switch (beat_) {
        case Beat::None: break;
        case Beat::Press: {
            constexpr float Down = .08f, Delay = .02f, Back = .10f, Longest = 1.5f;
            if (released_ >= 0.f) released_ += seconds;
            else if (clock_ >= Down && (leafDegrees > .5f || clock_ > Longest)) released_ = 0.f;
            const float home = released_ < 0.f ? 0.f : (released_ - Delay) / Back;
            pose.lever = OpenDegrees * Smooth(clock_ / Down) * (1.f - Smooth(home));
            pose.latch = pose.lever / OpenDegrees;
            if (home >= 1.f) beat_ = Beat::None;
            break;
        }
        case Beat::Rattle: {
            constexpr float Down = .05f, HoldEnd = .20f, BackEnd = .40f;
            const float share = clock_ < Down ? clock_ / Down
                : clock_ < HoldEnd ? 1.f : 1.f - (clock_ - HoldEnd) / (BackEnd - HoldEnd);
            pose.lever = RattleDegrees * Smooth(share);
            pose.latch = pose.lever / OpenDegrees;
            if (clock_ >= BackEnd) beat_ = Beat::None;
            break;
        }
        case Beat::Burst: {
            constexpr float Snap = .025f, Hold = .02f, Decay = .045f, Waves = 9.f, Lasts = .25f;
            const float free = clock_ - Snap - Hold;
            const float share = clock_ < Snap ? clock_ / Snap
                : free < 0.f ? 1.f : std::max(0.f, std::exp(-free / Decay) * std::cos(Tau * Waves * free));
            pose.lever = clock_ < Lasts ? OpenDegrees * share : 0.f;
            pose.latch = pose.lever / OpenDegrees;
            if (clock_ >= Lasts) beat_ = Beat::None;
            break;
        }
        }
        if (click_ >= 0.f) {
            constexpr float Lasts = .06f;
            click_ += seconds;
            if (click_ < Lasts) pose.latch = std::max(pose.latch, std::sin(Tau * .5f * click_ / Lasts));
            else click_ = -1.f;
        }
        if (crack_ >= 0.f) {
            // Out in a quarter of a second, then a degree too far, and still.
            constexpr float Opens = .25f, Rings = .35f, Degrees = 1.f, Waves = 7.f, Decay = .07f;
            crack_ += seconds;
            const float left = 1.f - std::min(1.f, crack_ / Opens), after = crack_ - Opens;
            pose.behind = CrackDegrees * left * left;
            if (after > 0.f && after < Rings) pose.behind = -Degrees * std::exp(-after / Decay) * std::sin(Tau * Waves * after);
            if (after >= Rings) crack_ = -1.f;
        }
        return pose;
    }

private:
    static constexpr float Tau = 6.2831853f;
    enum class Beat { None, Press, Rattle, Burst };

    static float Smooth(float u) {
        u = std::clamp(u, 0.f, 1.f);
        return u * u * (3.f - 2.f * u);
    }

    void Start(Beat beat) {
        beat_ = beat;
        clock_ = 0.f;
        released_ = -1.f;
    }

    Beat beat_ = Beat::None;
    float clock_ = 0.f, released_ = -1.f, click_ = -1.f, crack_ = -1.f;
};

} // namespace frontrooms::door_handle
