#pragma once

#include "FrontRoomsStructuresSP6Approach.hpp"

namespace frontrooms::migration::sp6_casbah
{
    using sp6_dome::Vec3;

    constexpr float WaterDatum=-.03f, BasinFloor=-1.2f;
    constexpr Vec3 OriginalFeet{-9.f,2.4f,15.f}, OriginalAim{-15.f,.6f,6.f};
    inline sp6_dome::Stop OriginalStop() { return sp6_dome::LookAt(9,OriginalFeet,OriginalAim); }

    using Waypoint=sp6_approach::Waypoint;
    constexpr std::array<Waypoint,16> DryPath{{
        sp6_approach::DryPath[0],
        sp6_approach::DryPath[1],
        {"Beach terrace ramp foot",{1.5f,.175f,6.95f}},
        sp6_approach::DryPath[3],
        {"Beach terrace original observation",sp6_approach::Stops[1].floor},
        {"Approach the west Beach arch",{1.25f,1.2f,15.75f}},
        {"Land on Casbah block A",{-1.5f,1.2f,15.75f}},
        {"Face the A-to-C stone flight",{-1.5f,1.2f,15.60f}},
        {"Walk across the raised landing to block C",{-7.f,2.4f,15.60f}},
        {"Casbah block C original observation",OriginalFeet},
        {"Face the C-to-D descending stair",{-10.8f,2.4f,13.2f}},
        {"Descend to block D",{-16.1f,.6f,13.2f}},
        {"Turn on block D",{-16.1f,.6f,11.2f}},
        {"Face the D-to-E stair",{-13.2f,.6f,10.8f}},
        {"Cross the source bridge",{-13.2f,1.2f,7.5f}},
        {"Land on block E",{-13.2f,1.2f,5.15f}}
    }};

    constexpr std::array<Waypoint,4> BlockBDryPath{{
        DryPath[6],
        {"Turn on block A",{-1.5f,1.2f,19.5f}},
        {"Descend to block B",{-5.55f,0.f,19.5f}},
        {"Clear the foot of the stair on lower block B",{-5.55f,0.f,20.5f}}
    }};

    constexpr int FirstLampOrdinal=62, DryLampSlots=14, TotalLampSlots=20;
}
