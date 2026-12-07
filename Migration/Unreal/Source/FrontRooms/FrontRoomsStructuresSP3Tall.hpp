#pragma once

#include "FrontRoomsStructuresSP3Flight.hpp"
#include <array>

namespace frontrooms::migration::structures_sp3::tall {

inline constexpr Box Room{{3900,0,600},{4800,1460,1800}};
inline constexpr double SlotAt = 3900., SlotFrom = 990., SlotTo = 1150., SlotSill = 0., SlotHead = 220.;

constexpr bool Contains(Point local)
{
    return local.x > Room.min.x && local.x < Room.max.x && local.z > Room.min.z && local.z < Room.max.z;
}

struct Light {
    Point mount;
    Point direction;
    float intensity, range, outer, inner;
    float red, green, blue;
    bool troffer, view, outsideShadowOrder, noShadow;
};

inline constexpr std::array<Light,14> Lights()
{
    std::array<Light,14> output{};
    int index=0;
    for (int x=13; x<=15; ++x)
        for (int z=2; z<=5; ++z)
            output[index++]={{300.*x+150.,1460,300.*z+180.},{0,-1,0},
                20.f,2200.f,120.f,80.f,1.f,.96f,.88f,true,true,false,false};
    for (double z : {1050.,1350.})
        output[index++]={{4350,1060,z},{0,1,0},2.2f,600.f,150.f,110.f,1.f,.93f,.80f,false,true,true,true};
    return output;
}

inline constexpr Point Emitter(const Light& light)
{
    return light.mount+light.direction*(light.troffer?6.:5.);
}

struct Dressing {
    const char* kit;
    Point origin;
    int yaw;
    bool collides;
};

inline constexpr std::array<Dressing,2> Furniture{{
    {"Kit_WaterCooler",{4690,0,1690},225,true},
    {"Kit_TaskChair",{4460,0,1580},200,true},
}};

} // namespace frontrooms::migration::structures_sp3::tall
