#pragma once

#include "FrontRoomsRunLightLeavesLivingHead.hpp"
#include <map>
#include <span>
#include <vector>

namespace frontrooms::migration::run_recede::light_leaves::living
{
    inline constexpr float SideFace=1.418f;
    inline constexpr float SideBed=.195f,SideShadow=.23f,SideDepth=.19f;
    inline constexpr float SkinStart=.09f,SkinEnd=42.f,SkinTop=2.9f,Course=.2f,Bond=.4f;
    inline constexpr Point SourceSite{1921.5f,0,-768.f};

    struct Pin { float side,z0,z1,y0,y1; };
    struct Bounds
    {
        Point min,max,center,size;
        bool longShell=false,head=false,originalBlocks=false,band=false,ownedByTreatment=false,hasMaterial=true,enabled=true;
        int queue=2000;
    };

    inline bool HideStockFinish(const Bounds& r,Point site=SourceSite)
    {
        const float across=std::abs(r.center.x-site.x);
        return r.longShell && r.enabled && across>=SideFace-.12f && across<=SideFace+.25f && r.size.y>=.6f && r.size.x<=.3f;
    }

    inline std::vector<Pin> FixturePins(std::span<const Bounds> bounds,Point site=SourceSite)
    {
        std::vector<Pin> pins;
        for(const auto& r:bounds)
        {
            if((r.longShell && (r.size.y>=.3f || std::abs(r.center.x-site.x)<SideFace-.30f)) ||
                r.head || r.originalBlocks || r.band || r.ownedByTreatment || !r.hasMaterial || r.queue>=2450)continue;
            const Point lo{r.min.x-site.x,r.min.y-site.y,r.min.z-site.z};
            const Point hi{r.max.x-site.x,r.max.y-site.y,r.max.z-site.z};
            if(hi.z<SkinStart-.1f || lo.z>SkinEnd+.1f || lo.y>SkinTop || hi.y<.05f)continue;
            for(float side:{-1.f,1.f})
            {
                const bool near=side>0.f?hi.x>=SideFace-.30f && lo.x<=SideFace+.05f:
                    lo.x<=-(SideFace-.30f) && hi.x>=-(SideFace+.05f);
                if(near)pins.push_back({side,lo.z-.03f,hi.z+.03f,lo.y-.03f,hi.y+.03f});
            }
        }
        return pins;
    }

    struct SideBrick
    {
        Point seat;
        float width,height,u,v,side;
        float hz,zeta,out,slide,rise,yaw,pitch,roll,phase,jitter;
        bool pinned;
        std::vector<int> below;
    };

    struct SkinBacking { Point center,size; float side; bool castsOnly; };

    inline std::array<SkinBacking,4> Backing()
    {
        constexpr float along=.5f*(SkinStart+SkinEnd),height=.5f*SkinTop;
        constexpr float extent=SkinEnd-SkinStart;
        return {{
            {{-(SideFace+SideBed),height,along},{0,SkinTop,extent},-1,false},
            {{-(SideFace+SideShadow+.02f),height,along},{.04f,SkinTop,extent},-1,true},
            {{SideFace+SideBed,height,along},{0,SkinTop,extent},1,false},
            {{SideFace+SideShadow+.02f,height,along},{.04f,SkinTop,extent},1,true}
        }};
    }

    inline long CourseKey(float side,float bottom)
    {
        return (side>0.f?100000L:0L)+static_cast<long>(std::nearbyint(bottom*1000.f));
    }

    inline std::vector<SideBrick> Skin(std::span<const Pin> pins,Point site=SourceSite)
    {
        std::vector<SideBrick> bricks;
        for(float side:{-1.f,1.f})
        {
            const int c0=static_cast<int>(std::floor(site.y/Course+1e-4f));
            const int c1=static_cast<int>(std::ceil((site.y+SkinTop)/Course-1e-4f));
            for(int course=c0;course<c1;++course)
            {
                const float y0=std::max(0.f,static_cast<float>(course)*Course-site.y);
                const float y1=std::min(SkinTop,static_cast<float>(course+1)*Course-site.y);
                const float h=y1-y0;
                if(h<.03f)continue;
                const float phase=((course%2)+2)%2==1?Bond*.5f:0.f;
                const float lo=site.z+SkinStart,hi=site.z+SkinEnd;
                const float first=std::floor((lo-phase)/Bond);
                for(int k=0;k<1000;++k)
                {
                    const float joint=(first+static_cast<float>(k))*Bond+phase;
                    if(joint>hi-.001f)break;
                    const float a=std::max(lo,joint), b=std::min(hi,joint+Bond);
                    const float w=b-a;
                    if(w<.03f)continue;
                    const float zc=(a+b)*.5f,y=(y0+y1)*.5f,z=zc-site.z;
                    const float f1=Field(z*.9f+side*31.f,y*1.4f);
                    const float f2=Field(z*.55f+17.f+side*7.f,y*.8f+3.f);
                    const float f3=Field(z*1.7f+5.f,y*2.3f+side*11.f);
                    const float f4=Field(z*1.2f+59.f,y*1.9f+side*17.f);
                    const float f5=Field(z*.7f+83.f+side*5.f,y*1.1f+29.f);
                    const float belly=Unit(1.f-std::abs(y-1.4f)/1.6f);
                    const float o=Unit(1.25f*f1-.1f);
                    float jitter=.15f*(2.f*Field(z*1.3f+41.f,y*2.1f+side*13.f)-1.f);
                    if(Hash(z*1.9f+side,y*4.7f,17)<.12f)jitter-=Lerp(.06f,.14f,Hash(z,y+side,19));
                    const bool pin=y-.5f*h<.05f ||
                        std::any_of(pins.begin(),pins.end(),[&](const Pin& p)
                        {
                            return p.side==side && p.z1>z-.5f*w && p.z0<z+.5f*w && p.y1>y-.5f*h && p.y0<y+.5f*h;
                        });
                    bricks.push_back({{side*SideFace,y,z},w,h,side>0.f?zc:-zc,site.y+y,side,
                        Lerp(1.4f,1.9f,f2),Lerp(.55f,.65f,f3),Lerp(.02f,.22f,o*o*o)*Lerp(.55f,1.f,belly),
                        Lerp(.02f,.08f,f4),.03f*(2.f*f5-1.f),9.f*(2.f*f2-1.f),
                        7.f*(2.f*f3-1.f),6.f*(2.f*f4-1.f),6.2831853f*f5,jitter,pin,{}});
                }
            }
        }
        std::map<long,std::vector<int>> byCourse;
        for(int i=0;i<static_cast<int>(bricks.size());++i)
        {
            const auto& b=bricks[i];
            byCourse[CourseKey(b.side,b.seat.y-.5f*b.height)].push_back(i);
        }
        for(auto& b:bricks)
        {
            const auto found=byCourse.find(CourseKey(b.side,b.seat.y-.5f*b.height-Course));
            if(found==byCourse.end())continue;
            for(int j:found->second)
                if(std::abs(bricks[j].seat.z-b.seat.z)<.5f*b.width+.5f*bricks[j].width-.01f)b.below.push_back(j);
        }
        return bricks;
    }

    inline float WalkerSpeed(Point previous,Point current,Point push,float dt)
    {
        if(dt<=1e-5f)return 0.f;
        const Point velocity{(current.x-previous.x)/dt,(current.y-previous.y)/dt,(current.z-previous.z)/dt};
        if(velocity.x*velocity.x+velocity.y*velocity.y+velocity.z*velocity.z>=400.f)return 0.f;
        const float ownX=(current.x-previous.x-push.x)/dt;
        const float ownZ=(current.z-previous.z-push.z)/dt;
        return std::sqrt(ownX*ownX+ownZ*ownZ);
    }

    struct SkinFrame
    {
        float now,delta,clock,line,headSpeed,walkSpeed;
        Point feet,eye;
        bool headMoving,reduced;
    };

    struct SkinRead
    {
        Pose pose;
        float loose=-1.f,home=-1.f;
        bool awake=false,shadow=false;
    };

    struct SideDrive
    {
        Spring out,slide,rise,pitch,yaw,roll;
        float loose=-1.f,home=-1.f,from=-1.f,shiver=0.f;
        bool awake=false,shadow=false;
    };

    class Sides
    {
    public:
        explicit Sides(std::vector<SideBrick> bricks):bricks_(std::move(bricks)),drives_(bricks_.size()) {}
        void Arm(bool sees)
        {
            sees_=sees;
            tripped_=calm_=false;
            tell_=landClock_=-1.f;
            std::fill(drives_.begin(),drives_.end(),SideDrive{});
        }
        void Trip(float from,float speed,float rest,float finalLine)
        {
            front_=from;
            frontSpeed_=std::max(.1f,speed);
            rest_=rest;
            final_=finalLine;
            tripped_=true;
            calm_=false;
            tell_=landClock_=-1.f;
            for(auto& s:drives_)s.loose=s.home=s.from=-1.f;
        }
        void Tell(float now,float clock,float land)
        {
            tell_=now;
            landClock_=land>=0.f?clock+(land-now):-1.f;
        }
        void Calm() { calm_=true; }
        const std::vector<SideBrick>& GetBricks() const { return bricks_; }
        bool IsAwake(std::size_t index) const { return drives_[index].awake; }

        void Advance(const SkinFrame& f)
        {
            if(f.reduced && tripped_)Calm();
            const float dt=std::clamp(f.delta,1e-4f,.05f);
            const float headFace=f.line-.08f;
            const float reach=f.headMoving?Unit(f.headSpeed/8.f):0.f;
            const bool live=tripped_ && !calm_;
            const bool sees=sees_ && live,breathe=sees && f.walkSpeed<.4f;
            const float before=f.now-std::floor(f.now/5.f)*5.f;
            const float breath=before<2.f?Smooth(before/2.f):1.f-Smooth((before-2.f)/3.f);
            const bool shiverOn=tell_>=0.f && f.now-tell_<.32f && !calm_;
            for(std::size_t j=0;j<bricks_.size();++j)
            {
                const auto& b=bricks_[j];
                auto& s=drives_[j];
                if(b.pinned)continue;
                const float z=b.seat.z;
                float u=0,slide=0,rise=0,pitch=0,yaw=0,roll=0;
                bool homing=false;
                if(live)
                {
                    if(s.loose<0.f && z>=front_-.6f && z<headFace+.2f)
                    {
                        const float at=std::max(0.f,z-front_)/frontSpeed_+b.jitter;
                        if(f.clock>=at-.08f)s.loose=at;
                    }
                    if(s.loose>=0.f && s.home<0.f)
                    {
                        const bool called=(landClock_>=0.f && f.clock>=landClock_+std::max(0.f,final_-z)/8.f+.5f*b.jitter) ||
                            f.clock-s.loose>9.f;
                        if(called && BelowHome(b))s.home=f.clock;
                    }
                    homing=s.home>=0.f;
                    if(s.loose>=0.f && !homing)
                    {
                        const float since=f.clock-s.loose;
                        if(since<0.f)u=-.015f*Sin(Pi*Unit((since+.08f)/.08f));
                        else
                        {
                            const float h1=Sin(6.2831853f*.13f*f.now+b.phase);
                            const float h2=Sin(6.2831853f*.27f*f.now+1.7f*b.phase);
                            u=b.out+.005f*(.6f*h1+.4f*h2);
                            slide=b.slide;
                            rise=b.rise+.005f*.6f*h2;
                            pitch=b.pitch+.8f*h1;
                            yaw=b.yaw+.8f*h2;
                            roll=b.roll;
                        }
                    }
                    if(reach>0.f && !homing)
                    {
                        const float d=headFace-z;
                        if(d>-.2f && d<.5f+3.f*1.2f)
                        {
                            const float g=std::exp(-Square((d-.5f)/1.2f))*reach;
                            slide+=.12f*g;u+=.06f*g;yaw+=b.side*8.f*g;
                        }
                    }
                    if(sees)
                    {
                        const float off=std::abs(b.seat.x-f.feet.x);
                        const float dz=z-f.feet.z;
                        const float bow=std::exp(-Square((dz-4.f)/1.8f))*std::exp(-std::max(0.f,off-.5f)/.9f)*Unit(f.walkSpeed/2.5f);
                        if(bow>.002f)
                        {
                            u-=.10f*bow;
                            yaw+=-b.side*(dz>=0.f?1.f:-1.f)*6.f*bow;
                        }
                        if(breathe)
                        {
                            const float de=std::sqrt(Square(f.eye.x-b.seat.x)+Square(f.eye.y-b.seat.y)+Square(f.eye.z-z));
                            const float near=std::exp(-Square(de/1.3f));
                            if(near>.01f)u+=.02f*near*breath;
                        }
                    }
                    if(std::abs(z-f.eye.z)<1.5f)
                    {
                        const float room=std::abs(b.seat.x-f.eye.x)-.5f;
                        if(u>room)u=std::max(0.f,room);
                    }
                    if(std::abs(z-f.line)<.14f && u>.016f)u=.016f;
                }
                const bool quiet=std::abs(u)+std::abs(slide)+std::abs(rise)<1e-5f &&
                    std::abs(pitch)+std::abs(yaw)+std::abs(roll)<1e-3f;
                const bool still=PositionSum(s)<2e-5f && SpeedSum(s)<2e-4f &&
                    TurnSum(s)<.005f && TurnSpeed(s)<.05f;
                float shiver=0.f;
                if(shiverOn)
                {
                    const float near=Unit(1.f-std::abs(z-rest_)/5.f);
                    if(near>0.f)
                    {
                        const float elapsed=Unit((f.now-tell_)/.32f);
                        shiver=.0016f*near*Sin(Pi*elapsed)*(2.f*Field(f.now*17.f+z*2.3f,b.seat.y*3.1f+b.side*7.f)-1.f);
                    }
                }
                if(quiet && still && std::abs(shiver)<1e-6f)
                {
                    if(s.awake)
                    {
                        s.out=s.slide=s.rise=s.pitch=s.yaw=s.roll={};
                        s.shiver=0.f;
                        s.awake=s.shadow=false;
                    }
                    continue;
                }
                s.awake=true;s.shiver=shiver;
                float hz=b.hz,zeta=b.zeta;
                if(calm_){hz=1.6f;zeta=1.f;}
                else if(homing)
                {
                    const float left=PositionSum(s);
                    if(s.from<0.f)s.from=std::max(.01f,left);
                    const bool near=left<.02f;
                    hz=near?2.5f:1.5f;
                    zeta=near?.58f:.85f;
                }
                s.out.Follow(u,hz,zeta,dt);
                s.slide.Follow(slide,hz,zeta,dt);
                s.rise.Follow(rise,hz,zeta,dt);
                s.pitch.Follow(pitch,hz*.8f,zeta,dt);
                s.yaw.Follow(yaw,hz*.8f,zeta,dt);
                s.roll.Follow(roll,hz*.8f,zeta,dt);
                s.out.position=std::clamp(s.out.position,-.12f,.24f);
                s.shadow=std::abs(s.out.position)>.006f || TurnSum(s)>2.f;
            }
        }

        SkinRead Sample(std::size_t index) const
        {
            const auto& b=bricks_[index];
            const auto& s=drives_[index];
            const auto rot=AxisAngle(-b.side*90.f,{0,1,0}) * (AxisAngle(s.yaw.position,{0,1,0}) *
                AxisAngle(s.pitch.position,{1,0,0}) * AxisAngle(s.roll.position,{0,0,1}));
            return {{{b.seat.x-b.side*(s.out.position+s.shiver),b.seat.y+s.rise.position,b.seat.z+s.slide.position},rot},
                s.loose,s.home,s.awake,s.shadow};
        }

    private:
        static float Square(float x) { return x*x; }
        static float PositionSum(const SideDrive& s)
        { return std::abs(s.out.position)+std::abs(s.slide.position)+std::abs(s.rise.position); }
        static float SpeedSum(const SideDrive& s)
        { return std::abs(s.out.velocity)+std::abs(s.slide.velocity)+std::abs(s.rise.velocity); }
        static float TurnSum(const SideDrive& s)
        { return std::abs(s.pitch.position)+std::abs(s.yaw.position)+std::abs(s.roll.position); }
        static float TurnSpeed(const SideDrive& s)
        { return std::abs(s.pitch.velocity)+std::abs(s.yaw.velocity)+std::abs(s.roll.velocity); }
        bool BelowHome(const SideBrick& b) const
        {
            for(int j:b.below)
            {
                const auto& s=drives_[j];
                if(bricks_[j].pinned || s.loose<0.f)continue;
                if(s.home<0.f || s.from<0.f || PositionSum(s)>(1.f-.6f)*s.from)return false;
            }
            return true;
        }

        std::vector<SideBrick> bricks_;
        std::vector<SideDrive> drives_;
        bool sees_=false,tripped_=false,calm_=false;
        float front_=0,frontSpeed_=12.f,rest_=27.f,final_=42.f,tell_=-1.f,landClock_=-1.f;
    };
}
