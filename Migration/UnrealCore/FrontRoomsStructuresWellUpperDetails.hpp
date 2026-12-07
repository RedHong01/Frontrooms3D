#pragma once

#include "FrontRoomsStructuresWellEdges.hpp"
#include "FrontRoomsStructuresWellCore.hpp"

namespace frontrooms::migration::structures_well::upper
{
    constexpr float F1=9.f, F2=12.9f, F3=16.8f;
    constexpr float F1Ceil=11.9f, F2Ceil=15.8f, F3Ceil=19.7f;

    enum class Finish : std::uint8_t
    {
        RunLower, OfficeWall, OfficeCarpet, Level0Carpet, Glass,
        Level0Ceiling, OfficeCeiling, RunSoffit, Concrete, Plenum
    };

    struct Block { Point lo, hi; Finish finish; bool solid; };
    struct Prism { Point start, end; float low, high, width; Finish finish; bool solid; };
    struct Guard { Point start, end; float floor, height; GuardStyle style; };
    struct Troffer { Point mount; bool view; };
    struct RelayWitness { Point feet, facing; };
    struct GlassPavers { float x0,z0,x1,z1,base,top; };
    struct WellSpot { Point mount, direction; float outer,inner,intensity,range; Point color; };

    template<class Emit>
    void EmitServiceDetails(Emit&& Out)
    {
        using enum Finish;
        const auto GlassLower=[&](float x0,float z0,float x1,float z1){
            Out(Prism{{x0,0.f,z0},{x1,0.f,z1},F1+1.f,F1+2.1f,.012f,Glass,true});
        };
        const auto Paint=[&](float x0,float z0,float x1,float z1,float low=0.f,float high=1.2f){
            Out(Prism{{x0,0.f,z0},{x1,0.f,z1},F1+low,F1+high,.012f,RunLower,false});
        };
        GlassLower(7.5f,18.f,13.5f,18.f);
        Paint(0.f,20.91f,24.f,20.91f);
        Paint(6.09f,9.08f,6.09f,17.92f);
        Paint(6.08f,9.09f,9.f,9.09f);
        Paint(9.f,9.09f,12.f,9.09f,.3f);
        Paint(12.f,9.09f,15.f,9.09f);
        Paint(6.08f,17.91f,7.5f,17.91f);
        Paint(7.5f,17.91f,13.5f,17.91f,0.f,1.f);
        Paint(13.5f,17.91f,15.f,17.91f);
        Paint(15.3f,9.09f,20.92f,9.09f);
        Out(Block{{15.f,F1,9.f},{15.3f,F1+.6f,18.f},RunLower,true});
        Out(Guard{{15.15f,0.f,9.f},{15.15f,0.f,18.f},F1+.6f,1.2f,GuardStyle::Mesh});
        Out(RelayWitness{{16.3f,F1,10.5f},{6.f,F1,10.5f}});
    }

    template<class Emit>
    void EmitOfficeDetails(Emit&& Out)
    {
        using enum Finish;
        const auto Pane=[&](float x0,float z0,float x1,float z1){
            Out(Prism{{x0,0.f,z0},{x1,0.f,z1},F2+.1f,F2+2.6f,.012f,Glass,true});
        };
        for (int j=3;j<=5;++j)
        {
            if (j==4)
            {
                Pane(15.f,12.15f,15.f,12.6f);
                Pane(15.f,14.4f,15.f,14.85f);
            }
            else Pane(15.f,3.f*j+.15f,15.f,3.f*j+2.85f);
        }
        for (int i=2;i<=4;++i) Pane(3.f*i+.15f,9.f,3.f*i+2.85f,9.f);
        Out(Block{{15.2f,F2Ceil,12.f},{18.f,F3-.08f,12.1f},OfficeWall,false});
        Out(Block{{15.2f,F2Ceil,17.9f},{18.f,F3-.08f,18.f},OfficeWall,false});
        Out(Block{{17.9f,F2Ceil,12.1f},{18.f,F3-.08f,17.9f},OfficeWall,false});
        Out(WellSpot{{16.6f,F2Ceil+.1f,15.f},{0.f,1.f,0.f},120.f,80.f,2.2f,2.5f,{.96f,.97f,1.f}});

        Out(Block{{5.8f,F2-.2f,12.75f},{15.2f,F2,14.25f},OfficeCarpet,true});
        Out(Block{{5.7f,F2-1.1f,12.9f},{15.3f,F2-.2f,14.1f},OfficeWall,true});
        Out(Guard{{6.f,0.f,12.8f},{15.f,0.f,12.8f},F2,CoreGuardHeight,GuardStyle::Glass});
        Out(Guard{{6.f,0.f,14.2f},{15.f,0.f,14.2f},F2,CoreGuardHeight,GuardStyle::Glass});
    }

    template<class Emit>
    void EmitTopDetails(Emit&& Out)
    {
        using enum Finish;
        for (int j=3;j<=5;++j)
            Out(Prism{{6.f,0.f,3.f*j+.6f},{6.f,0.f,3.f*j+2.4f},F3+1.f,F3+2.1f,.012f,Glass,true});
        Out(Guard{{9.95f,0.f,18.f},{11.05f,0.f,18.f},F3,CoreGuardHeight,GuardStyle::Rail});
        Out(GlassPavers{15.2f,12.f,18.f,18.f,F3-.08f,F3});
        Out(Block{{15.f,F3-.08f,12.f},{15.2f,F3,18.f},Level0Carpet,true});
        const auto Lid=[&](float x0,float z0,float x1,float z1){
            Out(Block{{x0,F3Ceil,z0},{x1,F3Ceil+LidThickness,z1},Level0Ceiling,true});
        };
        const auto Lamp=[&](float x,float z){Out(Troffer{{x,F3Ceil,z+TrofferOffset},true});};
        Lid(15.f,12.f,18.f,18.f);
        Lamp(16.5f,13.5f);
        Lamp(16.5f,16.5f);
        Lid(6.f,9.f,15.f,18.f);
        Lid(12.f,6.f,15.f,9.f);
        for (int i=2;i<=4;++i)
            for (int j=3;j<=5;++j)
                Lamp(3.f*i+1.5f,3.f*j+1.5f);
        Lamp(13.5f,7.5f);
    }

    template<class Emit>
    void EmitRimBands(Emit&& Out)
    {
        using enum Finish;
        const auto Face=[&](Point Lo,Point Hi,int ix,int iz,int Axis,int Direction,bool bNotch){
            const float Bottom=bNotch?F2Ceil:F1Ceil;
            const float Top=bNotch?F3-.05f:(ix==3 && iz==6?F2-.35f:F2-.05f);
            Out(Block{{Lo.east,Top-.2f,Lo.north},{Hi.east,Top,Hi.north},Concrete,true});
            Point Pl=Lo,Ph=Hi;
            if (Axis==0)
            {
                if (Direction>0) Ph.east-=.08f;
                else Pl.east+=.08f;
            }
            else
            {
                if (Direction>0) Ph.north-=.08f;
                else Pl.north+=.08f;
            }
            Out(Block{{Pl.east,Bottom+.04f,Pl.north},{Ph.east,Top-.2f,Ph.north},Plenum,false});
            Out(Block{{Lo.east,Bottom,Lo.north},{Hi.east,Bottom+.04f,Hi.north},bNotch?OfficeCeiling:RunSoffit,false});
        };
        for (bool bNotch : {false,true})
        {
            const auto Void=[&](int i,int j){return (i>=2 && i<=4 && j>=3 && j<=5) || (bNotch && i==4 && j==2);};
            for (int i=0;i<8;++i)
                for (int j=0;j<7;++j)
                {
                    if (!Void(i,j)) continue;
                    const float x0=3.f*i,x1=x0+3.f,z0=3.f*j,z1=z0+3.f;
                    if (!Void(i-1,j)) Face({x0-.2f,0.f,z0},{x0,0.f,z1},i-1,j,0,1,bNotch);
                    if (!Void(i+1,j)) Face({x1,0.f,z0},{x1+.2f,0.f,z1},i+1,j,0,-1,bNotch);
                    if (!Void(i,j-1)) Face({x0,0.f,z0-.2f},{x1,0.f,z0},i,j-1,1,1,bNotch);
                    if (!Void(i,j+1)) Face({x0,0.f,z1},{x1,0.f,z1+.2f},i,j+1,1,-1,bNotch);
                }
        }
    }
}
