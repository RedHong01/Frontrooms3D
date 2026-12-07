#pragma once

#include <array>

namespace frontrooms::migration::run_study
{
    enum class LengthVariant { Plain21,Plain27,Plain36,Plain42,Recede36,Recede42 };

    struct Length
    {
        float rest,final;
        constexpr bool Receding() const { return rest<final; }
        constexpr bool HasBlindAtRest() const { return rest<42.f-.01f; }
        constexpr bool StaticGoalCanOpen() const { return !Receding() && !HasBlindAtRest(); }
    };

    inline constexpr std::array<Length,6> Lengths{{
        {21.f,21.f},{27.f,27.f},{36.f,36.f},{42.f,42.f},{27.f,36.f},{27.f,42.f}
    }};

    constexpr Length DescribeLength(LengthVariant variant)
    {
        return Lengths[static_cast<unsigned>(variant)];
    }

    constexpr LengthVariant NextLength(LengthVariant variant)
    {
        return static_cast<LengthVariant>((static_cast<unsigned>(variant)+1u)%Lengths.size());
    }
}
