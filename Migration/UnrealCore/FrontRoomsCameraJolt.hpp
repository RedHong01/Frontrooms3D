#pragma once

#include <algorithm>
#include <vector>

namespace frontrooms::camera_jolt {

/// How far the picture turns, in degrees. Down and right are positive.
struct Turn final {
    float down = 0.f, right = 0.f, roll = 0.f;
};

/// FrontRoomsCameraRig's trauma and kick. Both fall in a straight line to nothing.
class State final {
public:
    /// A shake no stronger than the one still running changes nothing.
    void Shake(float degrees, float seconds) {
        if (degrees <= shake_) return;
        shake_ = peak_ = degrees;
        decay_ = std::max(.01f, seconds);
    }

    /// One push of the view, at its full strength at once.
    void Kick(float degreesDown, float seconds) { kicks_.push_back({degreesDown, std::max(.01f, seconds), 0.f}); }

    /// noise(x, y) runs smoothly between -1 and 1.
    template<typename Noise>
    Turn Tick(float seconds, Noise&& noise) {
        Turn turn;
        std::erase_if(kicks_, [](const Push& push) { return push.age >= push.seconds; });
        for (Push& push : kicks_) {
            turn.down += push.degrees * (1.f - push.age / push.seconds);
            push.age += seconds;
        }
        if (shake_ > 0.f) {
            clock_ += seconds;
            const float at = clock_ * WavesPerSecond;
            turn.down += noise(at, 0.f) * shake_;
            turn.right += noise(0.f, at) * shake_;
            turn.roll += noise(at, at) * shake_ * .5f;
            shake_ = std::max(0.f, shake_ - peak_ * seconds / decay_);
        }
        return turn;
    }

    bool IsStill() const { return shake_ <= 0.f && kicks_.empty(); }
    float Strength() const { return shake_; }

    void Reset() {
        shake_ = 0.f;
        kicks_.clear();
    }

private:
    static constexpr float WavesPerSecond = 18.f;
    struct Push final { float degrees, seconds, age; };

    std::vector<Push> kicks_;
    float shake_ = 0.f, peak_ = 0.f, decay_ = 1.f, clock_ = 0.f;
};

} // namespace frontrooms::camera_jolt
