#pragma once

#include "FrontRoomsDoorSwing.hpp"

namespace frontrooms::migration
{
    enum class StairFarDoorPhase { Shut, Hold, Lever, Swing, Open, Shutting, Latched };
    enum class StairFarDoorBeat { None, OpeningMoved, ClosingMoved, Latched };

    // The walkable stair shell owns this clock. It never changes the ordinary map door's action.
    class StairFarDoor
    {
    public:
        StairFarDoorPhase Phase() const { return phase_; }
        float Angle() const { return angle_; }
        float LeverAngle() const { return leverAngle_; }
        bool IsOpen() const
        {
            return phase_ == StairFarDoorPhase::Lever || phase_ == StairFarDoorPhase::Swing ||
                phase_ == StairFarDoorPhase::Open;
        }
        bool IsLatched() const { return phase_ == StairFarDoorPhase::Latched; }

        void Hold()
        {
            if (phase_ != StairFarDoorPhase::Shut) return;
            phase_ = StairFarDoorPhase::Hold;
            clock_ = 0.f;
        }

        StairFarDoorBeat Open()
        {
            if (IsLatched() || IsOpen()) return StairFarDoorBeat::None;
            const bool wasHeld = phase_ == StairFarDoorPhase::Hold;
            phase_ = wasHeld ? StairFarDoorPhase::Swing : StairFarDoorPhase::Lever;
            clock_ = 0.f;
            return wasHeld ? StairFarDoorBeat::OpeningMoved : StairFarDoorBeat::None;
        }

        StairFarDoorBeat Close()
        {
            if (phase_ == StairFarDoorPhase::Shutting || IsLatched()) return StairFarDoorBeat::None;
            if (angle_ <= .01f) return Latch();
            shutFrom_ = angle_;
            shutSeconds_ = std::max(.12f, SwingSeconds * angle_ / SwingDegrees);
            clock_ = 0.f;
            phase_ = StairFarDoorPhase::Shutting;
            return StairFarDoorBeat::ClosingMoved;
        }

        // bodyInLeaf tests the actual capsule at the proposed pose in the shell's frames.
        template<class BodyInLeaf>
        StairFarDoorBeat Tick(float dt, BodyInLeaf&& bodyInLeaf)
        {
            switch (phase_)
            {
            case StairFarDoorPhase::Hold:
            {
                clock_ += dt;
                LowerLever(dt);
                const float t = std::clamp(clock_ / .15f, 0.f, 1.f);
                holdGive_ = .0877f * (t * t * (3.f - 2.f * t));
                TryPose(holdGive_, bodyInLeaf);
                break;
            }
            case StairFarDoorPhase::Lever:
                clock_ += dt;
                LowerLever(dt);
                if (clock_ >= .10f)
                {
                    clock_ = 0.f;
                    phase_ = StairFarDoorPhase::Swing;
                    return StairFarDoorBeat::OpeningMoved;
                }
                break;
            case StairFarDoorPhase::Swing:
            {
                const float next = clock_ + dt;
                const auto pose = door_swing::OpenAngle(OpenMotion(), next);
                if (TryPose(std::max(holdGive_, pose.angle), bodyInLeaf))
                {
                    clock_ = next;
                    if (pose.atRest) phase_ = StairFarDoorPhase::Open;
                }
                // Like the source lever this still returns once its threshold was crossed,
                // even if a later leaf frame is waiting on the capsule.
                if (clock_ > LeverBackStart)
                    leverAngle_ = std::max(0.f, leverAngle_ - LeverDegrees / (LeverBackEnd - LeverBackStart) * dt);
                break;
            }
            case StairFarDoorPhase::Shutting:
            {
                const float next = clock_ + dt;
                const float t = std::clamp(next / shutSeconds_, 0.f, 1.f);
                const float p = 1.f - t;
                constexpr float arrival = .45f;
                const float angle = shutFrom_ * (p * (arrival + p * (3.f - 2.f * arrival + p * (arrival - 2.f))));
                if (TryPose(angle, bodyInLeaf))
                {
                    clock_ = next;
                    if (t >= 1.f) return Latch();
                }
                break;
            }
            default:
                break;
            }
            return StairFarDoorBeat::None;
        }

    private:
        static constexpr float SwingSeconds = .55f;
        static constexpr float SwingDegrees = 95.f;
        static constexpr float LeverDegrees = 35.f;
        static constexpr float LeverBackStart = .12f;
        static constexpr float LeverBackEnd = .22f;

        static const door_swing::Open& OpenMotion()
        {
            static const door_swing::Open motion{0.f, SwingDegrees,
                door_swing::RestLaunch(0.f, SwingDegrees, 2.f * SwingDegrees / SwingSeconds,
                    door_swing::EasePush, door_swing::EaseKeep),
                door_swing::EasePush, door_swing::EaseKeep};
            return motion;
        }

        void LowerLever(float dt)
        {
            leverAngle_ = std::min(LeverDegrees, leverAngle_ + LeverDegrees / .08f * dt);
        }

        template<class BodyInLeaf>
        bool TryPose(float angle, BodyInLeaf& bodyInLeaf)
        {
            if (std::abs(angle - angle_) < 1.e-5f) return true;
            if ((angle > angle_ + .2f || angle < angle_ - .2f) && bodyInLeaf(angle)) return false;
            angle_ = angle;
            return true;
        }

        StairFarDoorBeat Latch()
        {
            phase_ = StairFarDoorPhase::Latched;
            angle_ = holdGive_ = leverAngle_ = 0.f;
            return StairFarDoorBeat::Latched;
        }

        StairFarDoorPhase phase_ = StairFarDoorPhase::Shut;
        float angle_ = 0.f;
        float clock_ = 0.f;
        float shutFrom_ = 0.f;
        float shutSeconds_ = 0.f;
        float holdGive_ = 0.f;
        float leverAngle_ = 0.f;
    };
}
