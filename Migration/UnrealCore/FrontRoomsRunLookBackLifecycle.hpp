#pragma once

#include "FrontRoomsRunEndLookBack.hpp"
#include "FrontRoomsRunStudyEntrance.hpp"

#include <array>

namespace frontrooms::migration::run_recede::look_back
{
    class AlarmCycle
    {
    public:
        void Arrived(float feetZ) { lastFeet_=feetZ; }
        void SetReceding(bool receding) { receding_=receding; }
        void SetDoorEntrance(bool door) { doorEntrance_=!receding_ && door; }
        Phase Current() const { return phase_; }
        float Clock() const { return clock_; }
        float FinalSeatTime() const { return finalSeat_; }
        float ArmLine() const { return receding_ && !receded_?9.f:run_study::entrance::Aperture(doorEntrance_).arm; }

        bool ObserveFeet(float across,float travel)
        {
            const bool crossing=phase_==Phase::Armed && lastFeet_<ArmLine() && travel>=ArmLine() &&
                std::abs(across)<1.5f && travel<42.f;
            lastFeet_=travel;
            return crossing && Trip();
        }

        bool PressT()
        {
            if (phase_==Phase::Armed) return Trip();
            if (phase_!=Phase::Tripped) return false;
            phase_=Phase::Resetting;
            clock_=0.f;
            return true;
        }

        void Advance(float delta)
        {
            if (phase_!=Phase::Armed) clock_+=delta;
        }

        void ReachedFinal()
        {
            receded_=true;
            finalSeat_=phase_==Phase::Tripped?clock_:-1.f;
        }

        static float ResetEnd(float headLine,bool reduce)
        {
            return .45f+.15f*std::ceil(headLine/3.f)+(reduce?.5f:.4f)+.2f;
        }

        bool FinishRestrike(float headLine,bool reduce)
        {
            if (phase_!=Phase::Resetting || clock_<ResetEnd(headLine,reduce)) return false;
            phase_=Phase::Armed;
            clock_=0.f;
            return true;
        }

        static bool ReturnsToEntrance(float walkerTravel,float restLine,bool blockedByRestoredGeometry=false)
        {
            return (walkerTravel>restLine-.45f && walkerTravel<42.1f) || blockedByRestoredGeometry;
        }

        void FullReset(float walkerTravel)
        {
            phase_=Phase::Armed;
            clock_=0.f;
            finalSeat_=-1.f;
            receded_=false;
            lastFeet_=walkerTravel;
        }

    private:
        bool Trip()
        {
            phase_=Phase::Tripped;
            clock_=0.f;
            return true;
        }

        Phase phase_=Phase::Armed;
        float clock_=0.f, lastFeet_=-10.f, finalSeat_=-1.f;
        bool receded_=false,receding_=true,doorEntrance_=false;
    };

    inline float WhiteRestrike(float clock,float travel,bool reduce)
    {
        const float cell=std::floor(std::max(0.f,travel)/3.f);
        if (reduce)
        {
            const float since=clock-cell*.15f;
            return since<0.f?0.f:Smooth(since/.5f);
        }
        const float flick=cell*.025f;
        if (clock>=flick && clock<flick+.08f) return .55f;
        const float since=clock-(.45f+cell*.15f);
        return since<0.f?0.f:Lerp(.35f,1.f,Smooth(since/.4f));
    }

    enum class GhostSurface { Lower,Upper,Soffit,Wax };
    struct GhostBox
    {
        Point minimum,maximum;
        GhostSurface finish;
    };

    inline constexpr float GhostLines[]={21.f,27.f,33.f,36.f,39.f};

    inline std::array<GhostBox,6> GhostBand(float line)
    {
        const float z0=line-.1f,z1=line+.1f;
        const float wall=HalfWidth-.003f;
        return {{
            {{-wall-.002f,0.f,z0},{-wall+.002f,1.2f,z1},GhostSurface::Lower},
            {{-wall-.002f,1.2f,z0},{-wall+.002f,Ceiling-.003f,z1},GhostSurface::Upper},
            {{wall-.002f,0.f,z0},{wall+.002f,1.2f,z1},GhostSurface::Lower},
            {{wall-.002f,1.2f,z0},{wall+.002f,Ceiling-.003f,z1},GhostSurface::Upper},
            {{-HalfWidth,Ceiling-.006f,z0},{HalfWidth,Ceiling-.002f,z1},GhostSurface::Soffit},
            {{-HalfWidth+.003f,.0005f,z0},{HalfWidth-.003f,.0025f,z1},GhostSurface::Wax}
        }};
    }
}
