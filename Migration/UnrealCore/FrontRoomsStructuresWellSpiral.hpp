#pragma once

#include "FrontRoomsStructuresWellCore.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace frontrooms::migration::structures_well::spiral
{
    constexpr float Degrees = 3.14159265358979323846f / 180.f;
    constexpr float Inner = 2.95f, Outer = 4.40f, Rise = .15f, Step = 5.818f;
    constexpr float LandingArc = 22.6f, RibbonWidth = .1f, Height = 1.07f;
    constexpr float Start = 90.f - (28.f * Step + LandingArc);
    constexpr int Landing = 14, Risers = 30;
    constexpr Point Centre{19.5f, 0.f, 4.5f};

    struct Sample { float angle, height; };
    struct Tread { float from, to, top, foot; };
    struct Quad { std::array<Point,4> points; };
    struct Barrier { Point centre, forward, size; };
    struct Blocker { Point min, max; };

    inline constexpr std::array<Blocker,2> RelayOnly{{
        {{17.9f,0.f,0.f},{19.15f,2.6f,1.8f}},
        {{18.2f,4.5f,7.45f},{19.5f,4.5f+2.6f,9.f}}
    }};

    inline Point Polar(float Radius, float Angle, float Y)
    {
        const float Rad = Angle * Degrees;
        return {Centre.east + std::cos(Rad) * Radius, Y,
                Centre.north + std::sin(Rad) * Radius};
    }

    inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }

    template<class Emit>
    void ArcSegments(const std::vector<Sample>& Samples, Emit&& Out)
    {
        for (std::size_t k = 0; k + 1 < Samples.size(); ++k)
        {
            const Sample A = Samples[k], B = Samples[k + 1];
            const int Segments = std::max(1, static_cast<int>(std::ceil(std::abs(B.angle - A.angle) / 6.f)));
            for (int s = 0; s < Segments; ++s)
            {
                const float From = static_cast<float>(s) / Segments;
                const float To = static_cast<float>(s + 1) / Segments;
                Out(Sample{Lerp(A.angle,B.angle,From),Lerp(A.height,B.height,From)},
                    Sample{Lerp(A.angle,B.angle,To),Lerp(A.height,B.height,To)});
            }
        }
    }

    template<class Emit>
    void EmitDrySpiral(Emit&& Out)
    {
        constexpr float Base = 0.f;
        std::vector<Sample> Nosing{{Start,Base}};
        std::vector<Sample> Walk{{Start - Step * .5f,Base}};
        float Angle = Start;
        for (int k = 0; k < Risers - 1; ++k)
        {
            const float Span = k == Landing ? LandingArc : Step;
            const float Top = Base + (k + 1) * Rise;
            const float End = Angle + Span;
            Out(Tread{Angle,End,Top,k == 0 ? Base : Top - Rise});
            if (k > 0) Nosing.push_back({Angle,Top});
            if (k == Landing)
            {
                Walk.push_back({Angle + Step * .5f,Top});
                Walk.push_back({End - Step * .5f,Top});
            }
            else Walk.push_back({Angle + Span * .5f,Top});
            Angle = End;
        }
        Nosing.push_back({Angle,Base + Risers * Rise});
        Walk.push_back({Angle + Step * .5f,Base + Risers * Rise});

        ArcSegments(Walk,[&](Sample A, Sample B)
        {
            Out(Quad{{Polar(Inner + .01f,A.angle,A.height),Polar(Inner + .01f,B.angle,B.height),
                      Polar(Outer - .01f,B.angle,B.height),Polar(Outer - .01f,A.angle,A.height)}});
        });
        const auto Ribbon = [&](float R0, float R1)
        {
            ArcSegments(Nosing,[&](Sample A, Sample B)
            {
                const float Middle = (A.angle + B.angle) * .5f;
                const float Rad = Middle * Degrees;
                const Point OA = Polar(R1,A.angle,0.f), OB = Polar(R1,B.angle,0.f);
                const float X = OB.east - OA.east, Z = OB.north - OA.north;
                const float Chord = std::sqrt(X*X + Z*Z) + .02f;
                Out(Barrier{Polar((R0+R1)*.5f,Middle,(A.height+B.height)*.5f+(Height-.3f)*.5f),
                            {-std::sin(Rad),0.f,std::cos(Rad)},
                            {std::max(.05f,R1-R0),Height+.3f+std::abs(B.height-A.height),Chord}});
            });
        };
        Ribbon(Outer,Outer + RibbonWidth);
        Ribbon(Inner - RibbonWidth,Inner);
        for (const auto& B : RelayOnly) Out(B);
    }
}
