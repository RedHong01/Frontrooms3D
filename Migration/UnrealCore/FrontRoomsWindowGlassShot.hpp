#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::glass_shot
{
    constexpr float StandCm = 55.f;
    constexpr float MaxStepCm = 65.f;
    constexpr float MaxSideCm = 25.f;
    constexpr float StepTime = .20f;
    constexpr float MaxStepTime = .35f;
    constexpr float StepSpeedCm = 600.f;
    constexpr float PoseIn = .25f;
    constexpr float LookCone = 5.f;
    constexpr float ShatterTime = 1.f;
    constexpr float HardLockEnd = 1.10f;
    constexpr float MoveSoftEnd = 1.30f;
    constexpr float LookSoftEnd = 1.40f;
    constexpr float ReleaseEnd = 1.65f;

    inline float Smooth(float value)
    {
        const float t=std::clamp(value,0.f,1.f);
        return t*t*(3.f-2.f*t);
    }

    inline float Blend(float from,float to,float t) { return from+(to-from)*t; }

    struct StandTravel
    {
        float forward;
        float across;
    };

    inline StandTravel Stand(float projectedForwardCm,float projectedAcrossCm)
    {
        return {std::clamp(projectedForwardCm-StandCm,0.f,MaxStepCm),
            std::clamp(projectedAcrossCm,-MaxSideCm,MaxSideCm)};
    }

    struct Pose
    {
        float forward;
        float drop;
        float yaw;
        float roll;
        float pitch;
    };

    struct Key
    {
        float time;
        Pose value;
    };

    // FrontRoomsGlassShot.Keys and FrontRoomsShotTimings.GlassBreak, Unity metres and degrees.
    inline constexpr std::array<Key,14> Keys{{
        {0.f,{0.f,0.f,0.f,0.f,0.f}},
        {.20f,{.03f,.06f,6.f,2.f,0.f}},
        {.29f,{0.f,.06f,8.f,3.f,-1.f}},
        {.35f,{.08f,.06f,3.f,1.f,0.f}},
        {.49f,{.03f,.06f,6.f,2.f,0.f}},
        {.64f,{-.01f,.06f,9.f,3.5f,-1.5f}},
        {.70f,{.10f,.06f,4.f,1.f,0.f}},
        {.84f,{.03f,.08f,6.f,2.f,0.f}},
        {.94f,{-.02f,.08f,10.f,4.f,-2.f}},
        {1.f,{.12f,.08f,3.f,.5f,0.f}},
        {1.f+.05f,{.16f,.08f,3.f,.5f,0.f}},
        {1.17f,{.06f,.08f,12.f,1.f,5.f}},
        {1.40f,{0.f,.04f,0.f,0.f,6.f}},
        {1.65f,{0.f,0.f,0.f,0.f,0.f}},
    }};

    inline Pose At(float time)
    {
        if (time<=0.f) return {};
        for (std::size_t i=1;i<Keys.size();++i)
        {
            const auto& lo=Keys[i-1];
            const auto& hi=Keys[i];
            if (time>hi.time) continue;
            const float t=Smooth((time-lo.time)/(hi.time-lo.time));
            return {Blend(lo.value.forward,hi.value.forward,t),Blend(lo.value.drop,hi.value.drop,t),
                Blend(lo.value.yaw,hi.value.yaw,t),Blend(lo.value.roll,hi.value.roll,t),Blend(lo.value.pitch,hi.value.pitch,t)};
        }
        return {};
    }

    inline float FovAt(float time)
    {
        const float fov=time>=LookSoftEnd ? -5.f*(1.f-Smooth((time-LookSoftEnd)/(ReleaseEnd-LookSoftEnd))) : -5.f*Smooth(time/.4f);
        float punch=0.f;
        if (time>=ShatterTime && time<1.17f) punch=-3.f*std::clamp((time-ShatterTime)/.05f,0.f,1.f);
        else if (time>=1.17f && time<LookSoftEnd) punch=-3.f*(1.f-Smooth((time-1.17f)/(LookSoftEnd-1.17f)));
        return fov+punch;
    }

    inline float LookAtWeight(float time)
    {
        return time<LookSoftEnd ? Smooth(time/PoseIn) : 1.f-Smooth((time-LookSoftEnd)/(ReleaseEnd-LookSoftEnd));
    }

    class Shot
    {
    public:
        void Begin(float progress)
        {
            time_=std::clamp(progress,0.f,ShatterTime);
            age_=demote_=softLook_=0.f;
            active_=true;
            shattered_=threatened_=false;
            stages_=std::min(2,StageAt(time_));
            recoil_.fill(-1.f);
        }

        void Tick(float dt,bool threat,bool moveIntent,float lookDegrees)
        {
            for (auto& timer:recoil_) if (timer>=0.f) timer+=dt;
            if (!active_)
            {
                weight_=std::max(0.f,weight_-dt/fade_);
                return;
            }
            weight_=std::min(1.f,weight_+dt/PoseIn);
            age_+=dt;
            threatened_|=threat;
            if (shattered_ && threatened_) { End(.12f); return; }
            if (threatened_) demote_=std::min(1.f,demote_+dt/.12f);
            if (!shattered_) return;
            time_+=dt;
            if (time_>=HardLockEnd)
            {
                if (moveIntent && time_<MoveSoftEnd) { End(.15f); return; }
                if (time_<LookSoftEnd)
                {
                    softLook_+=std::abs(lookDegrees);
                    if (softLook_>3.f) { End(.15f); return; }
                }
            }
            if (time_>=ReleaseEnd) End(.05f);
        }

        void Hold(float progress)
        {
            if (!active_ || shattered_) return;
            time_=std::clamp(progress,time_,ShatterTime);
            LandBeats();
        }

        void Shatter()
        {
            if (!active_) return;
            time_=ShatterTime;
            shattered_=true;
            LandBeats();
            if (threatened_) End(.12f);
        }

        void Release()
        {
            if (active_ && !shattered_) End(.20f);
        }

        void Climb()
        {
            if (active_ || weight_>0.f) End(.10f);
        }

        bool IsActive() const { return active_; }
        bool IsPresenting() const { return active_ || weight_>0.f; }
        bool IsShattered() const { return active_ && shattered_; }
        bool MoveLocked(float motion) const { return active_ && (!shattered_ || (time_<MoveSoftEnd && motion>0.f)); }
        bool LookLocked(float motion) const { return active_ && shattered_ && time_<HardLockEnd && motion>0.f; }
        float Clock() const { return time_; }
        float Age() const { return age_; }
        float Weight() const { return weight_; }
        float Demote() const { return demote_; }

        Pose Sample() const
        {
            const float keep=1.f-demote_;
            const auto p=At(time_);
            float forward=Blend(.025f*Smooth(time_/PoseIn),p.forward,keep);
            constexpr float Recoil[]{.025f,.03f,0.f};
            for (std::size_t i=0;i<recoil_.size();++i)
            {
                if (recoil_[i]<0.f) continue;
                const float x=40.f*recoil_[i];
                forward-=Recoil[i]*x*std::exp(1.f-x)*keep;
            }
            return {forward,p.drop*keep,p.yaw*keep,p.roll*keep,p.pitch*keep};
        }

        float Fov() const { return Blend(FovAt(time_),-1.5f*Smooth(time_/.4f),demote_); }

    private:
        static int StageAt(float progress)
        {
            return progress+.0001f>=1.f ? 3 : progress+.0001f>=.70f ? 2 : progress+.0001f>=.35f ? 1 : 0;
        }

        void End(float fade)
        {
            active_=false;
            fade_=fade;
        }

        void LandBeats()
        {
            const int stage=StageAt(time_);
            for (;stages_<stage;++stages_) if (demote_<=.5f) recoil_[stages_]=0.f;
        }

        std::array<float,3> recoil_{{-1.f,-1.f,-1.f}};
        float time_=0.f;
        float age_=0.f;
        float demote_=0.f;
        float softLook_=0.f;
        float weight_=0.f;
        float fade_=.20f;
        int stages_=0;
        bool active_=false;
        bool shattered_=false;
        bool threatened_=false;
    };
}
