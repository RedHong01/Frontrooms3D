#pragma once

#include "FrontRoomsStructuresSP6PoolFixtures.hpp"

namespace frontrooms::migration::sp6_casbah
{
    // Original production NEW pool rig requests. The six later underwater slots are deliberately unmounted.
    inline constexpr std::array<sp6_pool_fixtures::Wall,7> Walls{{
        {62,{-18.0f,3.4f,9.0f},{1.0f,0.0f,0.0f},{},6.0f,11.0f,110.f,70.f},
        {63,{-18.0f,3.4f,16.0f},{1.0f,0.0f,0.0f},{},6.0f,11.0f,110.f,70.f},
        {64,{-9.0f,3.4f,3.0f},{0.0f,0.0f,1.0f},{},6.0f,11.0f,110.f,70.f},
        {65,{-15.0f,3.4f,3.0f},{0.0f,0.0f,1.0f},{},6.0f,11.0f,110.f,70.f},
        {66,{-3.0f,3.4f,3.0f},{0.0f,0.0f,1.0f},{},6.0f,11.0f,110.f,70.f},
        {67,{-15.0f,3.4f,21.0f},{0.0f,0.0f,-1.0f},{},6.0f,11.0f,110.f,70.f},
        {68,{-9.0f,3.4f,21.0f},{0.0f,0.0f,-1.0f},{},6.0f,11.0f,110.f,70.f}
    }};
    inline constexpr std::array<sp6_pool_fixtures::Fill,7> Fills{{
        {69,{-15.0f,5.33f,18.0f},2.2f,11.0f},
        {70,{-4.5f,5.33f,6.0f},2.2f,11.0f},
        {71,{-9.0f,5.33f,9.0f},2.2f,11.0f},
        {72,{-15.0f,5.33f,6.0f},2.2f,11.0f},
        {73,{-15.0f,5.33f,12.0f},2.2f,11.0f},
        {74,{-9.0f,5.33f,15.0f},2.2f,11.0f},
        {75,{-3.0f,5.33f,15.0f},2.2f,11.0f}
    }};
}
