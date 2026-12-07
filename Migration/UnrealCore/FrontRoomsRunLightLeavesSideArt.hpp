#pragma once

#include "FrontRoomsRunLightLeavesLivingSide.hpp"

namespace frontrooms::migration::run_recede::light_leaves::living
{
    struct SideVertex
    {
        Point position, normal;
        float u, v;
    };

    struct SideArt
    {
        std::array<SideVertex,24> vertices;
        std::array<std::uint8_t,36> indices;
    };

    inline SideArt BlockArt(const SideBrick& brick)
    {
        SideArt art{};
        const float w=brick.width*.5f, h=brick.height*.5f, d=-SideDepth;
        const auto quad=[&](int face, std::array<Point,4> vertices,Point normal,int plane)
        {
            const auto& a=vertices[0];
            const auto& b=vertices[1];
            const auto& c=vertices[2];
            const Point ab{b.x-a.x,b.y-a.y,b.z-a.z},ac{c.x-a.x,c.y-a.y,c.z-a.z};
            const float dot=(ab.y*ac.z-ab.z*ac.y)*normal.x+(ab.z*ac.x-ab.x*ac.z)*normal.y+
                (ab.x*ac.y-ab.y*ac.x)*normal.z;
            constexpr std::array<int,6> forward={0,1,2,0,2,3},backward={0,2,1,0,3,2};
            const auto& order=dot<0.f ? backward : forward;
            for(int i=0;i<4;++i)
            {
                const auto p=vertices[i];
                const float u=brick.u+(plane==2 ? p.z : p.x);
                const float v=brick.v+(plane==1 ? p.z : p.y);
                art.vertices[face*4+i]={p,normal,u,v};
            }
            for(int i=0;i<6;++i) art.indices[face*6+i]=static_cast<std::uint8_t>(face*4+order[i]);
        };
        quad(0,{{{-w,-h,0},{w,-h,0},{w,h,0},{-w,h,0}}},{0,0,1},0);
        quad(1,{{{-w,h,d},{-w,h,0},{w,h,0},{w,h,d}}},{0,1,0},1);
        quad(2,{{{w,-h,d},{w,-h,0},{-w,-h,0},{-w,-h,d}}},{0,-1,0},1);
        quad(3,{{{w,h,d},{w,h,0},{w,-h,0},{w,-h,d}}},{1,0,0},2);
        quad(4,{{{-w,-h,d},{-w,-h,0},{-w,h,0},{-w,h,d}}},{-1,0,0},2);
        quad(5,{{{w,-h,d},{-w,-h,d},{-w,h,d},{w,h,d}}},{0,0,-1},0);
        return art;
    }

    inline std::array<SideVertex,4> BedArt(const SkinBacking& bed)
    {
        const float w=bed.size.z,h=bed.size.y,x=bed.center.x;
        const float start=SkinStart,end=SkinEnd;
        const Point n{-bed.side,0,0};
        const float a=bed.side>0.f ? start : end;
        const float b=bed.side>0.f ? end : start;
        return {{{{x,0,a},n,0,0},{{x,0,b},n,w,0},{{x,h,b},n,w,h},{{x,h,a},n,0,h}}};
    }

    // FrontRoomsRunDress.Shell owns the two continuous BoxColliders; overlays and moving bricks have none.
    struct SideCollider { Point min,max; };
    inline constexpr std::array<SideCollider,2> StockShellCollision={{
        {{-1.52f,0,0},{-1.42f,2.9f,42.f}},
        {{1.42f,0,0},{1.52f,2.9f,42.f}},
    }
};

    inline constexpr int SideRenderCells=14;
    inline int SideRenderBatch(const SideBrick& brick)
    {
        const int cell=std::clamp(static_cast<int>(brick.seat.z/3.f),0,SideRenderCells-1);
        return (brick.side>0 ? SideRenderCells : 0)+cell;
    }

    struct DrawChange { bool positions=false,shadowMembership=false; };

    inline DrawChange UpdateDrawState(SkinRead& previous,const SkinRead& sample)
    {
        const auto& a=previous.pose;
        const auto& b=sample.pose;
        const bool moved=a.center.x!=b.center.x || a.center.y!=b.center.y || a.center.z!=b.center.z ||
            a.rotation.x!=b.rotation.x || a.rotation.y!=b.rotation.y || a.rotation.z!=b.rotation.z ||
            a.rotation.w!=b.rotation.w;
        const bool shadow=previous.shadow!=sample.shadow;
        previous=sample;
        return {moved,shadow};
    }

    struct FbxBounds { Point min,max; };

    // The authored SP7 prop imports reflect the FBX mesh's X into Unity before placing its original renderer.
    inline Bounds OriginalFbxRendererBounds(FbxBounds mesh,Point translation,body::Rotation q,Point scale,Bounds info)
    {
        const Point centre{-((mesh.min.x+mesh.max.x)*.5f)*scale.x,
            ((mesh.min.y+mesh.max.y)*.5f)*scale.y,((mesh.min.z+mesh.max.z)*.5f)*scale.z};
        const Point extent{std::abs((mesh.max.x-mesh.min.x)*.5f*scale.x),
            std::abs((mesh.max.y-mesh.min.y)*.5f*scale.y),std::abs((mesh.max.z-mesh.min.z)*.5f*scale.z)};
        const float xx=2.f*q.x*q.x, yy=2.f*q.y*q.y, zz=2.f*q.z*q.z;
        const float xy=2.f*q.x*q.y, xz=2.f*q.x*q.z, yz=2.f*q.y*q.z;
        const float wx=2.f*q.w*q.x, wy=2.f*q.w*q.y, wz=2.f*q.w*q.z;
        const Point axes[3]={{1.f-yy-zz,xy-wz,xz+wy},{xy+wz,1.f-xx-zz,yz-wx},{xz-wy,yz+wx,1.f-xx-yy}};
        const auto dot=[](Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        const auto mag=[](Point a){return Point{std::abs(a.x),std::abs(a.y),std::abs(a.z)};};
        info.center={(SourceSite.x+translation.x)+dot(axes[0],centre),
            (SourceSite.y+translation.y)+dot(axes[1],centre),(SourceSite.z+translation.z)+dot(axes[2],centre)};
        const Point half{dot(mag(axes[0]),extent),dot(mag(axes[1]),extent),dot(mag(axes[2]),extent)};
        info.min={info.center.x-half.x,info.center.y-half.y,info.center.z-half.z};
        info.max={info.center.x+half.x,info.center.y+half.y,info.center.z+half.z};
        info.size={2.f*half.x,2.f*half.y,2.f*half.z};
        return info;
    }
}
