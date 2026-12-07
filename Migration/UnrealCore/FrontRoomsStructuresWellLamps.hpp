#pragma once

#include "FrontRoomsStructuresWellCore.hpp"

#include <array>

namespace frontrooms::migration::structures_well
{
    // Original Structures Keys() and StructuresLook.Dip(). The district owns its cutoff across a variant rebuild.
    class PoolLampLine
    {
    public:
        bool Home(float now, bool today, bool shift)
        {
            if (today || shift) return false;
            dipUntil = now + 1.2f;
            return true;
        }

        float Mains(float now, bool today) const { return !today && now < dipUntil ? .6f : 1.f; }

    private:
        float dipUntil = -1.f;
    };

    enum class LampKind : std::uint8_t
    {
        WallBox, DownFill, Basin, Wrap, CoreFlight, CoreLanding, CoreFarLanding
    };

    struct LampMount
    {
        LampKind kind;
        Point position;
        Point direction;
        float unityIntensity, range;
        float outer = 0.f, inner = 0.f;
        Point sourceColor{}, lensSize{}, lensEmission{};
        bool alongEast = false;
    };

    template<class Emit>
    void EmitWellMainLamps(Emit&& Out)
    {
        constexpr Point East{1.f,0.f,0.f}, West{-1.f,0.f,0.f};
        constexpr Point North{0.f,0.f,1.f}, South{0.f,0.f,-1.f};
        constexpr float PoolLid=8.7f, ServiceLid=11.9f, Gallery=4.5f;

        for (float z : {4.5f,10.5f,16.5f}) Out(LampMount{LampKind::WallBox,{0.f,5.4f,z},East,10.f,14.f});
        for (float x : {4.5f,10.5f,16.5f,22.5f}) Out(LampMount{LampKind::WallBox,{x,5.4f,21.f},South,10.f,14.f});
        for (float x : {4.5f,10.5f}) Out(LampMount{LampKind::WallBox,{x,5.4f,0.f},North,10.f,14.f});
        for (float x : {7.5f,13.5f}) Out(LampMount{LampKind::WallBox,{x,5.4f,8.7f},South,10.f,14.f});
        Out(LampMount{LampKind::WallBox,{20.9f,6.8f,13.5f},West,5.f,9.f});

        constexpr std::array<std::array<float,2>,7> Fills{{
            {3.f,4.5f},{3.f,16.5f},{10.5f,4.5f},{10.5f,19.5f},{18.f,13.5f},{18.f,19.5f},{17.2f,8.3f}
        }};
        for (auto d : Fills) Out(LampMount{LampKind::DownFill,{d[0],PoolLid-.07f,d[1]},{},2.2f,11.f});

        const auto Basin=[&](float x,float z,Point Direction)
        {
            Out(LampMount{LampKind::Basin,{x,-.45f,z},Direction,3.5f,9.f});
        };
        Basin(6.02f,12.f,East);
        Basin(6.02f,15.f,East);
        Basin(14.98f,12.f,West);
        Basin(14.98f,15.f,West);
        Basin(8.5f,17.98f,South);
        Basin(11.f,17.98f,South);
        Basin(7.5f,9.02f,North);
        Basin(13.5f,9.02f,North);
        for (float z : {11.5f,15.5f}) Out(LampMount{LampKind::DownFill,{18.f,Gallery-.37f,z},{},1.8f,7.f});

        const auto Wrap=[&](float x,float z,bool AlongEast)
        {
            LampMount V{LampKind::Wrap,{x,ServiceLid-.05f,z},{},5.5f,10.f,172.f,124.f};
            V.alongEast=AlongEast;
            Out(V);
        };
        for (float x : {1.5f,7.5f,13.5f,19.5f}) Wrap(x,19.5f,true);
        Wrap(16.5f,10.5f,false);
        Wrap(16.5f,16.5f,false);
        Wrap(4.5f,7.5f,false);
        Wrap(10.5f,7.5f,true);
        Wrap(4.5f,13.5f,false);
    }

    template<class Emit>
    void EmitWellCoreLamps(Emit&& Out)
    {
        constexpr std::array<Point,5> Tint{{
            {.90f,.97f,1.f},{.90f,.97f,1.f},{.93f,.97f,1.f},{.96f,.97f,1.f},{1.f,.93f,.80f}
        }};
        constexpr std::array<float,4> Halves{2.25f,2.25f,1.95f,1.95f};
        for (std::size_t k=0; k<Halves.size(); ++k)
        {
            const float Run=Halves[k] / .15f * .3f - .3f;
            const float MidNorth=11.9f + Run*.5f;
            Out(LampMount{LampKind::CoreFlight,{22.42f,CoreLevels[k]+Halves[k]*.5f+2.f,MidNorth},{-1.f,-1.6f,0.f},
                1.2f,5.f,120.f,80.f,Tint[k],{.22f,.1f,.06f},{1.4f,1.45f,1.45f}});
            Out(LampMount{LampKind::CoreFlight,{22.58f,CoreLevels[k]+Halves[k]*1.5f+2.f,MidNorth},{1.f,-1.6f,0.f},
                1.2f,5.f,120.f,80.f,Tint[k],{.22f,.1f,.06f},{1.4f,1.45f,1.45f}});
        }
        for (std::size_t k=0; k<CoreLevels.size(); ++k)
        {
            Out(LampMount{LampKind::CoreLanding,{22.5f,CoreLevels[k]+2.45f,9.25f},{0.f,-1.f,0.f},
                1.6f,5.f,150.f,110.f,Tint[k],{.6f,.12f,.08f},{1.5f,1.55f,1.55f}});
            if (k<Halves.size())
                Out(LampMount{LampKind::CoreFarLanding,{22.5f,CoreLevels[k]+Halves[k]+2.35f,17.75f},{0.f,-1.f,0.f},
                    1.4f,5.f,150.f,110.f,Tint[k],{.6f,.12f,.08f},{1.5f,1.55f,1.55f}});
        }
    }
}
