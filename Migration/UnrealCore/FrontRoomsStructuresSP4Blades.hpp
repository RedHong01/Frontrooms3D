#pragma once

#include "FrontRoomsStructuresSP4Stairs.hpp"

namespace frontrooms::structures::sp4
{
struct Blade
{
    int asset;
    V foot,a,b;
    float yaw,height;
};

inline constexpr std::array<const char*,3> BladeAssets{
    "Kit_PanelFreestanding_1350","Kit_PanelFreestanding_1650","Kit_PanelFreestanding_2160"
};

template<class Out>
void BuildBlades(Out&& out)
{
    constexpr std::array<float,3> Heights{1.35f,1.65f,2.16f};
    for (int x=0;x<4;++x)
        for (int z=0;z<8;++z)
        {
            const bool alongX=z%3!=2;
            if (alongX && x==z%4) continue;
            const float cx=18.92f+x*1.5f, cz=3.75f+z*1.5f;
            const V center{cx,0.f,cz};
            const V edge=(alongX?Right:V{0.f,0.f,1.f})*.76f;
            const int slot=(x+2*z)%3;
            out(Blade{slot,{cx,S2,cz},center-edge,center+edge,alongX?0.f:90.f,Heights[slot]});
        }
}

inline AxisBox BladeBody(Blade blade)
{
    const V lift=Up*(blade.foot.y+blade.height*.5f);
    return Between(blade.a+lift,blade.b+lift,.06f,blade.height);
}
}
