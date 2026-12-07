#pragma once

#include "FrontRoomsStructuresSP3Flight.hpp"

#include <array>

namespace frontrooms::migration::structures_sp3::split_l {

inline constexpr int RoomCeiling = 540, Platform = 120, Gallery = 270;
inline constexpr Box GallerySlab{{2400,250,600},{3600,270,900}};
inline constexpr Box WestLanding{{2400,250,570},{2525,270,600}};
inline constexpr Box LBase{{2408,0,300},{2525,120,570}};
inline constexpr Flight LFlight{{2466,120,300},{0,0,1},117.,15.,30.,10};

inline constexpr GuardSlope LGuard{{2530,120,300},{2530,255,570}};
inline constexpr std::array<GuardSlope, 2> PlatformGuards{{
    {{3095,0,510},{3095,105,300}},
    {{3225,0,510},{3225,105,300}},
}};
inline constexpr std::array<GuardSlope, 2> GalleryGlass{{
    {{2525,270,608},{3360,270,608}},
    {{3450,270,608},{3592,270,608}},
}};

struct Light {
    Point mount;
    float gain, range;
};

inline constexpr std::array<Light, 16> Lights()
{
    std::array<Light,16> lights{};
    int index=0;
    for (int x=8; x<=11; ++x) {
        for (int z=0; z<=2; ++z) lights[index++]={{300.*x+150.,RoomCeiling,300.*z+180.},1.6f,1200.f};
        lights[index++]={{300.*x+150.,Gallery-20.,780.},1.f,1000.f};
    }
    return lights;
}

} // namespace frontrooms::migration::structures_sp3::split_l
