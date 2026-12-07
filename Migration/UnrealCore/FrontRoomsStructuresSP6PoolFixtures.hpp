#pragma once

#include "FrontRoomsStructuresSP6Dome.hpp"

#include <limits>
#include <optional>
#include <span>

namespace frontrooms::migration::sp6_pool_fixtures
{
    using sp6_dome::Vec3;
    using sp6_dome::Up;
    using sp6_dome::Cross;
    using sp6_dome::Dot;
    using sp6_dome::Length;
    using sp6_dome::Normal;
    constexpr float Degrees=3.14159265358979323846f/180.f;

    struct Wall
    {
        int ordinal;
        Vec3 mount,inward,aim;
        float intensity,range,outer,inner;
        bool view=false,dome=false;
    };
    struct Fill { int ordinal; Vec3 mount; float intensity,range; bool view=false; };
    struct Room { float x0,z0,x1,z1,floor,lid; };
    inline constexpr Room Rooms[]{
        {3.f,-3.f,6.f,6.f,0.f,2.9f}, {0.f,6.f,12.f,21.f,0.f,5.4f},
        {-6.f,21.f,9.f,36.f,0.f,5.4f}, {3.f,30.f,6.f,36.f,0.f,2.9f},
        {9.f,24.f,21.f,42.f,0.f,5.4f}, {-3.f,36.f,9.f,48.f,-1.8f,6.f},
        {-3.f,48.f,3.f,60.3f,-3.f,-.6f}, {-18.f,3.f,0.f,21.f,-1.2f,5.4f},
        {6.f,-3.f,15.f,3.f,0.f,2.9f}
    };

    inline Vec3 DomeAim(Vec3 From)
    {
        const Vec3 Flat=Normal({3.f-From.x,0.f,42.f-From.z});
        return Flat*std::sin(35.f*Degrees)+Up*std::cos(35.f*Degrees);
    }

    inline const std::array<Wall,14> Walls{{
        {3,{12.f,3.4f,10.5f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f,true},
        {4,{12.f,3.4f,16.5f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f,true},
        {5,{0.f,3.4f+1.2f-.7f,12.f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f,true},
        {6,{0.f,3.4f+1.2f-.7f,19.5f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f,true},
        {11,{-6.f,3.4f,27.f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {12,{-6.f,3.4f,33.f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {13,{9.f,3.4f,30.f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {28,{21.f,3.4f,28.5f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {29,{21.f,2.4f,37.5f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {30,{21.f,2.8f,33.f},{-1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {31,{9.f,2.8f,30.f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {32,{9.f,2.2f,36.f},{1.f,0.f,0.f},{},6.f,10.f,110.f,70.f},
        {36,{4.5f,2.f,36.15f},{0.f,0.f,1.f},DomeAim({4.5f,0.f,36.45f}),9.f,11.f,100.f,60.f,false,true},
        {37,{-2.85f,2.f,40.5f},{1.f,0.f,0.f},DomeAim({-2.55f,0.f,40.5f}),9.f,11.f,100.f,60.f,false,true}
    }};
    inline constexpr std::array<Fill,8> Fills{{
        {7,{7.5f,5.4f-.07f,10.5f},2.4f,11.f,true}, {8,{7.5f,5.4f-.07f,16.5f},2.4f,11.f,true},
        {14,{0.f,5.4f-.07f,27.f},2.2f,11.f}, {15,{6.f,5.4f-.07f,33.f},2.2f,11.f},
        {16,{-3.f,5.4f-.07f,33.f},2.2f,11.f}, {33,{10.5f,5.4f-.07f,27.f},2.f,12.f},
        {34,{10.5f,5.4f-.07f,33.f},2.f,12.f}, {35,{10.5f,5.4f-.07f,36.f},2.f,12.f}
    }};

    struct RayHit { Vec3 point, normal; float distance; };
    struct FittedWall
    {
        Vec3 face,inward;
        float rise=0.f, highestLid=-std::numeric_limits<float>::infinity();
        bool foundWall=false,flat=false;
    };
    enum class FillKind { Follow, Flush, Bare };
    struct FittedFill { FillKind kind=FillKind::Bare; Vec3 mount{}; int leader=-1; };

    inline int RoomAt(Vec3 P)
    {
        int Which=-1;
        float Area=std::numeric_limits<float>::max();
        for (int I=0;I<static_cast<int>(std::size(Rooms));++I)
        {
            const Room& R=Rooms[I];
            const float A=(R.x1-R.x0)*(R.z1-R.z0);
            if (A<Area && P.x>=R.x0 && P.x<=R.x1 && P.z>=R.z0 && P.z<=R.z1 && P.y>=R.floor-.25f && P.y<=R.lid)
            {
                Which=I;
                Area=A;
            }
        }
        return Which;
    }

    template<class Ray>
    FittedWall FitWall(const Wall& Source,Ray&& Trace)
    {
        FittedWall Result{Source.mount,Source.inward};
        const Vec3 O=Source.inward;
        if (const auto Hit=Trace(Source.mount+O*.6f,O*-1.f,1.2f); Hit &&
            std::abs(Hit->normal.y)<.26f &&
            Dot(Normal({Hit->normal.x,0.f,Hit->normal.z}),O)>.9f)
        {
            Result.face=Hit->point;
            Result.foundWall=true;
        }
        if (const auto Hit=Trace(Result.face+O*.3f+Up*.3f,Up,30.f))
            Result.rise=Hit->distance+.3f;
        const float D=Result.rise;
        Result.flat=D>.2f;
        if (D<=0.f) return Result;

        Result.highestLid=Result.face.y+D;
        const Vec3 Along=Cross(Up,O);
        for (int I=0;I<5;++I)
            for (int J=0;J<4;++J)
            {
                const Vec3 Start=Result.face+Along*((I/4.f-.5f)*2.4f*D)+O*((.1f+J/3.f*2.1f)*D)+Up*.3f;
                if (const auto Hit=Trace(Start,Up,30.f))
                {
                    if (std::abs(Hit->point.y-Result.face.y-D)>std::max(.08f,.03f*D)) Result.flat=false;
                    Result.highestLid=std::max(Result.highestLid,Hit->point.y);
                }
                else Result.flat=false;
            }
        return Result;
    }

    template<class Ray>
    FittedFill FitFill(const Fill& Source,std::span<const FittedWall> Walls,Ray&& Trace)
    {
        const auto Blocked=[&](Vec3 From,Vec3 To)
        {
            const Vec3 Delta=To-From;
            const float Limit=Length(Delta);
            return Limit>1.e-4f && Trace(From,Delta*(1.f/Limit),Limit).has_value();
        };
        const Vec3 At=Source.mount;
        const Vec3 LidFrom=At-Up*.02f;
        const auto Lid=Trace(LidFrom,Up,4.f);
        float Best=std::numeric_limits<float>::max();
        int Leader=-1;
        const int FillRoom=RoomAt(At);
        if (Lid)
            for (int I=0;I<static_cast<int>(Walls.size());++I)
            {
                const auto& Wall=Walls[I];
                const float Reach=std::max(.5f,Wall.rise);
                const Vec3 Rel=At-Wall.face, O=Wall.inward;
                const float A=Dot(Rel,Cross(Up,O)), B=Dot(Rel,O);
                const float X=A-std::clamp(A,-1.2f*Reach,1.2f*Reach), Z=B-std::clamp(B,0.f,2.2f*Reach);
                const float Distance=std::sqrt(X*X+Z*Z);
                if (Distance>7.f || Distance>=Best ||
                    (std::abs(Lid->point.y-Wall.highestLid)>.5f && std::abs(Lid->point.y-(Wall.face.y+Wall.rise))>.5f))
                    continue;
                const Vec3 From=At-Up*.3f, Front=Wall.face+O*.5f+Up*.3f;
                const Vec3 Patch=Wall.face+O*(Reach*.6f)+Up*std::max(Wall.rise-.3f,.3f);
                if (Blocked(From,Front) && Blocked(From,Patch)) continue;
                const int BoxRoom=RoomAt(Wall.face+O*.5f);
                if (FillRoom>=0 && BoxRoom>=0 && BoxRoom!=FillRoom) continue;
                Best=Distance;
                Leader=I;
            }
        if (Leader>=0) return {FillKind::Follow,At,Leader};
        if (const auto Flush=Trace(LidFrom,Up,1.f)) return {FillKind::Flush,Flush->point};
        return {FillKind::Bare,At};
    }
}
