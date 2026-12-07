#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace frontrooms::migration::run_recede::far_shore
{
    // District coordinates in Unity metres. x is across, y is up, z is down Run.
    struct Point { float x, y, z; };
    enum class Range { Nine, Fifteen };
    enum class Alarm { Armed, Tripped, Resetting };
    enum class Beat { Armed, Gate, Tell, Travel, Seat, Docked };
    enum class AmbientChange { None, EnterGap, LeaveGap };
    inline constexpr float Joint = 17.8f, Rest = 27.f, Length = 42.f, HallStart = 42.1f;
    inline constexpr float TellTime = .25f, Jolt = .015f, Cruise = 8.f, Ramp = .5f;
    inline constexpr float SeatTime = .35f, SeatAmplitude = .03f;
    inline constexpr float GazeDegrees = 35.f, GateFallback = 12.f, LeafNear = 16.92f;
    inline constexpr float Clearance = .8f, WalkerSprint = 5.5f;

    inline float Smooth(float x)
    {
        x = std::clamp(x, 0.f, 1.f);
        return x * x * (3.f - 2.f * x);
    }

    inline float MoveTime(float length)
    {
        if (length <= 0.f) return 0.f;
        const float ramps = .5f * Cruise * (Ramp + Ramp);
        if (ramps > length) return (Ramp + Ramp) * std::sqrt(length / ramps);
        return Ramp + Ramp + (length - ramps) / Cruise;
    }

    inline float Move(float t, float length)
    {
        if (t <= 0.f || length <= 0.f) return 0.f;
        float cruise = Cruise, accel = Ramp, brake = Ramp;
        float ramps = .5f * cruise * (accel + brake);
        if (ramps > length)
        {
            const float k = std::sqrt(length / ramps);
            cruise *= k;
            accel *= k;
            brake *= k;
            ramps = length;
        }
        const float cruiseTime = (length - ramps) / cruise;
        if (t < accel) return .5f * cruise * t * t / std::max(1e-4f, accel);
        float d = .5f * cruise * accel;
        t -= accel;
        if (t < cruiseTime) return d + cruise * t;
        d += cruise * cruiseTime;
        t -= cruiseTime;
        if (t < brake) return d + cruise * t - .5f * cruise * t * t / std::max(1e-4f, brake);
        return length;
    }

    inline float Seat(float time, float range)
    {
        const float u = std::clamp(time / SeatTime, 0.f, 1.f);
        return range + SeatAmplitude * std::sin(std::numbers::pi_v<float> * u) * std::exp(-3.f * u);
    }

    inline float IslandAt(float t, float range)
    {
        if (t <= 0.f) return 0.f;
        if (t < TellTime) return Jolt * Smooth(t / .1f);
        t -= TellTime;
        const float length = std::max(0.f, range - Jolt);
        const float move = MoveTime(length);
        if (t < move) return Jolt + Move(t, length);
        t -= move;
        return t < SeatTime ? Seat(t, range) : range;
    }

    inline float SafeFor(float range)
    {
        const float total = TellTime + MoveTime(std::max(0.f, range - Jolt)) + SeatTime;
        float best = LeafNear;
        for (float t = 0.f; t <= total + .005f; t += .01f)
            best = std::min(best, LeafNear + IslandAt(t, range) - WalkerSprint * t);
        return std::max(GateFallback, best - Clearance);
    }

    struct Rig
    {
        float headDelay = .35f, headStagger = .004f, headRise = .18f;
        float reducedHeadDelay = .25f, reducedEnvelope = .5f;
        float resetRiseStart = .45f, resetCellSeconds = .15f, resetCellLength = 3.f, resetRise = .4f;
    };

    struct Frame
    {
        float delta, axisAngle;
        Point feet;
        int look = 0;
        bool reduceFlashing = false;
    };

    struct Events
    {
        bool tripped = false;
        bool blockedChanged = false;
        bool flashBlocked = false;
        bool tellBegan = false;
        bool seatBegan = false;
        bool finished = false;
        bool rearmed = false;
    };

    class Cycle
    {
    public:
        explicit Cycle(Range range = Range::Fifteen, Rig rig = {}) : rig_(rig)
        {
            ResetRoom(range, -10.f);
        }

        // Y and V restore the original visible and collision roles before this reset.
        // The host tests restored colliders and moves the player if this returns true.
        bool ResetRoom(Range range, float feetZ, bool blockedByRestoredCollider = false)
        {
            alarm_ = Alarm::Armed;
            beat_ = Beat::Armed;
            range_ = range == Range::Nine ? 9.f : 15.f;
            safeZ_ = SafeFor(range_);
            clock_ = beatClock_ = displacement_ = speed_ = blockedTime_ = 0.f;
            finalSeat_ = -1.f;
            waiting_ = moving_ = blocked_ = blockFlashed_ = receded_ = gapLook_ = goalOpen_ = false;
            macro_ = 1.f;
            lastFeet_ = feetZ;
            return (feetZ > Rest - .45f && feetZ < HallStart) || blockedByRestoredCollider;
        }

        static constexpr Point Arrival{0.f, 0.f, -2.f};

        static bool HasHallReturnPrompt(Point feet)
        {
            const float x = feet.x - 3.f, z = feet.z - 49.5f;
            return x * x + z * z < .45f * .45f && std::abs(feet.y) < .6f;
        }

        bool TryGoal()
        {
            if (!CanOpenGoal()) return false;
            goalOpen_ = !goalOpen_;
            return true;
        }

        float GoalYaw() const { return goalOpen_ ? -95.f : 0.f; }

        // Arrived updates the crossing origin after a jump.
        void Arrived(float feetZ) { lastFeet_ = feetZ; }
        void ToggleGate() { gateOn_ = !gateOn_; }

        bool PressAlarm()
        {
            if (alarm_ == Alarm::Armed) return Trip();
            if (alarm_ != Alarm::Tripped) return false;
            alarm_ = Alarm::Resetting;
            clock_ = 0.f;
            waiting_ = false;
            if (beat_ == Beat::Gate)
            {
                beat_ = Beat::Armed;
                blocked_ = false;
            }
            return true;
        }

        Events Tick(const Frame& f)
        {
            Events ev;
            const float arm = receded_ ? 1.5f : 9.f;
            if (alarm_ == Alarm::Armed && lastFeet_ < arm && f.feet.z >= arm &&
                std::abs(f.feet.x) < 1.5f && f.feet.z < Length)
                ev.tripped = Trip();
            lastFeet_ = f.feet.z;
            if (alarm_ != Alarm::Armed) clock_ += f.delta;

            // The source consumes at most one switch arm per frame, even on a long frame.
            const float dt = std::max(0.f, f.delta);
            const float before = displacement_;
            switch (beat_)
            {
                case Beat::Gate: GateTick(f, ev); break;
                case Beat::Tell:
                    beatClock_ += dt;
                    displacement_ = Jolt * Smooth(beatClock_ / .1f);
                    if (beatClock_ >= TellTime)
                    {
                        beatClock_ -= TellTime;
                        beat_ = Beat::Travel;
                        displacement_ = Jolt + Move(beatClock_, range_ - Jolt);
                    }
                    break;
                case Beat::Travel:
                {
                    beatClock_ += dt;
                    const float total = MoveTime(range_ - Jolt);
                    displacement_ = Jolt + Move(beatClock_, range_ - Jolt);
                    if (beatClock_ >= total)
                    {
                        beatClock_ -= total;
                        beat_ = Beat::Seat;
                        displacement_ = range_;
                        ev.seatBegan = true;
                    }
                    break;
                }
                case Beat::Seat:
                    beatClock_ += dt;
                    displacement_ = Seat(beatClock_, range_);
                    if (beatClock_ >= SeatTime)
                    {
                        displacement_ = range_;
                        beat_ = Beat::Docked;
                        moving_ = waiting_ = false;
                        receded_ = ev.finished = true;
                        finalSeat_ = alarm_ == Alarm::Tripped ? clock_ : -1.f;
                    }
                    break;
                default: break;
            }
            speed_ = dt > 1e-5f ? (displacement_ - before) / dt : 0.f;
            const float macro = 1.f - .7f * std::clamp(std::abs(speed_) / Cruise, 0.f, 1.f);
            if (std::abs(macro - macro_) >= .01f || (macro >= 1.f && macro_ < 1.f)) macro_ = macro;

            const float resetEnd = rig_.resetRiseStart
                + rig_.resetCellSeconds * std::ceil(HeadLine() / std::max(.1f, rig_.resetCellLength))
                + (f.reduceFlashing ? rig_.reducedEnvelope : rig_.resetRise) + .2f;
            if (alarm_ == Alarm::Resetting && clock_ >= resetEnd)
            {
                alarm_ = Alarm::Armed;
                clock_ = 0.f;
                ev.rearmed = true;
            }
            return ev;
        }

        AmbientChange SampleAmbient(Point p)
        {
            const bool was = gapLook_;
            const float mouth = Mouth();
            if (mouth - Joint < 1.2f) gapLook_ = false;
            else
            {
                const bool across = std::abs(p.x) < 1.6f && p.y > -1.f && p.y < 4.f;
                gapLook_ = across && (was
                    ? p.z > Joint - .3f && p.z < mouth + .3f
                    : p.z > Joint + .3f && p.z < mouth - .3f);
            }
            if (gapLook_ == was) return AmbientChange::None;
            return gapLook_ ? AmbientChange::EnterGap : AmbientChange::LeaveGap;
        }

        Beat CurrentBeat() const { return beat_; }
        Alarm CurrentAlarm() const { return alarm_; }
        float AlarmClock() const { return clock_; }
        float BeatClock() const { return beatClock_; }
        float Displacement() const { return displacement_; }
        float Speed() const { return speed_; }
        float Mouth() const { return Joint + displacement_; }
        float HeadLine() const { return Rest + displacement_; }
        float SafeZ() const { return safeZ_; }
        float FinalSeatTime() const { return finalSeat_; }
        float MovingMacro() const { return macro_; }
        bool UsesNarrowSweeps() const { return beat_ == Beat::Travel; }
        bool GateOn() const { return gateOn_; }
        bool Blocked() const { return blocked_; }
        bool Waiting() const { return waiting_; }
        bool HeadMoving() const { return moving_; }
        bool Receded() const { return receded_; }
        bool BlindClosed() const { return !receded_ || HeadLine() < Length - .01f; }
        bool CanOpenGoal() const { return std::abs(HeadLine() - Length) < .01f && !moving_; }
        bool GapAmbient() const { return gapLook_; }
        int WorkLampCount() const { return range_ == 9.f ? 3 : 5; }
        int BounceCount() const { return range_ > 12.f ? 2 : 1; }

    private:
        bool Trip()
        {
            alarm_ = Alarm::Tripped;
            clock_ = 0.f;
            if (beat_ == Beat::Docked || receded_) beat_ = Beat::Docked;
            else if (beat_ == Beat::Armed)
            {
                beat_ = Beat::Gate;
                beatClock_ = 0.f;
                waiting_ = true;
            }
            return true;
        }

        void GateTick(const Frame& f, Events& ev)
        {
            if (alarm_ != Alarm::Tripped) return;
            const float headsUp = f.reduceFlashing ? rig_.reducedHeadDelay + rig_.reducedEnvelope
                : rig_.headDelay + rig_.headStagger * Rest + rig_.headRise;
            const bool ready = f.look != 0 || clock_ >= headsUp;
            const bool looked = !gateOn_ || f.axisAngle <= GazeDegrees || f.feet.z >= GateFallback;
            const bool before = blocked_;
            blocked_ = f.feet.z > safeZ_ && f.feet.z < HallStart - .05f &&
                std::abs(f.feet.x) < 1.6f && f.feet.y > -1.f && f.feet.y < 3.f;
            if (blocked_)
            {
                blockedTime_ += f.delta;
                if (blockedTime_ > .6f && !blockFlashed_) blockFlashed_ = ev.flashBlocked = true;
            }
            else blockedTime_ = 0.f;
            ev.blockedChanged = before != blocked_;
            if (!ready || !looked || blocked_) return;
            beat_ = Beat::Tell;
            beatClock_ = 0.f;
            waiting_ = false;
            moving_ = ev.tellBegan = true;
        }

        Rig rig_;
        Alarm alarm_ = Alarm::Armed;
        Beat beat_ = Beat::Armed;
        float range_ = 15.f, safeZ_ = 12.9f;
        float clock_ = 0.f, beatClock_ = 0.f, displacement_ = 0.f, speed_ = 0.f;
        float finalSeat_ = -1.f, lastFeet_ = -10.f, blockedTime_ = 0.f;
        bool gateOn_ = true, waiting_ = false, moving_ = false, blocked_ = false;
        bool blockFlashed_ = false, receded_ = false, gapLook_ = false, goalOpen_ = false;
        float macro_ = 1.f;
    };
}
