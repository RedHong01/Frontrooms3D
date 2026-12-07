#pragma once

#include <array>
#include <cmath>

namespace frontrooms::migration::run_recede::grit
{
    enum class Bounce { Armed, Tripped, Red };
    enum class Alarm { Armed, Tripped, Resetting };
    using Color = std::array<float,3>;
    using SH = std::array<Color,9>;

    inline Bounce CorridorBounce(Alarm phase, float seconds)
    {
        if (phase==Alarm::Resetting) return seconds<.45f ? Bounce::Tripped : Bounce::Armed;
        if (phase==Alarm::Tripped) return seconds<.35f ? Bounce::Tripped : Bounce::Red;
        return Bounce::Armed;
    }

    inline SH Ambient(Bounce bounce)
    {
        Color tint{.93f,.97f,1.f};
        Color levels{.06f,.25f,.40f};  // Sky, equator and ground in Unity's Lighting window order.
        if (bounce==Bounce::Tripped)
        {
            tint={1,1,1};
            levels={.025f,.05f,.07f};
        }
        else if (bounce==Bounce::Red)
        {
            tint={1,.30f,.24f};
            levels={.05f,.06f,.08f};
        }

        constexpr std::array<std::array<float,9>,3> basis{{
            { .166666657f, .272165477f, 0, 0, 0, 0, -.02604167f, 0, -.07812499f },
            { .6666666f,   0,           0, 0, 0, 0,  .05208331f, 0,  .156249985f },
            { .166666657f,-.272165477f, 0, 0, 0, 0, -.02604167f, 0, -.07812499f },
        }};
        SH raw{};
        for (int band=0; band<3; ++band)
            for (int order=0; order<9; ++order)
                for (int channel=0; channel<3; ++channel)
                    raw[order][channel]+=tint[channel]*levels[band]*basis[band][order];

        // Unity unity_SHA, unity_SHB and unity_SHC coefficients in the shader's monomial order.
        SH out{raw[0],raw[3],raw[1],raw[2],raw[4],raw[5],raw[6],raw[7],raw[8]};
        for (int channel=0; channel<3; ++channel)
        {
            out[0][channel]-=raw[6][channel];
            out[6][channel]*=3.f;
        }
        return out;
    }

    inline float SRGBToLinear(float v)
    {
        return v<=.04045f ? v/12.92f : std::pow((v+.055f)/1.055f,2.4f);
    }

    inline constexpr float FogDensity = .014f;
    inline constexpr float NearMetres = .06f;
    inline constexpr float FarMetres = 46.f;

    // Unity unity_FogParams.x, applied with exp2 of the squared optical distance.
    inline constexpr float FogExp2Scale = FogDensity*1.2011224088f;
}
