#pragma once

#include "FrontRoomsRunLightLeaves.hpp"

#include <limits>

namespace frontrooms::migration::run_recede::light_leaves
{
    // Row 25's physical projection. The lens volume's reopening affects when
    // the original camera unregisters, even with no post-process volume here.
    class CameraWarp
    {
    public:
        static constexpr float MaxVertical=25.f, Near=4.f, VisibleWeight=1.e-4f;
        static constexpr float ResetFold=.8f, CalmFold=.3f;

        struct Frame
        {
            float now,alarmClock,doorDistance,cameraMotion;
            bool resetting,calm;
        };

        void Reset() { *this={}; }

        void Arm()
        {
            Reset();
            active_=true;
        }

        void Tell(float at,float travelSeconds)
        {
            if (!active_) return;
            tell_=at;
            travelEnd_=at+TellTime+travelSeconds;
            from_=-1.f;
        }

        void Runway(float first,float end)
        {
            runwayFirst_=first;
            runwayEnd_=end;
        }

        void Update(Frame frame)
        {
            if (!active_) return;

            if (frame.resetting && !resetSeen_)
            {
                resetSeen_=true;
                if (tell_>=0.f) resetAt_=frame.now;
                if (openingAt_<0.f || frame.now<openingAt_)
                {
                    openingAt_=frame.now;
                    openingTime_=ResetFold;
                }
            }
            else if (openingAt_<0.f && std::isfinite(runwayFirst_) && std::isfinite(runwayEnd_))
            {
                openingAt_=frame.now+std::max(0.f,runwayFirst_-frame.alarmClock);
                openingTime_=std::max(ResetFold,runwayEnd_-runwayFirst_);
            }

            if (tell_>=0.f)
            {
                const float glide=std::max(.05f,travelEnd_-tell_-TellTime);
                weight_=Smooth((frame.now-tell_-TellTime)/glide);
                if (frame.now>=travelEnd_)
                {
                    const float distance=std::max(0.f,frame.doorDistance);
                    if (from_<0.f) from_=std::max(Near+.5f,distance);
                    weight_=Smooth((distance-Near)/(from_-Near));
                }
                if (resetAt_>=0.f) weight_*=1.f-Smooth((frame.now-resetAt_)/ResetFold);
                if (frame.calm && calmAt_<0.f) calmAt_=frame.now;
                if (calmAt_>=0.f) weight_*=1.f-Smooth((frame.now-calmAt_)/CalmFold);
            }

            if (openingAt_>=0.f && frame.now-openingAt_>=openingTime_ && Widening(frame.cameraMotion)==0.f)
                Reset();
        }

        float Widening(float cameraMotion) const
        {
            const float applied=weight_*Unit(cameraMotion);
            return applied>VisibleWeight ? MaxVertical*applied : 0.f;
        }

    private:
        float tell_=-1.f,travelEnd_=-1.f,from_=-1.f,weight_=0.f;
        float resetAt_=-1.f,calmAt_=-1.f,openingAt_=-1.f,openingTime_=ResetFold;
        float runwayFirst_=std::numeric_limits<float>::infinity(),runwayEnd_=std::numeric_limits<float>::infinity();
        bool active_=false,resetSeen_=false;
    };
}
