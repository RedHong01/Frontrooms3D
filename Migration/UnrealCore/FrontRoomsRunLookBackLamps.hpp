#pragma once

#include "FrontRoomsRunEndLookBack.hpp"

#include <limits>

namespace frontrooms::migration::run_recede::look_back
{
    struct StripLevels
    {
        float white, red;
    };

    class PulseEase
    {
    public:
        void Reset(float finalSeat,bool moving)
        {
            gateFrom_=gateTarget_=moving?1.f:0.f;
            gateTime_=Never;
            first_=previousFirst_=finalSeat<0.f?3.f:std::max(3.f,finalSeat+1.f);
            firstTime_=Never;
        }

        void Update(float time,bool moving,float finalSeat)
        {
            const float gate=moving?1.f:0.f;
            if (gate!=gateTarget_)
            {
                gateFrom_=GateAt(time);
                gateTarget_=gate;
                gateTime_=time;
            }
            const float first=finalSeat<0.f?3.f:std::max(3.f,finalSeat+1.f);
            if (first!=first_)
            {
                previousFirst_=first_;
                first_=first;
                firstTime_=time;
            }
        }

        StripLevels Sample(int cell,int revealed,float time,bool reduce) const
        {
            if (cell>=revealed) return {};
            if (time<0.f) return {1.f,0.f};
            const float front=.15f*static_cast<float>(cell);
            const float delayed=time-front;
            if (reduce)
            {
                const float blend=Smooth(delayed/.5f);
                return {1.f-blend,blend};
            }
            const float white=delayed<0.f?1.f:std::clamp(1.f-delayed/.06f,0.f,1.f);
            // SeatQuiet writes negative-infinity reveal time, giving even reserve cells the normal strip drive.
            const float redSince=time-.35f-front;
            const float red=redSince<0.f?0.f:.35f+.65f*Smooth(redSince/.4f);
            return {white,red*PulseAt(time,.15f*static_cast<float>(cell))};
        }

    private:
        static constexpr float Never=-std::numeric_limits<float>::infinity();
        static constexpr float Duration=.4f;

        float GateAt(float time) const
        {
            return Lerp(gateFrom_,gateTarget_,Smooth((time-gateTime_)/Duration));
        }

        static float PulseAtFirst(float time,float delay,float first)
        {
            float level=1.f;
            for (int index=0;index<12;++index)
            {
                const float t=time-(first+2.5f*static_cast<float>(index)+delay);
                if (t<0.f) break;
                if (t<.06f) level=std::min(level,1.f-.65f*(t/.06f));
                else if (t<.16f) level=std::min(level,.35f);
                else if (t<.56f) level=std::min(level,.35f+.65f*Smooth((t-.16f)/.4f));
            }
            return level;
        }

        float PulseAt(float time,float delay) const
        {
            float level=PulseAtFirst(time,delay,first_);
            const float transition=(time-firstTime_)/Duration;
            if (transition<1.f) level=Lerp(PulseAtFirst(time,delay,previousFirst_),level,Smooth(transition));
            return Lerp(level,1.f,GateAt(time));
        }

        float gateFrom_=0.f,gateTarget_=0.f,gateTime_=Never;
        float first_=3.f,previousFirst_=3.f,firstTime_=Never;
    };

    enum class RoomSurface { Lower,Upper,Cove,Floor,Soffit };
    struct RoomBox
    {
        Point minimum,maximum;
        RoomSurface surface;
        bool solid=false;
    };

    inline constexpr float ShortDepth=3.02f, ShortHalf=1.38f, ShortLid=2.45f;
    inline constexpr float ShortZ0=WallHalf+.002f;
    inline constexpr RoomBox ShortRoom[]={
        {{-ShortHalf-.03f,0.f,ShortZ0},{-ShortHalf,1.2f,ShortDepth},RoomSurface::Lower},
        {{-ShortHalf-.03f,1.2f,ShortZ0},{-ShortHalf,ShortLid,ShortDepth},RoomSurface::Upper},
        {{-ShortHalf,0.f,ShortZ0},{-ShortHalf+.0035f,.102f,ShortDepth},RoomSurface::Cove},
        {{ShortHalf,0.f,ShortZ0},{ShortHalf+.03f,1.2f,ShortDepth},RoomSurface::Lower},
        {{ShortHalf,1.2f,ShortZ0},{ShortHalf+.03f,ShortLid,ShortDepth},RoomSurface::Upper},
        {{ShortHalf-.0035f,0.f,ShortZ0},{ShortHalf,.102f,ShortDepth},RoomSurface::Cove},
        {{-ShortHalf-.03f,0.f,ShortDepth},{ShortHalf+.03f,1.2f,ShortDepth+.1f},RoomSurface::Lower,true},
        {{-ShortHalf-.03f,1.2f,ShortDepth},{ShortHalf+.03f,ShortLid,ShortDepth+.1f},RoomSurface::Upper,true},
        {{-ShortHalf,0.f,ShortDepth-.0035f},{ShortHalf,.102f,ShortDepth},RoomSurface::Cove},
        {{-ShortHalf,0.f,ShortZ0},{ShortHalf,.002f,ShortDepth},RoomSurface::Floor},
        {{-ShortHalf-.03f,ShortLid,ShortZ0},{ShortHalf+.03f,ShortLid+.04f,ShortDepth+.1f},RoomSurface::Soffit}
    };
}
