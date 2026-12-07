#pragma once

#include "FrontRoomsRunRecede.hpp"

#include <bit>
#include <cstdint>
#include <optional>

namespace frontrooms::migration::run_recede
{
    // Local corridor coordinates are Unity metres. X is right, Y is up, and Z follows the corridor.
    struct Point
    {
        float x, y, z;
    };

    struct Viewer
    {
        Point position, forward;
    };

    struct Layout
    {
        float firstLine, endLine, height, halfWidth;
        Point goal;
        Body body = Body::Restack;
    };

    enum class Cue { MagnetRelease, Unlatch, TrolleyRoll, SweepDrag, Whump, Seat, FinalSeat, Grit, CellUncovered, StripStrike,
        MortarCrack, SubframeSlide, BlockLift, StreamClatter, CourseLand, MortarSift };

    struct Signal
    {
        Cue cue;
        int index;
        Point at;
    };

    struct Record
    {
        static constexpr std::uint8_t Version = 1;
        static constexpr std::uint8_t Tripped = 1, GateOpen = 2, Gliding = 4, Seated = 8;
        std::uint8_t version = Version, flags = 0, steps = 0, glideFrom = 255;
        std::uint16_t gateTime = 0, glideTime = 0;
    };

    static_assert(sizeof(Record) == 8);

    class Motion
    {
    public:
        static constexpr float Cell = 3.f;
        static constexpr float KeepAway = 12.f;
        static constexpr float RevealTolerance = .01f;

        explicit Motion(const Layout& layout)
            : layout_(layout), schedule_(layout.firstLine, layout.endLine, layout.body),
              pose_{layout.firstLine, 0.f, Phase::Armed}, seatLine_(layout.firstLine), lightLine_(layout.firstLine) {}

        float TripLine() const { return layout_.firstLine / 3.f; }
        float FallbackLine() const { return layout_.firstLine * (2.f / 3.f); }
        const Pose& Current() const { return pose_; }
        float SeatLine() const { return seatLine_; }
        float LightLine() const { return lightLine_; }
        float Velocity() const { return velocity_; }
        float Clock() const { return clock_; }
        bool IsGliding() const { return glideTime_ >= 0.f; }
        bool SweepsSeated() const { return sweepsSeated_; }
        bool ReleaseVisible() const { return releaseVisible_; }
        int RevealedCells() const { return revealed_; }
        int LiveStrips() const { return struck_; }
        int StepsDone() const { return stepsDone_; }
        bool IsRestacking() const
        {
            return layout_.body == Body::Restack && !IsGliding() && pose_.step >= 0 &&
                (pose_.phase == Phase::Tell || pose_.phase == Phase::Travel || pose_.phase == Phase::Seat);
        }

        const Step* RestackStep() const
        {
            return IsRestacking() ? &schedule_.Steps()[pose_.step] : nullptr;
        }

        const Step* StudyTravelStep() const
        {
            return !IsGliding() && pose_.step>=0 && pose_.phase==Phase::Travel ?
                &schedule_.Steps()[pose_.step] : nullptr;
        }

        void Trip()
        {
            if (clock_ >= 0.f || pose_.phase == Phase::Seated) return;
            clock_ = 0.f;
            pose_.phase = Phase::Waiting;
        }

        template <class Emit>
        void Tick(float delta, const std::optional<Viewer>& viewer, Emit&& emit, bool gritActive = false,
            const std::optional<bool>& studyGate = {})
        {
            if (clock_ < 0.f) return;
            if (pose_.phase == Phase::Seated)
            {
                if (gritActive) clock_ += std::clamp(delta, 0.f, .1f);
                return;
            }
            clock_ += std::clamp(delta, 0.f, .1f);
            if (gateTime_ < 0.f)
            {
                if (!(studyGate ? *studyGate : OpensGate(viewer))) return;
                gateTime_ = clock_;
                if (!studyGate && WithinKeepAway(viewer)) BeginGlide(0.f, layout_.firstLine, -1);
            }
            const float time = clock_ - gateTime_;
            Pose next;
            if (IsGliding())
            {
                next = schedule_.SampleGlide(time - glideTime_, glideFrom_);
                next.step = glideStep_ + 1;
            }
            else
            {
                next = schedule_.Sample(time);
                if (next.phase == Phase::Dwell && WithinKeepAway(viewer))
                {
                    BeginGlide(time, schedule_.Steps()[next.step].to, next.step);
                    next = schedule_.SampleGlide(0.f, glideFrom_);
                    next.step = glideStep_ + 1;
                }
            }
            Transition(next, emit);
            const float sampleDelta = lastSample_ >= 0.f ? time - lastSample_ : 0.f;
            velocity_ = sampleDelta > .0001f ? (next.line - pose_.line) / sampleDelta : 0.f;
            lastSample_ = time;
            pose_ = next;
        }

        Record Save() const
        {
            std::uint8_t flags = 0;
            if (clock_ >= 0.f) flags |= Record::Tripped;
            if (gateTime_ >= 0.f) flags |= Record::GateOpen;
            if (IsGliding()) flags |= Record::Gliding;
            if (pose_.phase == Phase::Seated) flags |= Record::Seated;
            return {Record::Version, flags, static_cast<std::uint8_t>(std::clamp(stepsDone_, 0, 255)),
                static_cast<std::uint8_t>(IsGliding() ? std::clamp(glideStep_ + 1, 0, 254) : 255),
                SecondsToHalf(gateTime_), SecondsToHalf(glideTime_)};
        }

        void Restore(Record record)
        {
            if (record.version != Record::Version || !(record.flags & Record::GateOpen)) return;
            clock_ = gateTime_ = 0.f;
            glideTime_ = lastSample_ = -1.f;
            stepsDone_ = std::max(stepsDone_, static_cast<int>(schedule_.Steps().size()));
            pose_ = {layout_.endLine, 0.f, Phase::Seated, static_cast<int>(schedule_.Steps().size()) - 1};
            seatLine_ = lightLine_ = layout_.endLine;
            velocity_ = 0.f;
            revealed_ = struck_ = CellsBefore(layout_.endLine);
            sweepsSeated_ = releaseVisible_ = true;
        }

    private:
        bool OpensGate(const std::optional<Viewer>& viewer) const
        {
            if (!viewer || viewer->position.z >= FallbackLine()) return true;
            const auto [x, y, z] = viewer->position;
            const auto [fx, fy, fz] = viewer->forward;
            const float dx = layout_.goal.x - x, dy = layout_.goal.y - y, dz = pose_.line - z;
            const float denominator = std::sqrt((dx * dx + dy * dy + dz * dz) * (fx * fx + fy * fy + fz * fz));
            if (denominator < 1e-15f) return true;
            const float dot = std::clamp((dx * fx + dy * fy + dz * fz) / denominator, -1.f, 1.f);
            return std::acos(dot) * 57.29578f <= 35.f;
        }

        bool WithinKeepAway(const std::optional<Viewer>& viewer) const
        {
            return viewer && pose_.line - viewer->position.z < KeepAway;
        }

        void BeginGlide(float time, float from, int step)
        {
            glideTime_ = time;
            glideFrom_ = from;
            glideStep_ = step;
        }

        int CellsBefore(float line) const
        {
            const auto count = static_cast<int>(std::lround((layout_.endLine - layout_.firstLine) / Cell));
            const auto uncovered = static_cast<int>(std::ceil((line - RevealTolerance - layout_.firstLine) / Cell));
            return std::clamp(uncovered, 0, std::max(0, count));
        }

        template <class Emit>
        void Transition(const Pose& next, Emit& emit)
        {
            if (schedule_.Steps().empty()) return;
            const Step& step = schedule_.Steps()[std::max(0, IsGliding() ? glideStep_ : next.step)];
            const Point head{0.f, 0.f, pose_.line + pose_.offset};
            const Point top{0.f, layout_.height, head.z};
            const auto send = [&](Cue cue, int index, Point at) { emit(Signal{cue, index, at}); };
            const auto magnet = [&](int side)
            {
                send(Cue::MagnetRelease, side, {(side == 0 ? -1.f : 1.f) * layout_.halfWidth, 1.95f, seatLine_ - .125f});
            };
            if (next.phase == Phase::Tell && (pose_.phase != Phase::Tell || pose_.step != next.step))
            {
                magnet(0);
                send(Cue::Unlatch, next.step, head);
                send(Cue::Grit, 0, top);
                secondMagnet_ = false;
                lightLine_ = IsGliding() ? layout_.endLine : step.to;
                while (revealed_ < CellsBefore(lightLine_)) send(Cue::CellUncovered, revealed_++, head);
            }
            const bool startsTravel = next.phase == Phase::Travel && pose_.phase != Phase::Travel;
            const bool secondMagnet = next.phase == Phase::Tell && next.local >= Schedule::SecondMagnet;
            if (!secondMagnet_ && (secondMagnet || startsTravel))
            {
                secondMagnet_ = true;
                magnet(1);
                sweepsSeated_ = false;
            }
            if (startsTravel)
            {
                send(Cue::TrolleyRoll, next.step, top);
                send(Cue::SweepDrag, next.step, head);
                send(Cue::Whump, next.step, head);
            }
            const bool seating = next.phase == Phase::Seat || next.phase == Phase::Seated;
            if (seating && pose_.phase != Phase::Seat && pose_.phase != Phase::Seated)
            {
                const bool final = IsGliding() || step.final;
                sweepsSeated_ = true;
                stepsDone_ = std::max(stepsDone_, next.step + 1);
                seatLine_ = final ? layout_.endLine : step.to;
                send(final ? Cue::FinalSeat : Cue::Seat, next.step, head);
                send(Cue::Grit, 1, head);
                while (struck_ < revealed_)
                {
                    const Point strip{0.f, layout_.height, layout_.firstLine + Cell * struck_ + 1.8f};
                    send(Cue::StripStrike, struck_++, strip);
                }
                if (final) releaseVisible_ = true;
            }
        }

        static std::uint16_t SecondsToHalf(float seconds)
        {
            const auto bits = std::bit_cast<std::uint32_t>(std::max(0.f, seconds));
            const int exponent = static_cast<int>((bits >> 23) & 255) - 112;
            if (exponent >= 31) return 0x7c00;
            if (exponent < -10) return 0;
            const auto fraction = bits & 0x7fffff;
            if (exponent <= 0)
            {
                const auto mantissa = fraction | 0x800000;
                const int shift = 14 - exponent;
                const auto bias = (1u << (shift - 1)) - 1u + ((mantissa >> shift) & 1u);
                return static_cast<std::uint16_t>((mantissa + bias) >> shift);
            }
            return static_cast<std::uint16_t>((exponent << 10) + ((fraction + 0xfff + ((fraction >> 13) & 1)) >> 13));
        }

        Layout layout_;
        Schedule schedule_;
        Pose pose_;
        float seatLine_, lightLine_;
        float clock_ = -1.f, gateTime_ = -1.f, glideTime_ = -1.f, glideFrom_ = 0.f, lastSample_ = -1.f;
        float velocity_ = 0.f;
        int stepsDone_ = 0, glideStep_ = -1, revealed_ = 0, struck_ = 0;
        bool secondMagnet_ = false, sweepsSeated_ = true, releaseVisible_ = false;
    };
}
