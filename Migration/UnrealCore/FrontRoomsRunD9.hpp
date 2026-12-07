#pragma once

#include "FrontRoomsRunLights.hpp"
#include <array>

namespace frontrooms::migration::run_d9
{
    using run_rooms::AlarmRigState;
    using run_rooms::PlainAlarmLayout;

    enum class Receiver : std::uint8_t { None = 0, Low = 201, High = 202, Unit = 203 };
    enum class Look : std::uint8_t { Today, Circuit, Pulse };

    constexpr Receiver Classify(float bottomMetres)
    {
        return bottomMetres > 2.4f ? Receiver::High : Receiver::Low;
    }

    struct Coefficients
    {
        float constant, vertical, quadratic;
        std::array<float,3> tint;

        std::array<float,3> Evaluate(float upNormal) const
        {
            const float value = constant + vertical*upNormal + quadratic*upNormal*upNormal;
            return {value*tint[0],value*tint[1],value*tint[2]};
        }
    };

    constexpr Coefficients Bounce(float up, float side, float down, std::array<float,3> tint)
    {
        return {side,(up-down)*.5f,(up+down)*.5f-side,tint};
    }

    inline constexpr auto Armed = Bounce(.06f,.25f,.40f,{.93f,.97f,1.f});
    inline constexpr auto Tripped = Bounce(.025f,.05f,.07f,{1.f,1.f,1.f});
    inline constexpr auto HighTripped = Bounce(.025f,.06f,.12f,{1.f,1.f,1.f});
    inline constexpr auto UnitTripped = Bounce(.07f,.12f,.20f,{1.f,.90f,.78f});
    inline constexpr auto RedTripped = Bounce(.05f,.06f,.08f,{1.f,.30f,.24f});
    inline constexpr auto RedHighTripped = Bounce(.025f,.06f,.12f,{1.f,.30f,.24f});

    struct Weights
    {
        float white = 1.f, heads = 0.f;
        bool red = false;
    };

    inline float QuantizeWeight(float weight)
    {
        const float steps = weight*32.f;
        const int floor = static_cast<int>(steps);
        const float difference = steps-floor;
        return (floor + (difference > .5f || (difference == .5f && (floor & 1)))) / 32.f;
    }

    inline Weights Levels(const PlainAlarmLayout& layout, AlarmRigState state, float clock, bool reduced, Look look)
    {
        using run_rooms::ClampUnit;
        if (state == AlarmRigState::Armed) return {};
        const bool red = look != Look::Today;
        if (state == AlarmRigState::Resetting)
            return {run_rooms::RestrikeAt(layout.cells/2,clock,reduced),reduced ? ClampUnit(1.f-clock/.5f) : 0.f,red};

        float white = ClampUnit(1.f-clock/(reduced ? .5f : .06f));
        if (red && !reduced)
        {
            white = 0.f;
            for (int i = 0; i < layout.cells; ++i)
                white += ClampUnit(1.f-(clock-layout.FrontAt(layout.StripZ(i)))/.06f);
            white /= layout.cells;
        }

        float heads = 0.f;
        if (reduced)
            heads = run_study::Smooth((clock-PlainAlarmLayout::reducedDelay)/PlainAlarmLayout::reducedEnvelope);
        else
        {
            for (int i = 0; i < layout.HeadCount(); ++i)
            {
                const float start = red ? layout.HeadStart(i,false) : PlainAlarmLayout::headDelay + .004f*layout.UnitZ(i);
                const float rising = ClampUnit((clock-start)/.18f);
                heads += rising*rising;
            }
            heads /= layout.HeadCount();
        }

        return {red ? QuantizeWeight(white) : white,red ? QuantizeWeight(heads) : heads,red};
    }

    inline std::array<float,3> Irradiance(Receiver receiver, const Weights& weights, float upNormal)
    {
        const auto a = Armed.Evaluate(upNormal);
        const auto& tripped = receiver == Receiver::Unit ? UnitTripped :
            receiver == Receiver::High ? (weights.red ? RedHighTripped : HighTripped) :
            (weights.red ? RedTripped : Tripped);
        const auto b = tripped.Evaluate(upNormal);
        return {std::max(0.f,a[0]*weights.white + b[0]*weights.heads),
            std::max(0.f,a[1]*weights.white + b[1]*weights.heads),
            std::max(0.f,a[2]*weights.white + b[2]*weights.heads)};
    }
}
