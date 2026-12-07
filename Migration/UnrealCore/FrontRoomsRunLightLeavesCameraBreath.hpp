#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::run_recede::light_leaves
{
    // Row 24: FrontRoomsStructuresRunEndLightLeaves.Bend + BendFov.
    class CameraBreath
    {
    public:
        static constexpr float Inhale=1.2f, Exhale=.9f, ResetFold=.8f, CalmFold=.3f;
        static constexpr float MaxVertical=10.f, VisibleWeight=1.e-4f;

        void Reset() { *this={}; }

        void Tell(float at,float land)
        {
            tell_=at;
            land_=land;
        }

        void Update(float now,bool resetting,bool calm)
        {
            if (tell_<0.f) return;
            if (resetting && resetAt_<0.f) resetAt_=now;
            if (calm && calmAt_<0.f) calmAt_=now;

            const float inhale=Smooth((now-tell_)/Inhale);
            const float exhale=land_>=0.f && now>=land_ ? 1.f-Smooth((now-land_)/Exhale) : 1.f;
            const float reset=resetAt_>=0.f ? 1.f-Smooth((now-resetAt_)/ResetFold) : 1.f;
            const float comfort=calmAt_>=0.f ? 1.f-Smooth((now-calmAt_)/CalmFold) : 1.f;
            weight_=inhale*exhale*reset*comfort;
        }

        float Widening(float cameraMotion) const
        {
            const float applied=weight_*std::clamp(cameraMotion,0.f,1.f);
            return applied>VisibleWeight ? MaxVertical*applied : 0.f;
        }

    private:
        static float Smooth(float x)
        {
            x=std::clamp(x,0.f,1.f);
            return x*x*(3.f-2.f*x);
        }

        float tell_=-1.f,land_=-1.f,resetAt_=-1.f,calmAt_=-1.f,weight_=0.f;
    };

    // UE stores a horizontal angle referenced to the camera's authored aspect,
    // even when MaintainYFOV gives the actual viewport a constant vertical angle.
    inline float AddVerticalFov(float horizontal,float aspect,float add)
    {
        if (add==0.f) return horizontal;
        constexpr double HalfRadians=3.14159265358979323846/360.;
        const double halfVertical=std::atan(std::tan(horizontal*HalfRadians)/aspect);
        return static_cast<float>(std::atan(std::tan(halfVertical+add*HalfRadians)*aspect)/HalfRadians);
    }
}
