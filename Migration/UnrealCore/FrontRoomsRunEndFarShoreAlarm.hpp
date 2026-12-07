#pragma once

#include "FrontRoomsRunEndFarShore.hpp"
#include "FrontRoomsLampPerlin.hpp"

#include <array>
#include <limits>

namespace frontrooms::migration::run_recede::far_shore
{
    enum class Look : int { Today, Alarm, Pulse, Tide };
    enum class Reflection { Level0, DeadLamp };

    inline Reflection ReflectionAt(Alarm phase,float clock,Look look,float cameraZ,bool gap)
    {
        if (gap) return Reflection::DeadLamp;
        if (cameraZ>HallStart) return Reflection::Level0;
        if (phase==Alarm::Resetting) return clock<.45f?Reflection::DeadLamp:Reflection::Level0;
        if (phase!=Alarm::Tripped) return Reflection::Level0;
        if (look==Look::Tide && cameraZ>3.2f*(clock-.25f)) return Reflection::Level0;
        return Reflection::DeadLamp;
    }

    inline constexpr float ReflectionLinear=.5f;
    inline constexpr int LastShownStrip=8;

    struct StripDrive
    {
        float white=1.f,red=0.f,lens=1.f,tube=0.f;
    };

    struct AlarmFrame
    {
        Alarm phase=Alarm::Armed;
        Look look=Look::Pulse;
        float dt=0.f,clock=0.f,displacement=0.f,speed=0.f,seat=-1.f;
        bool held=false,reduce=false;
    };

    inline float WhiteDrop(float t,bool reduce)
    {
        return std::clamp(1.f-t/(reduce?.5f:.06f),0.f,1.f);
    }

    inline float Afterglow(float t,bool reduce)
    {
        if (t<0.f) return 0.f;
        const float end=reduce?.5f:.06f;
        return t<=end?.03f:.03f*std::exp(-(t-end)/.5f);
    }

    inline float RedRise(float t,bool reduce)
    {
        if (t<0.f) return 0.f;
        return reduce?Smooth(t/.5f):.35f+.65f*Smooth(t/.4f);
    }

    inline float Restrike(float t,float z,bool reduce)
    {
        const float cell=std::floor(std::max(0.f,z)/3.f);
        if (reduce)
        {
            const float delay=t-cell*.15f;
            return delay<0.f?0.f:Smooth(delay/.5f);
        }
        const float flick=cell*.025f;
        if (t>=flick && t<flick+.08f) return .55f;
        const float delay=t-(.45f+cell*.15f);
        return delay<0.f?0.f:.35f+(1.f-.35f)*Smooth(delay/.4f);
    }

    inline float HeadRise(float delay,bool reduce)
    {
        if (reduce) return Smooth(delay/.5f);
        const float k=std::clamp(delay/.18f,0.f,1.f);
        return k*k;
    }

    class PulseSchedule
    {
    public:
        void Reset(bool held,float seat)
        {
            From=Target=held?1.f:0.f;
            GateTime=FirstTime=Never;
            First=OldFirst=SeatTime(seat);
        }

        void Update(float time,bool held,float seat)
        {
            const float gate=held?1.f:0.f;
            if (gate!=Target)
            {
                From=Gate(time);
                Target=gate;
                GateTime=time;
            }
            const float start=SeatTime(seat);
            if (start!=First)
            {
                OldFirst=First;
                First=start;
                FirstTime=time;
            }
        }

        float Level(float time,float delay) const
        {
            float value=At(time,delay,First);
            const float u=(time-FirstTime)/.4f;
            if (u<1.f) value=Lerp(At(time,delay,OldFirst),value,Smooth(u));
            return Lerp(value,1.f,Gate(time));
        }

    private:
        static constexpr float Never=-std::numeric_limits<float>::infinity();
        static float Lerp(float a,float b,float t) { return a+(b-a)*std::clamp(t,0.f,1.f); }
        static float SeatTime(float seat) { return seat>=0.f?std::max(3.f,seat+1.f):3.f; }
        float Gate(float t) const
        {
            const float u=(t-GateTime)/.4f;
            return u>=1.f?Target:Lerp(From,Target,Smooth(u));
        }
        static float At(float t,float delay,float first)
        {
            float level=1.f;
            for (int k=0;k<12;++k)
            {
                const float s=t-(first+2.5f*k+delay);
                if (s<0.f) break;
                if (s<.06f) level=std::min(level,1.f-.65f*(s/.06f));
                else if (s<.16f) level=std::min(level,.35f);
                else if (s<.56f) level=std::min(level,.35f+.65f*Smooth((s-.16f)/.4f));
            }
            return level;
        }
        float From=0.f,Target=0.f,GateTime=Never;
        float First=3.f,OldFirst=3.f,FirstTime=Never;
    };

    struct CatchTimes { float band=-1.f,tide=-1.f; };

    class IslandAlarm
    {
    public:
        explicit IslandAlarm(std::array<float,2> headRest) : IslandHeads(headRest) {}
        void UseFixedLining() { bFixedLining=true; }
        bool PilotOn(float fallbackClock) const { return bFixedLining?Frame.phase!=Alarm::Tripped:fallbackClock<0.f; }

        void Reset()
        {
            StripHits={};
            HeadHits={};
            Frame={};
            Pulse.Reset(false,-1.f);
        }

        void Update(AlarmFrame next)
        {
            const auto previous=Frame.phase;
            Frame=next;
            if (previous!=next.phase)
            {
                Pulse.Reset(next.held,next.seat);
                if (next.phase==Alarm::Tripped) { StripHits={}; HeadHits={}; }
            }
            StutterClock+=next.dt;
            if (next.phase!=Alarm::Tripped) return;
            if (!bFixedLining)
            {
                for (int i=0;i<3;++i)
                    Catch(StripHits[i],StripRest(i+6),1.8f,0.f);
                for (int i=0;i<2;++i)
                    Catch(HeadHits[i],IslandHeads[i],0.f,.35f);
            }
            if (next.look==Look::Pulse && !next.reduce) Pulse.Update(next.clock,next.held,next.seat);
        }

        static float StripRest(int index) { return 1.8f+3.f*index; }

        StripDrive Strip(int index) const
        {
            if (index<0 || index>LastShownStrip) return {0.f,0.f,0.f,0.f};
            const float rest=StripRest(index);
            const bool island=!bFixedLining && index>=6;
            const float z=rest+(island?Frame.displacement:0.f);
            const float t=Frame.clock;
            if (Frame.phase==Alarm::Armed)
            {
                const float s=index==4?Stutter():1.f;
                return {s,0.f,s,0.f};
            }
            const bool reduce=Frame.reduce;
            if (Frame.phase==Alarm::Resetting)
            {
                const float w=Restrike(t,z,reduce);
                return {w,0.f,w,0.f};
            }
            if (Frame.look==Look::Today)
            {
                const float white=WhiteDrop(t,reduce);
                const float start=reduce?.25f:.35f+.004f*rest;
                return {white,0.f,Lens(t,white,reduce),HeadRise(t-start,reduce)};
            }
            if (Frame.look==Look::Tide)
            {
                const float start=island?StripHits[index-6].tide:.25f+rest/3.2f;
                const float red=start<0.f?0.f:Smooth((t-start)/(reduce?.5f:.4f));
                return {1.f-red,red,1.f-red,red};
            }
            const float start=island?StripHits[index-6].band:.15f*index;
            if (start<0.f) return {};
            const float local=t-start;
            if (reduce)
            {
                const float k=Smooth(local/.5f);
                return {1.f-k,k,1.f-k,k};
            }
            const float white=local<0.f?1.f:WhiteDrop(local,false);
            float red=RedRise(t-.35f-start,false);
            // Inside the treatment the red lag is subtracted from the local clock.
            if (island) red=RedRise(local-.35f,false);
            if (Frame.look==Look::Pulse)
            {
                const float delay=island?.15f*((z-1.8f)/3.f):.15f*index;
                red*=Pulse.Level(t,delay);
            }
            return {white,red,local<0.f?1.f:Lens(local,white,false),red};
        }

        float Head(int cell,int index,float restZ,bool goal,float headZ) const
        {
            if (Frame.phase!=Alarm::Tripped || cell>LastShownStrip) return 0.f;
            const auto look=Frame.look;
            const bool reduce=Frame.reduce;
            float start;
            if (goal || look==Look::Today)
                start=reduce?.25f:.35f+.004f*(goal?headZ:restZ);
            else if (!bFixedLining && cell>=6)
            {
                const auto& hit=HeadHits[index];
                start=look==Look::Tide?hit.tide:hit.band;
                if (start<0.f) return 0.f;
            }
            else start=look==Look::Tide?.25f+restZ/3.2f:.35f+restZ/20.f;
            return HeadRise(Frame.clock-start,reduce);
        }

        CatchTimes StripCatch(int index) const { return StripHits[index]; }
        CatchTimes HeadCatch(int index) const { return HeadHits[index]; }

    private:
        static float Lens(float t,float white,bool reduce)
        {
            const float glow=Afterglow(t,reduce);
            return glow+(1.f-glow)*white;
        }

        float Stutter() const
        {
            if (Frame.reduce) return .78f;
            const float t=StutterClock+3.1f;
            const float wave=.5f+.5f*std::sin(t*3.7f)*(.68f+.32f*std::sin(t*1.13f));
            const float dropout=lamps::UnityPerlin(t*.92f,7.3f)>.77f?.38f:1.f;
            return .78f*(.86f+.14f*std::clamp(wave,0.f,1.f))*dropout;
        }

        void Catch(CatchTimes& hit,float rest,float origin,float lag)
        {
            const float z=rest+Frame.displacement,t=Frame.clock;
            if (hit.band<0.f)
            {
                // Source strips sum BandOrigin + BandSpeed * t; heads have a later departure.
                const float front=lag==0.f?origin+20.f*t:20.f*(t-lag);
                if (front>=z) hit.band=std::max(lag,t-(front-z)/std::max(1.f,20.f-Frame.speed));
            }
            if (hit.tide<0.f)
            {
                const float front=3.2f*(t-.25f);
                if (front>=z) hit.tide=std::max(.25f,t-(front-z)/std::max(.5f,3.2f-Frame.speed));
            }
        }

        bool bFixedLining=false;
        AlarmFrame Frame;
        PulseSchedule Pulse;
        float StutterClock=0.f;
        std::array<float,2> IslandHeads;
        std::array<CatchTimes,3> StripHits{};
        std::array<CatchTimes,2> HeadHits{};
    };
}
