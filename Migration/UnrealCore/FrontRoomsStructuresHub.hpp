#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace frontrooms::migration::structures_hub
{
    struct Point { float x,y,z; }; // Unity local metres: X right, Y up, Z into the hall.

    constexpr float Width=24.f, Depth=15.f, Ceiling=2.9f, Wall=.16f, FloorSlab=.2f, CeilingSlab=.16f;
    constexpr float Grid=3.f, NorthOffset=.3f, EmitterDrop=.06f;
    constexpr float PadRadius=.45f, PadReach=2.4f, PadAbove=.6f;
    constexpr int Columns=8, Rows=5;
    inline constexpr Point Spawn{0,0,1.5f}, Site{0,0,-768.f};

    enum class Finish { Carpet, Ceiling, Wallpaper };
    struct Slab { Point center,size; Finish finish; };
    inline constexpr std::array<Slab,6> Shell={{
        {{0,-FloorSlab*.5f,Depth*.5f},{Width+Wall,FloorSlab,Depth+Wall},Finish::Carpet},
        {{0,Ceiling+CeilingSlab*.5f,Depth*.5f},{Width+Wall,CeilingSlab,Depth+Wall},Finish::Ceiling},
        {{-Width*.5f,Ceiling*.5f,Depth*.5f},{Wall,Ceiling,Depth+Wall},Finish::Wallpaper},
        {{Width*.5f,Ceiling*.5f,Depth*.5f},{Wall,Ceiling,Depth+Wall},Finish::Wallpaper},
        {{0,Ceiling*.5f,0},{Width+Wall,Ceiling,Wall},Finish::Wallpaper},
        {{0,Ceiling*.5f,Depth},{Width+Wall,Ceiling,Wall},Finish::Wallpaper}
    }};

    constexpr Point LampMount(int ord)
    {
        return {-Width*.5f+(ord%Columns+.5f)*Grid,Ceiling,(ord/Columns+.5f)*Grid+NorthOffset};
    }

    struct Pad { int key; Point at,sign; };

    inline Pad PadAt(int key)
    {
        constexpr float Radians=.017453292519943295f;
        const float a=(-45.f+90.f*(key-1)/8.f)*Radians;
        const float x=std::sin(a),z=std::cos(a);
        const Point at{x*7.f,0.f,Spawn.z+z*7.f};
        return {key,at,{at.x+x*.9f,1.5f,at.z+z*.9f}};
    }

    inline int PadUnder(Point feet)
    {
        if(std::abs(feet.y)>PadAbove)return 0;
        for(int key=1;key<=9;++key)
        {
            const auto a=PadAt(key).at;
            const float x=feet.x-a.x,z=feet.z-a.z;
            if(x*x+z*z<=PadRadius*PadRadius)return key;
        }
        return 0;
    }
}
