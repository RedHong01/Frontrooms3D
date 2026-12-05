#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace frontrooms::migration::run_recede
{
    enum class Body { Restack, Roll };
    enum class Phase { Armed, Waiting, Tell, Travel, Seat, Dwell, Seated };

    struct Step
    {
        float start, from, to, tell, travel, seat, dwell;
        int cells;
        bool final;

        float SeatedAt() const { return start + tell + travel + seat; }
    };

    struct Pose
    {
        float line;
        float offset = 0.f;
        Phase phase = Phase::Seated;
        int step = -1;
        float local = 0.f;
    };

    class Schedule
    {
    public:
        static constexpr float Acceleration = .20f;
        static constexpr float Deceleration = .15f;
        static constexpr float GlideSpeed = 6.f;
        static constexpr float GlideTell = .10f;
        static constexpr float SecondMagnet = .03f;

        Schedule(float from, float to, Body body, float cell = 3.f) : from_(from), to_(to)
        {
            const int length = RoundedCells((to - from) / cell);
            if (length == 0) return;
            const int count = std::max(1, length - 1);
            steps_.reserve(count);
            float line = from;
            for (int i = 0; i < count; ++i)
            {
                const bool final = i == count - 1;
                const int cells = i == 0 && length >= 2 ? 2 : 1;
                const float next = line + cells * cell;
                const float tell = i == 0 || final ? .25f : .15f;
                const float travel = body == Body::Restack
                    ? (cells == 2 ? 1.1f : final ? 1.f : .8f)
                    : (cells == 2 ? .75f : final ? .9f : .5f);
                const float seat = final ? .35f : body == Body::Restack ? .2f : .15f;
                const float dwell = final ? 0.f : .2f;
                steps_.push_back({duration_, line, next, tell, travel, seat, dwell, cells, final});
                line = next;
                duration_ += tell + travel + seat + dwell;
            }
        }

        const std::vector<Step>& Steps() const { return steps_; }
        float Duration() const { return duration_; }

        Pose Sample(float time) const
        {
            if (steps_.empty()) return {from_};
            if (time < 0.f) return {from_, 0.f, Phase::Waiting};
            for (int i = 0; i < static_cast<int>(steps_.size()); ++i)
            {
                const Step& step = steps_[i];
                float local = time - step.start;
                if (local < 0.f) break;
                if (local < step.tell) return {step.from, Jolt(local), Phase::Tell, i, local};
                local -= step.tell;
                if (local < step.travel)
                    return {step.from + Travel(local, step.travel, step.to - step.from), 0.f, Phase::Travel, i, local};
                local -= step.travel;
                if (local < step.seat)
                    return {step.to, Overshoot(local, step.seat, step.final), Phase::Seat, i, local};
                local -= step.seat;
                if (step.final) return {step.to, 0.f, Phase::Seated, i, local};
                if (local < step.dwell) return {step.to, 0.f, Phase::Dwell, i, local};
            }
            return {to_, 0.f, Phase::Seated, static_cast<int>(steps_.size()) - 1};
        }

        Pose SampleGlide(float time, float start) const
        {
            const float length = to_ - start;
            const float travel = length / GlideSpeed + (Acceleration + Deceleration) * .5f;
            if (time < GlideTell) return {start, Jolt(time, .6f), Phase::Tell, -1, time};
            time -= GlideTell;
            if (time < travel) return {start + Travel(time, travel, length), 0.f, Phase::Travel, -1, time};
            time -= travel;
            if (time < .35f) return {to_, Overshoot(time, .35f, true), Phase::Seat, -1, time};
            return {to_, 0.f, Phase::Seated, -1, time - .35f};
        }

    private:
        static int RoundedCells(float length)
        {
            if (length <= 0.f || !std::isfinite(length)) return 0;
            // Unity's RoundToInt rounds exact midpoints to even.
            const float whole = std::floor(length);
            const float fraction = length - whole;
            const int cells = static_cast<int>(whole);
            return cells + (fraction > .5f || (fraction == .5f && cells % 2 != 0) ? 1 : 0);
        }

        static float Travel(float time, float total, float length)
        {
            if (length <= 0.f || total <= 0.f) return 0.f;
            time = std::clamp(time, 0.f, total);
            const float speed = length / std::max(.01f, total - (Acceleration + Deceleration) * .5f);
            if (time <= Acceleration) return speed * time * time / (2.f * Acceleration);
            if (time <= total - Deceleration) return speed * Acceleration * .5f + speed * (time - Acceleration);
            const float remaining = total - time;
            return length - speed * remaining * remaining / (2.f * Deceleration);
        }

        static float Jolt(float time, float scale = 1.f)
        {
            if (time < 0.f) return 0.f;
            if (time < .04f) return -.015f * scale * std::sin(Pi * .5f * time / .04f);
            if (time < .14f) return -.015f * scale * std::cos(Pi * .5f * (time - .04f) / .10f);
            return 0.f;
        }

        static float Overshoot(float time, float duration, bool heavy)
        {
            if (time < 0.f || time >= duration) return 0.f;
            const float amplitude = heavy ? .035f : .030f;
            const float phase = time / duration;
            if (phase < .45f) return amplitude * std::sin(Pi * phase / .45f);
            return -.25f * amplitude * std::sin(Pi * (phase - .45f) / .55f);
        }

        static constexpr float Pi = 3.14159274f;
        std::vector<Step> steps_;
        float from_;
        float to_;
        float duration_ = 0.f;
    };
}
