#pragma once

#include "FrontRoomsRunLightLeavesBody.hpp"
#include "FrontRoomsLampPerlin.hpp"

namespace frontrooms::migration::run_recede::light_leaves::living
{
    using body::AxisAngle;
    using body::Lerp;
    using body::Pose;
    using body::Sin;

    struct Brick
    {
        float x,y,halfW,halfH,lift,tilt,depth,turn,spreadX,spreadY,hz,zeta,radial,stagger;
        Point tiltAxis,turnAxis;
        std::array<int,4> below;
        int count;
        float u,v;
    };

    inline constexpr Brick Geometry[]={
#include "FrontRoomsRunLightLeavesLivingHeadData.inl"
    };

    struct Vertex { float x,y,z,nx,ny,nz,u,v; };
    struct BrickMesh
    {
        Vertex vertices[24];
        int indices[36];
        static constexpr int PaintIndices=6;
        static constexpr int CoreIndices=30;
    };
    enum class Plane { Face,Top,Side };
    constexpr BrickMesh MakeMesh(const Brick& block)
    {
        BrickMesh mesh{};
        const float w=block.halfW,h=block.halfH,d=.156f*.5f;
        const auto quad=[&](int side,Point normal,std::array<Point,4> points,Plane plane,float u)
        {
            const int first=side*4;
            for(int i=0;i<4;++i)
            {
                const auto& p=points[i];
                const float along=plane==Plane::Side?p.z:p.x;
                const float up=plane==Plane::Top?p.z:p.y;
                mesh.vertices[first+i]={p.x,p.y,p.z,normal.x,normal.y,normal.z,u+along,block.v+up};
            }
            constexpr int corners[]={0,1,2,0,2,3};
            for(int i=0;i<6;++i) mesh.indices[side*6+i]=first+corners[i];
        };
        quad(0,{0,0,1},{{{-w,-h,d},{w,-h,d},{w,h,d},{-w,h,d}}},Plane::Face,block.u);
        quad(1,{0,1,0},{{{-w,h,-d},{-w,h,d},{w,h,d},{w,h,-d}}},Plane::Top,block.u);
        quad(2,{0,-1,0},{{{w,-h,-d},{w,-h,d},{-w,-h,d},{-w,-h,-d}}},Plane::Top,block.u);
        quad(3,{1,0,0},{{{w,h,-d},{w,h,d},{w,-h,d},{w,-h,-d}}},Plane::Side,block.u);
        quad(4,{-1,0,0},{{{-w,-h,-d},{-w,-h,d},{-w,h,d},{-w,h,-d}}},Plane::Side,block.u);
        quad(5,{0,0,-1},{{{w,-h,-d},{-w,-h,-d},{-w,h,-d},{w,h,-d}}},Plane::Face,block.u+1.3f);
        return mesh;
    }

    inline constexpr auto Meshes=[]
    {
        std::array<BrickMesh,std::size(Geometry)> meshes{};
        for(std::size_t i=0;i<meshes.size();++i) meshes[i]=MakeMesh(Geometry[i]);
        return meshes;
    }();

    inline float Field(float x,float y) { return Unit(lamps::UnityPerlin(x+1000.f,y+1000.f)); }
    inline float Hash(float x,float y,int slot)
    {
        const float h=Sin(x*12.9898f+y*78.233f+static_cast<float>(slot)*37.719f)*43758.547f;
        return h-std::floor(h);
    }

    struct Spring
    {
        float position=0,velocity=0,prior=0;
        void Follow(float target,float hz,float zeta,float dt,float force=0,float feed=0)
        {
            hz=std::max(.05f,hz);
            const float w=2.f*Pi*hz;
            const float k1=zeta/(Pi*hz);
            const float k2=1.f/(w*w);
            const float k3=feed*zeta/w;
            const float rate=(target-prior)/dt;
            prior=target;
            const float stable=std::max(k2,std::max(dt*dt*.5f+dt*k1*.5f,dt*k1));
            position+=dt*velocity;
            velocity+=dt*((target+k3*rate-position-k1*velocity)/stable+force);
        }
    };

    struct Drive
    {
        Spring lift,x,y,z,turn;
        float liftAt=0,seatAt=-1,from=-1,tilt=0;
    };

    class Head
    {
    public:
        Head()
        {
            for(std::size_t index=0;index<states_.size();++index) states_[index].liftAt=Geometry[index].radial;
        }
        void Hide()
        {
            visible_=false;
            calm_=-1.f;
        }

        void Tell(float now,float travel,float brake,float hide,bool reduced)
        {
            if(reduced) return;
            visible_=true;
            seatsPlanned_=false;
            tell_=now;
            travel_=travel;
            brake_=brake;
            hide_=hide;
            calm_=-1.f;
            for(std::size_t i=0;i<states_.size();++i)
            {
                auto& s=states_[i];
                const auto& b=Geometry[i];
                float jitter=.08f*(2.f*Field(b.x*2.1f+5.f,b.y*2.1f+9.f)-1.f);
                if(Hash(b.x*2.3f,b.y*3.1f,23)<.12f) jitter-=Lerp(.06f,.14f,Hash(b.x,b.y,29))*.6f;
                const float at=s.liftAt;  // Unity retains this array when a second run reuses the cloud.
                s={};
                s.liftAt=now+.32f*Unit(at)+jitter;
            }
        }

        void Calm(float now)
        {
            if(visible_ && calm_<0.f) calm_=now;
        }

        void Advance(float now,float dt,float head,float acceleration,bool reduced)
        {
            line_=head;
            if(!visible_) return;
            if(reduced) Calm(now);
            dt=std::clamp(dt,1.e-4f,.05f);
            if(brake_>=0.f && !seatsPlanned_ && now>=brake_-.5f) PlanSeats();
            if(seatsPlanned_) GateSeats(now);
            const float inertia=calm_<0.f?acceleration:0.f;
            const bool allHome=seatsPlanned_ && hide_>=0.f && now>=hide_ &&
                std::all_of(states_.begin(),states_.end(),[](const Drive& s){return s.seatAt>=0.f;});
            for(std::size_t i=0;i<states_.size();++i)
            {
                auto& s=states_[i];
                const auto& b=Geometry[i];
                const bool seating=(s.seatAt>=0.f && now>=s.seatAt) || calm_>=0.f;
                const float liftTarget=seating?0.f:now>=s.liftAt?1.f:now>=s.liftAt-.08f?-.18f:0.f;
                // Source uses the previous tilt-target lane here, not the position or a separate filter.
                s.lift.Follow(liftTarget,2.8f,.55f,dt);
                const float from=travel_+.35f*b.radial;
                const float k=!seating && travel_>=0.f && now>=from?Smooth((now-from)/(.5f*b.stagger)):0.f;
                float tx=0,ty=0,tz=0,tb=0;
                if(k>0)
                {
                    const float fx=.045f*(1.2f*Field(b.x/1.1f+now*.28f,b.y/1.1f+13.f)+
                        .8f*Field(b.x/1.9f+71.f,b.y/1.9f+now*.13f)-1.f);
                    const float fy=.045f*.7f*(1.2f*Field(b.x/1.1f+29.f,b.y/1.1f+now*.28f)+
                        .8f*Field(b.x/1.9f+now*.13f,b.y/1.9f+83.f)-1.f);
                    const float fz=.045f*1.6f*(1.2f*Field(b.x/1.1f+now*.28f*.8f+47.f,b.y/1.1f+now*.28f*.6f)+
                        .8f*Field(b.x/1.9f+now*.13f+97.f,b.y/1.9f+5.f)-1.f);
                    tx=(b.spreadX+fx)*k;
                    ty=(b.spreadY+fy)*k;
                    tz=(b.depth+fz)*k;
                    tb=(b.turn+3.f*(2.f*Field(b.x+now*.28f,b.y+61.f)-1.f))*k;
                }
                float hz=b.hz,zeta=b.zeta,turnZeta=b.zeta;
                if(calm_>=0.f)
                {
                    hz=1.6f;
                    zeta=turnZeta=1.f;
                }
                else if(seating)
                {
                    const bool near=Distance(s)<.03f;
                    hz=near?2.5f:1.6f;
                    zeta=near?.58f:.85f;
                    turnZeta=.55f;
                    if(s.from<0.f) s.from=std::max(.01f,Distance(s)+b.lift*std::abs(s.lift.position));
                }
                s.x.Follow(tx,hz,zeta,dt);
                s.y.Follow(ty,hz,zeta,dt);
                s.z.Follow(tz,hz,zeta,dt,-inertia*(seating?.3f:1.f));
                s.turn.Follow(tb,hz,turnZeta,dt);
                s.tilt=b.tilt*Unit(s.lift.position);
            }
            if((calm_>=0.f && now>=calm_+1.2f) || (allHome && Settled())) visible_=false;
        }

        bool Visible() const { return visible_; }
        float SeatAt(std::size_t i) const { return states_[i].seatAt; }
        Pose Sample(std::size_t i,float now) const
        {
            const auto& b=Geometry[i];
            const auto& s=states_[i];
            float x=b.x+s.x.position;
            float y=b.y+s.y.position+b.lift*s.lift.position;
            float z=line_+s.z.position-.01f*Unit(s.lift.position);
            if(tell_>=0.f && now-tell_<.32f && calm_<0.f)
            {
                const float u=(now-tell_)/.32f;
                z-=.0016f*Sin(Pi*Unit(u))*(2.f*Field(now*17.f+b.x*2.3f,b.y*3.1f)-1.f);
            }
            const float out=Unit(std::abs(s.z.position)/.15f);
            if(out>0.f && std::abs(x)<.71f+b.halfW && y<2.35f+b.halfH)
            {
                const float px=.71f+b.halfW-std::abs(x);
                const float py=2.35f+b.halfH-y;
                if(px<=py) x=(b.x<0.f?-1.f:1.f)*(std::abs(x)+px*out);
                else y+=py*out;
            }
            x=std::clamp(x,-(1.38f-b.halfW),1.38f-b.halfW);
            y=std::clamp(y,b.halfH+.005f,2.86f-b.halfH);
            const bool seated=s.seatAt>=0.f && now>=s.seatAt;
            return {{x,y,z},AxisAngle(seated?0.f:s.tilt,b.tiltAxis) *
                AxisAngle(s.turn.position,b.turnAxis)*AxisAngle(180.f,{0,1,0})};
        }

    private:
        static float Distance(const Drive& s) { return std::abs(s.z.position)+std::abs(s.x.position)+std::abs(s.y.position); }

        void PlanSeats()
        {
            seatsPlanned_=true;
            for(std::size_t i=0;i<states_.size();++i)
            {
                auto& s=states_[i];
                const auto& b=Geometry[i];
                s.from=-1.f;
                if(b.count!=0) continue;
                const float jamb=std::max(0.f,std::abs(b.x)-.56f);
                s.seatAt=brake_+.05f+.09f*jamb/.4f+.02f*(2.f*Hash(b.x,b.y,41)-1.f);
            }
        }

        void GateSeats(float now)
        {
            for(std::size_t i=0;i<states_.size();++i)
            {
                auto& s=states_[i];
                const auto& b=Geometry[i];
                if(s.seatAt>=0.f) continue;
                bool ready=true;
                for(int j=0;j<b.count;++j)
                {
                    const int prior=b.below[j];
                    const auto& lower=states_[prior];
                    if(lower.seatAt<0.f || now<lower.seatAt || lower.from<0.f ||
                        Distance(lower)+Geometry[prior].lift*std::abs(lower.lift.position)>(1.f-.6f)*lower.from)
                    {
                        ready=false;
                        break;
                    }
                }
                if(ready) s.seatAt=now+Lerp(.02f,.06f,Field(b.x*1.7f+71.f,b.y*1.9f+3.f));
            }
        }

        bool Settled() const
        {
            return std::all_of(states_.begin(),states_.end(),[](const Drive& s)
            {
                return std::abs(s.z.position)<=.002f && std::abs(s.z.velocity)<=.02f &&
                    std::abs(s.x.position)<=.002f && std::abs(s.y.position)<=.002f &&
                    std::abs(s.turn.position)<=.3f && s.lift.position<=.05f;
            });
        }

        std::array<Drive,std::size(Geometry)> states_{};
        bool visible_=false,seatsPlanned_=false;
        float tell_=-1,travel_=-1,brake_=-1,hide_=-1,calm_=-1,line_=27.f;
    };
}
