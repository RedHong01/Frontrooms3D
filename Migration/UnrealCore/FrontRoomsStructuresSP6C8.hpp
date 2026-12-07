#pragma once

#include "FrontRoomsStructuresSP6Dome.hpp"

namespace frontrooms::migration::sp6_c8
{
    using sp6_dome::Vec3;
    inline constexpr Vec3 OriginalFeet{7.4f,0.f,.4f}, OriginalLook{13.f,-.6f,0.f};
    inline constexpr float WaterDatum=-.6f; // Bounds the dry route; no water actor or water query.
    inline sp6_dome::Stop OriginalStop() { return sp6_dome::LookAt(10,OriginalFeet,OriginalLook); }

    // Local diagnostic footsteps, on the dry corridor and access deck. The original source stop is the last one.
    inline constexpr std::array<Vec3,5> DryPath{{
        {4.5f,0.f,1.5f}, {4.5f,0.f,-1.26f}, {6.55f,0.f,-1.26f},
        {6.55f,0.f,-.54f}, OriginalFeet
    }};
    inline constexpr std::array<Vec3,3> OpenPanels{{
        {7.5f,0.f,-1.5f},{9.3f,0.f,.9f},{9.9f,0.f,-2.1f}
    }};
}
