#pragma once

#include "FrontRoomsStructuresWellCore.hpp"

#include <algorithm>

namespace frontrooms::migration::structures_well::view
{
    constexpr Point Site{-768.f,0.f,-768.f};
    constexpr float Eye=1.62f, Clearance=.02f, VerticalFov=76.f, Near=.06f, Far=80.f;
    constexpr float F1=9.f,F2=12.9f,F3=16.8f,Gallery=4.5f,Lid0=8.7f,F3Ceil=19.7f;
    constexpr float ToDegrees=180.f/3.14159265358979323846f;

    struct Stop
    {
        const char* label;
        Point floor, look;
        float limit=30.f;
    };

    inline constexpr std::array<Stop,10> Stops{{
        {"F3 · Level 0 玻璃栏板后（到达点）",{10.5f,F3,8.f},{10.5f,F3+1.62f,21.f}},
        {"F3 · 玻璃栏板前，往下看",{9.75f,F3,8.55f},{9.75f,0.f,16.f},70.f},
        {"F2 · 办公层西边栏杆（对面是 Relay 替身）",{4.6f,F2,10.5f},{16.2f,F1+1.6f,10.5f}},
        {"F2 · 桥上",{7.5f,F2,13.5f},{15.f,F2+1.2f,13.5f}},
        {"F1 · Run! 设备层东边",{19.5f,F1,13.5f},{10.5f,F1+.3f,9.2f}},
        {"F0 · 画廊 +4.5",{15.6f,Gallery,13.5f},{8.f,0.f,13.5f},70.f},
        {"F0 · 大圆楼梯顶",{19.2f,Gallery,8.3f},{22.6f,2.f,4.5f},45.f},
        {"F0 · 大圆楼梯底，抬头看天窗",{18.6f,0.f,.9f},{19.5f,Lid0,4.5f},70.f},
        {"F0 · 池边，抬头看井",{10.5f,0.f,19.6f},{10.5f,F3Ceil,12.f},70.f},
        {"F1 · 楼梯核（Relay 的路），往上看",{21.8f,F1,10.4f},{21.8f,F1+2.4f,16.5f},45.f}
    }};

    struct Placement { Point feet; float sourceYaw, sourcePitch; };
    inline Placement Place(const Stop& S)
    {
        const Point Floor{Site.east+S.floor.east,Site.up+S.floor.up,Site.north+S.floor.north};
        const Point Aim{Site.east+S.look.east,Site.up+S.look.up,Site.north+S.look.north};
        const float E=Aim.east-Floor.east, N=Aim.north-Floor.north, U=Aim.up-(Floor.up+Eye);
        const float Flat2=E*E+N*N;
        const float Flat=std::sqrt(Flat2);
        const float Yaw=Flat2>1.e-6f?std::atan2(E,N)*ToDegrees:0.f;
        const float Pitch=Flat>1.e-3f?std::clamp(-std::atan2(U,Flat)*ToDegrees,-S.limit,S.limit):0.f;
        return {{Floor.east,Floor.up+Clearance,Floor.north},Yaw,Pitch};
    }

    enum class Preset : std::uint8_t { Pool, Service, Office, Level0 };
    inline constexpr Preset PresetFor(float WorldUp)
    {
        if(WorldUp>F3-.3f) return Preset::Level0;
        if(WorldUp>F2-.3f) return Preset::Office;
        if(WorldUp>F1-.3f) return Preset::Service;
        return Preset::Pool;
    }

    inline constexpr int Wrap(int StopIndex)
    {
        constexpr int Limit=static_cast<int>(Stops.size());
        return ((StopIndex%Limit)+Limit)%Limit;
    }
}
