#pragma once

#include "FrontRoomsStructuresKitRow.hpp"

#include <optional>

namespace frontrooms::migration::kit_row
{
    struct Body
    {
        Point centre,size,forward=Ahead,up=Up;
    };

    inline Body Bounds(Point lo,Point hi)
    {
        return {(lo+hi)*.5f,hi-lo};
    }

    inline Body Upright(Point a,Point b,float low,float high,float thickness)
    {
        a.y=b.y=0.f;
        const auto d=b-a;
        return {(a+b)*.5f+Up*((low+high)*.5f),{thickness,high-low,Length(d)},Unit(d),Up};
    }

    struct Stair
    {
        Point foot, up;
        float width,riser;
        int count;
        Body ramp;
    };

    inline Stair Steps(Flight flight)
    {
        const int n=std::max(1,int(std::nearbyint((flight.high-flight.low)/Course)));
        const float rise=(flight.high-flight.low)/n;
        const auto dir=flight.up;
        auto foot=flight.edge-dir*((n-1)*Tread);
        foot.y=flight.low;
        const auto start=foot-dir*Tread;
        auto end=foot+dir*((n-1)*Tread);
        end.y=foot.y+n*rise;
        const auto along=end-start,slope=Unit(along);
        const Point side{dir.z,0.f,-dir.x};
        auto normal=Cross(slope,side);
        if (normal.y<0.f) normal=-normal;
        return {foot,dir,flight.width,rise,n,{(start+end)*.5f-normal*.15f,{flight.width,.3f,Length(along)},slope,normal}};
    }

    inline Body RakeCollision(Point a,Point b,float height,float thick)
    {
        const auto flat=Unit(Point{b.x-a.x,0.f,b.z-a.z});
        const auto slope=Unit(b-a);
        const Point side{flat.z,0.f,-flat.x};
        auto normal=Cross(slope,side);
        if (normal.y<0.f) normal=-normal;
        return {(a+b)*.5f+Up*(height*.5f),{thick,height*std::max(.2f,normal.y),Length(a-b)},slope,normal};
    }

    using Bodies=std::vector<Body>;
    struct PhysicsEdgeActor
    {
        Bodies& out;
        void operator()(CellSlab a) const
        {
            Point lo=a.corner,hi=a.corner+Point{Cell,0,Cell};
            if (a.lid) hi.y+=a.thickness;
            else lo.y-=a.thickness;
            out.push_back(Bounds(lo,hi));
        }
        void operator()(Wall a) const
        {
            out.push_back(Upright(a.first,a.second,a.floor,a.top,WallThickness));
        }
        void operator()(Ledge a) const { out.push_back(Bounds(a.min,a.max)); }
        void operator()(GuardRun a) const
        {
            float height=GuardHeight,thick=.05f;
            switch(a.style)
            {
                case Guard::HalfWall:height-=.04f;thick=.16f;break;
                case Guard::TileWall:thick=.2f;break;
                case Guard::Glass:thick=.06f;break;
                default:break;
            }
            out.push_back(Upright(a.first,a.second,a.floor,a.floor+height,thick));
        }
        void operator()(Flight a) const { out.push_back(Steps(a).ramp); }
        void operator()(RakeGuard a) const
        {
            const bool tiled=a.style==Guard::TileWall;
            out.push_back(RakeCollision(a.first,a.second,tiled?GuardHeight:GuardHeight-.04f,tiled?.2f:.16f));
        }
        template<class T> void operator()(T) const {}
    };

    struct ShellBox { Body shape; Surface finish; bool visible=true,solid=true; };

    inline std::vector<ShellBox> LowerRoomAndHeld(Hall hall)
    {
        const auto h=Finish(hall);
        const auto z=HallZ(hall), a=BelowY(hall);
        const float soffit=-h.depth-.002f;
        std::vector<ShellBox> out;
        auto box=[&](Point p,Point q,Surface f,bool visible=true,bool solid=true)
        { out.push_back({Bounds(p,q),f,visible,solid}); };
        auto wall=[&](Point p,Point q)
        { out.push_back({Upright(p,q,a,soffit+Lid,WallThickness),h.wall}); };
        auto ceiling=[&](float x0,float za,float x1,float zb,float y)
        {box({x0,y,za},{x1,y+Lid,zb},h.lid);};
        box({33.f,a-.2f,z},{42.f,a,z+9.f},h.floor);
        wall({33.f-.08f,0,z},{42.f+.08f,0,z});
        wall({33.f-.08f,0,z+9.f},{42.f+.08f,0,z+9.f});
        wall({33.f,0,z},{33.f,0,z+9.f});
        wall({42.f,0,z},{42.f,0,z+9.f});
        ceiling(33.f,z,42.f,z+3.f-.002f,soffit);
        ceiling(33.f,z+6.f+.002f,42.f,z+9.f,soffit);
        ceiling(33.f,z+3.f-.002f,36.f-.002f,z+6.f+.002f,soffit);
        ceiling(39.f+.002f,z+3.f-.002f,42.f,z+6.f+.002f,soffit);
        ceiling(36.f,z+3.f,39.f,z+6.f,Tall);
        if (IsTiled(hall))
        {
            // Original EdgeExhibits holds these cells in Plate then restores these dry supports outside the plate.
            for (int bay:HeldBayColumns)
            {
                const float x=bay*Cell;
                box({x,-.2f,z+6.f},{x+Cell,0.f,z+9.f},h.floor,false);
                box({x,-.2f,z+6.f},{x+Cell,0.f,z+7.5f},h.floor,true,false);
                ceiling(x,z+6.f,x+Cell,z+9.f,Tall);
            }
        }
        return out;
    }

    inline Bodies Physical(Hall hall)
    {
        Bodies out;
        for (const auto& op:Build(hall)) std::visit(PhysicsEdgeActor{out},op);
        for (const auto& b:LowerRoomAndHeld(hall))
            if (b.solid) out.push_back(b.shape);
        return out;
    }

    inline std::optional<float> Support(const Bodies& boxes,float x,float z,float from)
    {
        std::optional<float> hit;
        for (const auto& b:boxes)
        {
            if (b.up.y<.7071f) continue;
            const auto right=Cross(b.up,b.forward),face=b.centre+b.up*(b.size.y*.5f);
            const Point p{x-face.x,0.f,z-face.z};
            const float lift=-(b.up.x*p.x+b.up.z*p.z)/b.up.y;
            const auto top=p+Up*lift;
            if (face.y+lift>from+1e-4f || std::abs(Dot(top,right))>b.size.x*.5f+1e-5f ||
                std::abs(Dot(top,b.forward))>b.size.z*.5f+1e-5f) continue;
            const float y=face.y+lift;
            if (!hit||y>*hit) hit=y;
        }
        return hit;
    }

    inline bool Blocked(const Bodies& bodies,Point origin,Point direction,float limit)
    {
        for (const auto& b:bodies)
        {
            const Point axes[]={Cross(b.up,b.forward),b.up,b.forward};
            const float ext[]={b.size.x*.5f,b.size.y*.5f,b.size.z*.5f};
            const auto p=origin-b.centre;
            float low=0.f,high=limit;
            for (int i=0;i<3;++i)
            {
                const float along=Dot(direction,axes[i]),local=Dot(p,axes[i]);
                if (std::abs(along)<1e-6f)
                {
                    if (std::abs(local)>ext[i]) { low=1.f;high=0.f;break; }
                    continue;
                }
                const float first=(-ext[i]-local)/along,last=(ext[i]-local)/along;
                low=std::max(low,std::min(first,last));
                high=std::min(high,std::max(first,last));
            }
            if (low<=high) return true;
        }
        return false;
    }
}