#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::run_study
{
    struct StopPoint { float across,up,along; };
    struct StopTarget { StopPoint floor,lookAt; };
    struct StopFacing { float yaw,pitch; };

    inline constexpr int StopCount=7;
    constexpr int ShiftStop(int current,int by) { return (current+by+StopCount)%StopCount; }

    constexpr StopTarget StudyStop(int index,float reviewLine)
    {
        // The hall stop remains available behind a closed blind. Only the
        // review stop moves on ResetRoom/Finished. The last was built at 27m.
        constexpr float builtRest=27.f;
        return std::array<StopTarget,StopCount>{{
            {{0.f,0.f,-2.f},{0.f,1.62f,27.f}},
            {{0.f,0.f,6.9f},{0.f,1.62f,27.f}},
            {{.5f,0.f,reviewLine-2.5f},{-.6f,1.4f,6.f}},
            {{3.f,0.f,47.5f},{0.f,1.3f,42.f}},
            {{0.f,0.f,-5.f},{0.f,1.4f,0.f}},
            {{0.f,0.f,3.6f},{0.f,2.9f,4.8f}},
            {{0.f,0.f,builtRest-4.f},{0.f,2.2f,builtRest}}
        }}[index];
    }

    inline StopFacing FaceStop(StopTarget stop)
    {
        constexpr float degrees=57.29577951308232f;
        const float across=stop.lookAt.across-stop.floor.across, along=stop.lookAt.along-stop.floor.along;
        const float up=stop.lookAt.up-(stop.floor.up+1.62f);
        const float flatSquared=across*across+along*along;
        if (flatSquared<=1.e-6f) return {};
        return {std::atan2(across,along)*degrees,
            std::clamp(std::atan2(up,std::sqrt(flatSquared))*degrees,-30.f,30.f)};
    }
}
