#pragma once

#include "FrontRoomsStructuresWellSpiral.hpp"

namespace frontrooms::migration::structures_well::b4_l
{
    enum class Kind { Step, Uplight, Laylight };

    struct Lamp
    {
        Kind kind;
        int ordinal, tread;
        Point mount, aim, fixtureSize, tint, emission;
        float fullOuter, fullInner, intensity, range;
        bool view;
    };

    struct GridStrip { Point lo, hi; };

    inline constexpr Point DiffuserLow{16.5f,9.3f,1.5f}, DiffuserHigh{22.5f,9.3f,7.5f};
    inline constexpr Point DiffuserEmission{1.35f,1.42f,1.45f};

    inline Point Unit(Point P)
    {
        const float Length=std::sqrt(P.east*P.east+P.up*P.up+P.north*P.north);
        return {P.east/Length,P.up/Length,P.north/Length};
    }

    template<class Emit>
    void EmitLamps(Emit&& Out)
    {
        float Angle=spiral::Start;
        int Ordinal=0;
        for (int K=0;K<spiral::Risers-1;++K)
        {
            const float Span=K==spiral::Landing?spiral::LandingArc:spiral::Step;
            if (K%3==2 && K!=spiral::Landing)
            {
                const float Mid=(Angle+Span*.5f)*spiral::Degrees;
                const float East=std::cos(Mid), North=std::sin(Mid);
                Out(Lamp{Kind::Step,Ordinal++,K,{spiral::Centre.east+East*3.f,(K+1)*spiral::Rise+.26f,spiral::Centre.north+North*3.f},
                    Unit({East*.6f,-1.f,North*.6f}),{.22f,.07f,.03f},{.90f,.96f,1.f},{1.6f,1.7f,1.75f},
                    110.f,70.f,.55f,1.8f,false});
            }
            Angle+=Span;
        }
        for (float Degrees : {-80.f,-45.f,-10.f,25.f,55.f,80.f})
        {
            const float East=std::cos(Degrees*spiral::Degrees), North=std::sin(Degrees*spiral::Degrees);
            Out(Lamp{Kind::Uplight,Ordinal++,-1,{spiral::Centre.east+East*2.55f,.05f,spiral::Centre.north+North*2.55f},
                Unit({East*.45f,1.f,North*.45f}),{.16f,.16f,.06f},{.90f,.96f,1.f},{1.4f,1.5f,1.55f},
                50.f,30.f,1.4f,6.f,false});
        }
        Out(Lamp{Kind::Laylight,Ordinal,-1,{19.5f,9.2f,4.5f},{0.f,-1.f,0.f},{},{.92f,.97f,1.f},{},
            130.f,90.f,7.f,14.f,true});
    }

    template<class Emit>
    void EmitGrid(Emit&& Out)
    {
        for (int G=1;G<4;++G)
        {
            const float Along=G*1.5f;
            Out(GridStrip{{16.5f+Along-.025f,9.22f,1.5f},{16.5f+Along+.025f,9.3f,7.5f}});
            Out(GridStrip{{16.5f,9.22f,1.5f+Along-.025f},{22.5f,9.3f,1.5f+Along+.025f}});
        }
    }
}
