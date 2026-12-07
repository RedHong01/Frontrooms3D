#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::door_swing
{
    constexpr float Pi=3.14159265358979323846f;
    constexpr float Carry=2.f, EaseKeep=.27f, BargeKeep=.40f, EasePush=.12f, BargePush=.05f;
    constexpr float RelayPush=.05f, RelayKeep=.30f, RelayContact=.19f;
    constexpr int MaxBounces=8;

    struct Stop
    {
        float restitution,softSpeed,floatRate,damping,maxRebound,restSpeed;
    };

    inline constexpr Stop MapStop{.74f,1200.f,13.f,.65f,7.f,12.f};

    struct Settle
    {
        float rate,damping,ramp;
    };

    inline constexpr Settle UnlockCrack{15.7f,.6f,.10f};

    struct Open
    {
        float from=0.f,stop=0.f,launch=0.f,push=0.f,keep=0.f,start=0.f,carry=0.f;
        Stop stopping=MapStop;
    };

    struct Sample
    {
        float angle=0.f,speed=0.f;
        bool atRest=false;
    };

    inline float Restitution(const Stop& stop,float speed)
    {
        return stop.restitution/(1.f+std::max(0.f,speed)/std::max(1.f,stop.softSpeed));
    }

    namespace detail
    {
        inline float Damping(float value) { return std::clamp(value,.05f,.95f); }

        inline float PeakFactor(float damping)
        {
            const float ratio=std::sqrt(1.f-damping*damping);
            return std::exp(-damping*std::atan2(ratio,damping)/ratio);
        }

        inline float FloatRate(float speed,const Stop& stop)
        {
            const float rate=std::max(.5f,stop.floatRate);
            if (stop.maxRebound<=0.f) return rate;
            return std::max(rate,PeakFactor(Damping(stop.damping))*speed/stop.maxRebound);
        }

        struct LaunchShape
        {
            float start,launch,push,carry,contactSpeed,pushed,carryTime;
        };

        inline LaunchShape Shape(const Open& open,float span)
        {
            float start=std::max(0.f,open.start);
            const float launch=std::max(1.f,open.launch);
            float push=std::max(0.f,open.push);
            if (push>0.f)
            {
                const float mean=(start+launch)*.5f;
                if (mean*push>.45f*span) push=.45f*span/std::max(1.e-3f,mean);
            }
            else start=launch;
            const float carry=open.carry>0.f?open.carry:Carry;
            const float contactSpeed=std::clamp(open.keep,0.f,1.f)*launch;
            const float pushed=(start+launch)*.5f*push;
            const float remaining=std::max(1.e-4f,span-pushed);
            return {start,launch,push,carry,contactSpeed,pushed,(carry+1.f)*remaining/(carry*launch+contactSpeed)};
        }

        inline float UnitStep(float time,float rate,float damping,float ratio)
        {
            if (time<=0.f) return 0.f;
            const float wd=rate*ratio;
            return 1.f-std::exp(-damping*rate*time)*(std::cos(wd*time)+damping/ratio*std::sin(wd*time));
        }

        inline float StepArea(float time,float rate,float damping,float ratio)
        {
            if (time<=0.f) return 0.f;
            const float wd=rate*ratio;
            return time-2.f*damping/rate+std::exp(-damping*rate*time)*
                (2.f*damping/rate*std::cos(wd*time)+(2.f*damping*damping-1.f)/wd*std::sin(wd*time));
        }
    }

    // Angle and velocity are positive away from the stop for Bounce, toward it for OpenAngle.
    inline Sample Bounce(float impact,float time,const Stop& stop=MapStop)
    {
        if (impact<=0.f) return {0.f,0.f,true};
        if (time<=0.f) return {};
        float speed=Restitution(stop,impact)*impact;
        if (speed<stop.restSpeed) return {0.f,0.f,true};
        const float damping=detail::Damping(stop.damping);
        const float ratio=std::sqrt(1.f-damping*damping);
        float rate=detail::FloatRate(speed,stop);
        for (int bounce=0;bounce<MaxBounces;++bounce)
        {
            const float wd=rate*ratio;
            const float length=Pi/wd;
            if (time<length)
            {
                const float decay=std::exp(-damping*rate*time);
                return {speed/wd*decay*std::sin(wd*time),
                    speed*decay*(std::cos(wd*time)-damping/ratio*std::sin(wd*time)),false};
            }
            time-=length;
            const float land=speed*std::exp(-damping*rate*length);
            speed=Restitution(stop,land)*land;
            if (speed<stop.restSpeed) break;
            rate=std::max(.5f,stop.floatRate);
        }
        return {0.f,0.f,true};
    }

    struct Contact
    {
        float time=0.f,speed=0.f;
    };

    inline Contact ContactTime(const Open& open)
    {
        const float span=open.stop-open.from;
        if (span<=1.e-4f) return {};
        const auto shape=detail::Shape(open,span);
        return {shape.push+shape.carryTime,shape.contactSpeed};
    }

    inline Sample OpenAngle(const Open& open,float time)
    {
        const float span=open.stop-open.from;
        if (span<=1.e-4f) return {std::max(open.from,open.stop),0.f,true};
        const auto s=detail::Shape(open,span);
        if (time<=0.f) return {open.from,s.start,false};
        if (time<s.push)
        {
            const float c=Pi/s.push;
            return {open.from+s.start*time+(s.launch-s.start)*.5f*(time-std::sin(c*time)/c),
                s.start+(s.launch-s.start)*.5f*(1.f-std::cos(c*time)),false};
        }
        const float tau=time-s.push;
        if (tau<s.carryTime)
        {
            const float q=tau/s.carryTime;
            const float qn=std::pow(q,s.carry);
            return {open.from+s.pushed+s.launch*tau-(s.launch-s.contactSpeed)*s.carryTime/(s.carry+1.f)*qn*q,
                s.launch-(s.launch-s.contactSpeed)*qn,false};
        }
        const auto back=Bounce(s.contactSpeed,tau-s.carryTime,open.stopping);
        return {open.stop-back.angle,-back.speed,back.atRest};
    }

    inline float LaunchFor(float from,float stop,float push,float keep,float seconds,float carry=Carry,float start=0.f)
    {
        const float span=std::max(1.e-3f,stop-from);
        keep=std::clamp(keep,0.f,1.f);
        carry=carry>0.f?carry:Carry;
        seconds=std::max(.05f,seconds);
        push=std::clamp(push,0.f,seconds*.5f);
        const float launch=(carry+1.f)*(span-std::max(0.f,start)*push*.5f)/
            ((carry+keep)*(seconds-push)+(carry+1.f)*push*.5f);
        return std::max(1.f,launch);
    }

    inline float RestLaunch(float from,float stop,float impulse,float push,float keep)
    {
        const Open open{from,stop,impulse,0.f,keep};
        return LaunchFor(from,stop,push,keep,ContactTime(open).time);
    }

    inline Open PlayerOpen(float from,float stop,float seconds,float push,bool fast)
    {
        const float span=stop-from;
        Open open{from,stop,span>1.e-3f?2.f*span/seconds:1.f,0.f,fast?BargeKeep:EaseKeep};
        if (push>0.f && span>1.e-3f)
        {
            open.push=push;
            open.launch=RestLaunch(from,stop,open.launch,push,open.keep);
        }
        return open;
    }

    inline Open RelayOpen(float from,float stop)
    {
        const float span=stop-from;
        if (span<=1.e-3f) return {from,stop,1.f,0.f,RelayKeep};
        return {from,stop,LaunchFor(from,stop,RelayPush,RelayKeep,RelayContact),RelayPush,RelayKeep};
    }

    inline Settle SettleOver(float seconds)
    {
        seconds=std::max(.05f,seconds);
        return {4.2f/seconds,.8f,.25f*seconds};
    }

    inline float ApproachSeconds(const Settle& settle)
    {
        const float rate=std::max(.5f,settle.rate);
        return std::max(0.f,settle.ramp)+6.9f/(detail::Damping(settle.damping)*rate);
    }

    inline float Approach(float from,float to,float time,const Settle& settle,bool& done)
    {
        done=false;
        if (time<=0.f) return from;
        if (time>=ApproachSeconds(settle))
        {
            done=true;
            return to;
        }
        const float rate=std::max(.5f,settle.rate);
        const float damping=detail::Damping(settle.damping);
        const float ratio=std::sqrt(1.f-damping*damping);
        const float share=settle.ramp<=1.e-4f?detail::UnitStep(time,rate,damping,ratio):
            (detail::StepArea(time,rate,damping,ratio)-detail::StepArea(time-settle.ramp,rate,damping,ratio))/settle.ramp;
        return from+(to-from)*share;
    }

    inline float EaseInOut(float unitTime)
    {
        const float u=std::clamp(unitTime,0.f,1.f);
        return u*u*u*(10.f+u*(6.f*u-15.f));
    }
}
