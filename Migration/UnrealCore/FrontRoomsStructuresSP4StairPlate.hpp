#pragma once

#include "FrontRoomsStructuresSP4Stairs.hpp"

namespace frontrooms::structures::sp4
{
// The balcony components that touch the two stairs. No closure is added on
// the omitted atrium / B1 side: this is a district construction slice.
template<class Emit>
void AdjoiningPlate(Emit&& out)
{
    constexpr int MaxI=7;
    constexpr float Cell=3.f;
    enum class CellKind { Outside, Floor, Void };
    for (int level=0;level<3;++level)
    {
        const float height=level*S1;
        const float bandLid=height+2.9f;
        const auto kind=[&](int i,int j)
        {
            if (j==5 && i>=0 && i<=MaxI) return CellKind::Floor;
            if (i<0 || i>5 || j<6 || j>7) return CellKind::Outside;
            if (level==0) return CellKind::Floor;
            if (level==1 && ((j==6 && i>=4) || (j==7 && i==5))) return CellKind::Floor;
            if (level==2 && i<=(j==6?0:1)) return CellKind::Floor;
            return CellKind::Void;
        };
        for (int j=5;j<=7;++j)
            for (int i=0;i<=MaxI;++i)
            {
                if (kind(i,j)!=CellKind::Floor) continue;
                const float x=i*Cell,z=j*Cell;
                out(Box{{x,height-.05f,z},{x+Cell,height,z+Cell},Finish::Carpet});
                if (j==5)
                {
                    out(Box{{x,bandLid,z},{x+Cell,bandLid+.16f,z+Cell},Finish::Ceiling});
                    out(Troffer{{x+1.5f,bandLid,z+1.8f},true,true,1.f,10.f});
                }
                else if (level==0)
                    out(Box{{x,L2,z},{x+Cell,L2+.16f,z+Cell},Finish::Ceiling});
                else if (level==1 && j==6)
                    out(Box{{x,bandLid,z-.04f},{x+Cell,L2+.16f,z+.04f},Finish::Wall,false});
            }
        if (level==0)
        {
            // Plate.WallRun extends the exposed ends by half a wall; x=0 has
            // a contiguous wall to the south, which belongs to the unported plate.
            out(Wall{{0.f,0.f,18.f},{0.f,0.f,24.08f},0.f,L2});
            out(Wall{{18.f,0.f,20.92f},{18.f,0.f,24.08f},0.f,L2});
            out(Wall{{-.08f,0.f,24.f},{18.08f,0.f,24.f},0.f,L2});
            continue;
        }
        // Original Plate.GuardSpans along the selected real floor/void edges.
        // For a void opposite this slice, a 0.08 m inset always lies on the floor side.
        const auto guard=[&](V a,V direction,V inside,float from,float to)
        {
            if (to-from<.05f) return;
            const V base=a+inside*.08f+Up*height;
            out(Rail{base+direction*from,base+direction*to,Guard::Glass});
        };
        for (int i=0;i<=6;++i)
            for (int j=6;j<=7;++j)
            {
                const CellKind a=kind(i-1,j), b=kind(i,j);
                if (!(a==CellKind::Floor && b==CellKind::Void) && !(b==CellKind::Floor && a==CellKind::Void)) continue;
                const V start{i*Cell,0.f,j*Cell}, axis{0.f,0.f,1.f};
                const V inside=Right*(a==CellKind::Floor?-1.f:1.f);
                if (level==1 && i==4 && j==6)
                {
                    guard(start,axis,inside,0.f,.05f);
                    guard(start,axis,inside,1.9f,Cell);
                }
                else if ((level==1 && i==5 && j==7) || (level==2 && i==2 && j==7))
                {
                    guard(start,axis,inside,0.f,1.1f);
                    guard(start,axis,inside,2.95f,Cell);
                }
                else guard(start,axis,inside,0.f,Cell);
            }
        for (int j=6;j<=7;++j)
            for (int i=0;i<6;++i)
            {
                const CellKind a=kind(i,j-1), b=kind(i,j);
                if (!(a==CellKind::Floor && b==CellKind::Void) && !(b==CellKind::Floor && a==CellKind::Void)) continue;
                guard({i*Cell,0.f,j*Cell},Right,{0.f,0.f,a==CellKind::Floor?-1.f:1.f},0.f,Cell);
            }
    }
}
}
