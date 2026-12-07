#pragma once

#include "FrontRoomsRunDressing.hpp"
#include <optional>
#include <string_view>

namespace frontrooms::migration::run_service_props
{
    using run_rooms::AlarmPoint;
    using run_rooms::PlainAlarmLayout;
    using run_rooms::PlainDressing;
    using run_rooms::SideDoor;

    enum class Kit { PullStation, Bell, ChairDolly, JanitorCart, HandTruck, TimeClock, MopRack, Notice };
    inline constexpr std::string_view Names[] = {
        "Kit_PullStation","Kit_FireBell","Kit_ChairDolly8","Kit_JanitorCart","Kit_HandTruck_Cartons",
        "Kit_TimeClockStation_OneIn","Kit_MopRack_OneOut","Kit_SafetyPlate_10x7"
    };

    struct Box { AlarmPoint centre; AlarmPoint size; };

    struct Part
    {
        Kit kit;
        AlarmPoint position;
        AlarmPoint forward;
        bool shadows;
        std::optional<Box> collision;
    };

    // Ordinary FrontRoomsRunRigBinder maps. The title deliberately has a different host layout and recess policy.
    inline std::vector<Part> Plan(PlainAlarmLayout layout, const PlainDressing& dressing, int entranceHinge,
        bool p20, bool handheld)
    {
        constexpr auto face = run_rooms::dress_detail::Face;
        constexpr float margin = .15f, doorHalfGap = .545f, unitHalf = .173f, proud = .003f;
        const float length = layout.Length();
        const float wallHalf = run_rooms::dress_detail::WallHalf;
        const int units = layout.HeadCount()/2;
        std::vector<Part> parts{
            {Kit::PullStation,{face,1.2f-.09f,1.f},{-1.f,0.f,0.f},false,std::nullopt},
            {Kit::Bell,{face,2.3f,1.f},{-1.f,0.f,0.f},false,std::nullopt}
        };

        struct PoolProp { Kit kit; float x, z, front; Box box; };
        constexpr PoolProp pool[] = {
            {Kit::ChairDolly,1.f,.4f,1.f,{{0.f,.4575f,0.f},{.92f,.915f,.52f}}},
            {Kit::JanitorCart,-.63f,0.f,1.f,{{0.f,.485f,0.f},{1.16f,.97f,.56f}}},
            {Kit::HandTruck,1.05f,.2f,-1.f,{{0.f,.6f,-.1f},{.52f,1.2f,.48f}}}
        };
        for (int i = 0; i+1 < units; ++i)
        {
            const auto& item = pool[i%std::size(pool)];
            const int side = i%2 == 0 ? 1 : -1;
            const float mirror = item.x*side < 0.f ? -1.f : 1.f;
            const float z = (layout.UnitZ(i*2) + layout.UnitZ((i+1)*2))*.5f + item.z;
            parts.push_back({item.kit,{item.x*mirror,0.f,z},{item.front*mirror,0.f,0.f},true,item.box});
        }

        const auto clear = [&](int side, float z, float half)
        {
            if (z-half < wallHalf+margin || z+half > length-wallHalf-margin) return false;
            for (const auto& door : dressing.doors)
                if (door.side == side && std::abs(door.travel-z) < half+doorHalfGap+margin) return false;
            if (side > 0 && std::abs(1.f-z) < half+.0762f+margin) return false;
            if (side < 0)
            {
                for (float cabinet = 10.2f;; cabinet += 21.f)
                {
                    if (std::abs(cabinet-z) < half+.12f+margin) return false;
                    if (cabinet+22.86f >= length) break;
                }
            }
            for (int u = 0; u < units; ++u)
                if ((u%2 == 0 ? 1 : -1) == side && std::abs(layout.UnitZ(u*2)-z) < half+unitHalf+margin) return false;
            return true;
        };

        if (p20)
        {
            constexpr Box clockBox{{0.f,1.34502482f,.106f},{.8f,.77004969f,.212f}};
            constexpr Box rackBox{{.012500003f,1.13937223f,.14354464f},{.939f,1.84525549f,.28708929f}};
            for (int i = 0; i < 4; ++i)
            {
                const float z = 2.1f+.3f*i;
                if (clear(-1,z,.4f))
                {
                    parts.push_back({Kit::TimeClock,{-face+proud,0.f,z},{1.f,0.f,0.f},!handheld,clockBox});
                    break;
                }
            }
            for (const auto& door : dressing.doors)
            {
                if (door.plate != SideDoor::Plate::NotExit) continue;
                for (const int direction : {door.side,-door.side})
                {
                    constexpr float half = .482f;
                    const float z = door.travel+direction*(doorHalfGap+.35f+half);
                    if (!clear(door.side,z,half)) continue;
                    parts.push_back({Kit::MopRack,{door.side*(face-proud),0.f,z},
                        {static_cast<float>(-door.side),0.f,0.f},!handheld,rackBox});
                    break;
                }
                break;
            }
        }

        const float half = entranceHinge == 0 ? run_rooms::dress_detail::ArchHalf : run_rooms::dress_detail::DoorHalf;
        const float side = entranceHinge < 0 ? -1.f : 1.f;
        parts.push_back({Kit::Notice,{side*std::min(half+.4f,face-.15f),1.5f,-wallHalf},
            {0.f,0.f,-1.f},false,std::nullopt});
        return parts;
    }
}
