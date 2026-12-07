#pragma once

#include <cmath>
#include <string_view>

namespace frontrooms::migration::sp6_dry_fixtures
{
    struct Vec { float x,y,z; }; // District-local Unity metres.
    enum class Family { Corridor, WetBlockCeiling, Weir, Dome };
    enum class Form { Spot, Point };
    struct Fixture
    {
        std::string_view name;
        Family family;
        int ordinal;
        Form form;
        Vec mount, aim, size, tint, emission;
        float outer, inner, intensity, range;
        bool view = false;
    };
    inline constexpr Vec Cool{.92f,.98f,1.f}, StepTint{.90f,.96f,1.f}, SoftLens{1.4f,1.5f,1.55f};
    inline constexpr Vec StepLens{1.6f,1.7f,1.75f}, FlushLens{1.5f,1.6f,1.65f};
    inline constexpr float Degrees=3.14159265358979323846f/180.f;
    inline Vec Unit(Vec P)
    {
        const float Scale=1.f/std::sqrt(P.x*P.x+P.y*P.y+P.z*P.z);
        return {P.x*Scale,P.y*Scale,P.z*Scale};
    }

    template<class Visit>
    void Emit(Visit&& Out)
    {
        constexpr Vec Down{0.f,-1.f,0.f};
        int Ordinal=0;
        for (float Z : {-1.5f,1.5f,4.5f})
            Out(Fixture{"sealed flush lens (F5)",Family::Corridor,Ordinal++,Form::Spot,{4.5f,2.9f-.05f,Z},Down,
                {.5f,.5f,.06f},Cool,FlushLens,150.f,110.f,2.2f,7.f});

        // Beach and Island fixtures consume original slots. Their fitted WallBoxes and wet niches are owned elsewhere.
        Ordinal+=8+9;
        Out(Fixture{"vapour-tight globe (F7)",Family::WetBlockCeiling,Ordinal++,Form::Point,{4.5f,2.9f-.25f,34.5f},Down,
            {.22f,.22f,.22f},{.95f,.98f,1.f},{1.6f,1.65f,1.7f},0.f,0.f,1.6f,5.f});
        ++Ordinal; // C9 immersed niche.
        for (float Z : {27.f,33.f,36.f})
            Out(Fixture{"weir light",Family::Weir,Ordinal++,Form::Spot,{16.5f,5.4f-.07f,Z+1.f},Unit({0.f,-1.f,-.35f}),
                {.45f,.45f,.12f},Cool,SoftLens,150.f,110.f,2.f,12.f});

        // Weir submerged lights, WallBoxes and fills; its additional niche is outside the ordinal ledger.
        Ordinal+=3+5+3;
        Ordinal+=2; // Two fitted Dome WallBoxes.
        Out(Fixture{"gallery soffit downlight",Family::Dome,Ordinal++,Form::Spot,{1.5f,1.2f-.25f,46.5f},Down,
            {.25f,.25f,.05f},Cool,SoftLens,110.f,70.f,1.6f,6.f});
        Out(Fixture{"gallery soffit downlight",Family::Dome,Ordinal++,Form::Spot,{4.5f,1.2f-.25f,45.f},Down,
            {.25f,.25f,.05f},Cool,SoftLens,110.f,70.f,1.6f,6.f});
        Ordinal+=3; // Immersed dome niches.
        for (int Flight=0;Flight<2;++Flight)
            for (int K=2;K<=8;K+=3)
            {
                const float Base=Flight==0?-1.8f:-.3f, North=Flight==0?38.4f:42.3f;
                Out(Fixture{"B2 step light",Family::Dome,Ordinal++,Form::Spot,
                    {-2.83f,Base+K*.15f+.26f,North+(K-.5f)*.3f},Unit({.6f,-1.f,0.f}),
                    {.22f,.07f,.03f},StepTint,StepLens,110.f,70.f,.45f,1.6f});
            }
        Out(Fixture{"B2 landing light",Family::Dome,Ordinal++,Form::Spot,{-2.83f,.2f,41.7f},Unit({.5f,-1.f,0.f}),
            {.3f,.1f,.04f},StepTint,StepLens,120.f,80.f,.8f,2.5f});

        float Angle=112.f;
        for (int K=0;K<17;++K)
        {
            if (K%3==2)
            {
                const float Mid=(Angle+14.58f*.5f)*Degrees;
                const float East=std::cos(Mid), North=std::sin(Mid);
                Out(Fixture{"B4-M step light",Family::Dome,Ordinal++,Form::Spot,
                    {6.f+East*.86f,-1.8f+(K+1)*(3.f/18.f)+.26f,39.f+North*.86f},Unit({East*.6f,-1.f,North*.6f}),
                    {.22f,.07f,.03f},StepTint,StepLens,110.f,70.f,.45f,1.6f});
            }
            Angle+=14.58f;
        }
        Out(Fixture{"B4-M eye uplight",Family::Dome,Ordinal++,Form::Spot,{6.f,-1.8f+.04f,39.f},{0.f,1.f,0.f},
            {.2f,.2f,.05f},Cool,FlushLens,70.f,50.f,1.8f,6.f});
        Out(Fixture{"oculus (metal-halide downlight)",Family::Dome,Ordinal,Form::Spot,{1.5f,7.1f,43.5f},Down,
            {},{.95f,.98f,1.f},{},21.f,18.f,120.f,14.f,true});
    }
}
