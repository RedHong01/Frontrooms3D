#pragma once

#include "FrontRoomsStructuresWellCore.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::structures_well::f0
{
    constexpr float Lid = 8.7f;
    constexpr float WallTop = Lid + .16f;
    constexpr float Deck = 0.f;
    constexpr float Outside = .3f;
    constexpr float BasinFloor = -1.12f;

    enum class Fabric : std::uint8_t { Tile, BasinShell, Coping, ArcadePier, ArcadeHead };

    struct Block
    {
        Fabric fabric;
        Point centre;
        Point localSize;
        int axis;
    };

    struct ExitStairs
    {
        Point foot, direction;
        float width, rise, tread;
        int risers;
    };

    struct Hole
    {
        float from, to;
    };

    inline constexpr std::array<Hole,3> Arcade{{
        {9.3f,11.7f},{12.3f,14.7f},{15.3f,17.7f}
    }};

    template<class Emit>
    void EmitHall(Emit&& Out)
    {
        const auto Box = [&](Fabric F, Point Min, Point Max)
        {
            Out(Block{F,{(Min.east+Max.east)*.5f,(Min.up+Max.up)*.5f,(Min.north+Max.north)*.5f},
                 {Max.east-Min.east,Max.up-Min.up,Max.north-Min.north},0});
        };
        const auto DeckSlab = [&](float x0,float z0,float x1,float z1,float y,float thick,Fabric F)
        {
            Box(F,{x0,y-thick,z0},{x1,y,z1});
        };
        const auto LidSlab = [&](float x0,float z0,float x1,float z1)
        {
            Box(Fabric::Tile,{x0,Lid,z0},{x1,WallTop,z1});
        };
        const auto Wall = [&](int axis,float at,float from,float to,float y0,float y1,float thick,Fabric F)
        {
            const float mid=(from+to)*.5f;
            Out(Block{F,axis==0?Point{at,(y0+y1)*.5f,mid}:Point{mid,(y0+y1)*.5f,at},
                {thick,y1-y0,to-from},axis});
        };
        DeckSlab(0.f,0.f,6.f,21.f,Deck,Outside,Fabric::Tile);
        DeckSlab(6.f,0.f,15.f,9.f,Deck,Outside,Fabric::Tile);
        DeckSlab(6.f,18.f,15.f,21.f,Deck,Outside,Fabric::Tile);
        DeckSlab(15.f,0.f,24.f,21.f,Deck,Outside,Fabric::Tile);

        Wall(0,-Outside*.5f,-Outside,21.f+Outside,0.f,WallTop,Outside,Fabric::Tile);
        Wall(1,21.f+Outside*.5f,-Outside,24.f+Outside,0.f,WallTop,Outside,Fabric::Tile);
        Wall(1,-Outside*.5f,-Outside,24.f+Outside,0.f,WallTop,Outside,Fabric::Tile);
        Wall(0,24.f+Outside*.5f,-Outside,9.f,0.f,WallTop,Outside,Fabric::Tile);
        Wall(0,24.f+Outside*.5f,18.f,21.f+Outside,0.f,WallTop,Outside,Fabric::Tile);

        LidSlab(0.f,0.f,6.f,21.f);
        LidSlab(6.f,0.f,15.f,9.f);
        LidSlab(6.f,18.f,15.f,21.f);
        LidSlab(15.f,7.5f,21.f,21.f);
        LidSlab(21.f,18.f,24.f,21.f);
        LidSlab(21.f,7.5f,24.f,9.f);
        LidSlab(15.f,0.f,24.f,1.5f);
        LidSlab(15.f,1.5f,16.5f,7.5f);
        LidSlab(22.5f,1.5f,24.f,7.5f);

        constexpr float Bottom = BasinFloor-.25f, Rim = -.3f, Thickness = .2f;
        DeckSlab(6.f,9.f,15.f,18.f,BasinFloor,.25f,Fabric::BasinShell);
        Box(Fabric::BasinShell,{6.f-Thickness,Bottom,9.f-Thickness},{6.f,Rim,18.f+Thickness});
        Box(Fabric::BasinShell,{15.f,Bottom,9.f-Thickness},{15.f+Thickness,Rim,18.f+Thickness});
        Box(Fabric::BasinShell,{6.f,Bottom,9.f-Thickness},{15.f,Rim,9.f});
        Box(Fabric::BasinShell,{6.f,Bottom,18.f},{15.f,Rim,18.f+Thickness});

        Out(ExitStairs{{13.5f,BasinFloor,16.2f},{0.f,0.f,1.f},2.f,.16f,.3f,7});
        Out(ExitStairs{{7.8f,BasinFloor,13.5f},{-1.f,0.f,0.f},1.8f,.16f,.3f,7});
        const auto Coping = [&](int axis,float at,float from,float to)
        {
            Wall(axis,at,from,to,-.08f,.03f,.32f,Fabric::Coping);
        };
        Coping(1,18.f,6.f,12.5f);
        Coping(1,18.f,14.5f,15.f);
        Coping(0,15.f,9.f,18.f);

        constexpr float ArcadeEast = 5.7f, ArcadeStart = 8.85f, ArcadeEnd = 18.3f;
        constexpr float Spring = 4.5f, WallThickness = .6f, Pi = 3.14159265358979323846f;
        float PierStart=ArcadeStart;
        for (const auto& Hole : Arcade)
        {
            Wall(0,ArcadeEast,PierStart,Hole.from,0.f,WallTop,WallThickness,Fabric::ArcadePier);
            PierStart=Hole.to;
        }
        Wall(0,ArcadeEast,PierStart,ArcadeEnd,0.f,WallTop,WallThickness,Fabric::ArcadePier);
        for (const auto& Hole : Arcade)
        {
            const float From=Hole.from-ArcadeStart, To=Hole.to-ArcadeStart;
            const float Span=To-From, Radius=Span*.5f, Middle=From+Radius;
            const int Steps=std::clamp(static_cast<int>(std::ceil(Pi*Radius/.08f)),8,64);
            const auto Crown = [&](float At)
            {
                const float D=At-Middle;
                return std::min(WallTop,Spring+std::sqrt(std::max(0.f,Radius*Radius-D*D)));
            };
            for (int k=0;k<Steps;++k)
            {
                const float A=From+Span*k/Steps, B=From+Span*(k+1)/Steps;
                const float Contact=std::min(WallTop,std::max(Crown(A),Crown(B)));
                if (WallTop-Contact<=.001f) continue;
                const float North=((ArcadeStart+A)+(ArcadeStart+B))*.5f;
                Out(Block{Fabric::ArcadeHead,{ArcadeEast,(Contact+WallTop)*.5f,North},
                          {WallThickness,WallTop-Contact,B-A},0});
            }
        }
        Coping(0,6.f,Arcade[0].from,Arcade[0].to);
        Coping(0,6.f,Arcade[1].from,12.6f);
        Coping(0,6.f,14.4f,Arcade[1].to);
        Coping(0,6.f,Arcade[2].from,Arcade[2].to);
        Wall(1,8.85f,6.f,15.f,0.f,WallTop,.3f,Fabric::Tile);
    }
}
