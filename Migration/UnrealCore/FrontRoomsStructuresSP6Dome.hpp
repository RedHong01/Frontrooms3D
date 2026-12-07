#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace frontrooms::migration::sp6_dome
{
    struct Vec3
    {
        float x{},y{},z{};
        constexpr Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
        constexpr Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
        constexpr Vec3 operator-() const { return {-x,-y,-z}; }
        constexpr Vec3 operator*(float scale) const { return {x*scale,y*scale,z*scale}; }
        constexpr Vec3 operator/(float scale) const { return {x/scale,y/scale,z/scale}; }
    };

    constexpr float Degrees = 3.14159265358979323846f / 180.f;
    constexpr Vec3 Site{1152.f,0.f,-768.f};
    constexpr Vec3 Up{0.f,1.f,0.f}, Ahead{0.f,0.f,1.f}, East{1.f,0.f,0.f};
    constexpr float Deck = -1.8f, Gallery = 1.2f, Basin = -3.f, Lid = 3.6f, Guard = 1.07f;
    constexpr float Eye = 1.62f, PlayerHeight = 1.75f, RelayHeight = 2.05f, Radius = .30f;
    constexpr float TeleportLift = .02f, FailsafeY = Basin - 3.f;
    constexpr Vec3 SpiralAxis{6.f,0.f,39.f};
    constexpr float SpiralInner = .8f, SpiralOuter = 2.1f, SpiralRise = 3.f/18.f;
    constexpr float SpiralStart = 112.f, SpiralStep = 14.58f;

    constexpr float Dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
    constexpr Vec3 Cross(Vec3 a, Vec3 b)
    {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
    inline float Length(Vec3 a) { return std::sqrt(Dot(a,a)); }
    inline Vec3 Normal(Vec3 a)
    {
        const float length = Length(a);
        return length > 1e-5f ? a/length : Vec3{};
    }
    inline float Lerp(float a,float b,float f) { return a + (b-a)*f; }

    enum class Finish { Tile, Cap, Coping, Tread, Riser, Nosing };
    struct Box { Vec3 centre,size,forward=Ahead,up=Up; };
    struct DrawBox { Box shape; Finish finish; std::optional<Finish> top; };
    struct Quad { std::array<Vec3,4> corners; };
    struct DrawFace { Quad shape; Vec3 normal; Finish finish; };
    struct SpiralTread { float a,b,top,riserFoot; };
    struct RelayBlocker { Vec3 first,second; };
    struct Stop { int index; Vec3 floor; float yaw,pitch; };
    struct Plan
    {
        std::vector<Box> collisionBoxes;
        std::vector<Quad> solidQuads;
        std::vector<DrawBox> boxes;
        std::vector<DrawFace> faces;
        std::vector<SpiralTread> treads;
        std::array<RelayBlocker,2> relay{{
            {{4.6f,Deck,39.4f},{6.1f,Deck+2.6f,41.2f}},
            {{6.8f,Gallery,40.2f},{8.1f,Gallery+2.6f,42.f}}
        }};
    };

    inline Stop LookAt(int index,Vec3 floor,Vec3 aim)
    {
        const Vec3 world = Site + floor;
        const Vec3 d = (Site + aim) - (world + Up*Eye);
        const float flat2 = d.x*d.x+d.z*d.z;
        const float flat = std::sqrt(flat2);
        return {index,world-Site,flat2 > 1e-6f ? std::atan2(d.x,d.z)/Degrees : 0.f,
            flat > 1e-3f ? std::clamp(-std::atan2(d.y,flat)/Degrees,-30.f,30.f) : 0.f};
    }

    inline std::array<Stop,3> Stops()
    {
        return {LookAt(5,{5.5f,Gallery,46.8f},{1.5f,-1.83f,43.5f}),
            LookAt(6,{1.5f,Deck,38.6f},{1.5f,1.2f,43.5f}),
            LookAt(7,{-1.4f,Deck,37.6f},{0.f,-1.f,48.f})};
    }

    inline Vec3 Polar(Vec3 centre,float radius,float angle,float y)
    {
        const float a = angle*Degrees;
        return {centre.x+std::cos(a)*radius,y,centre.z+std::sin(a)*radius};
    }

    namespace detail
    {
        constexpr float CapThick = .045f;
        struct Sample { float angle,height; };

        template<class Emit>
        void ArcSegments(const std::vector<Sample>& samples,Emit&& out)
        {
            for (size_t k=0;k+1<samples.size();++k)
            {
                const auto [a,y] = samples[k];
                const auto [b,h] = samples[k+1];
                if (std::abs(b-a)<1e-3f) continue;
                const int count = std::max(1,int(std::ceil(std::abs(b-a)/6.f)));
                for (int i=0;i<count;++i)
                {
                    const float u=float(i)/count,v=float(i+1)/count;
                    out(Sample{Lerp(a,b,u),Lerp(y,h,u)},Sample{Lerp(a,b,v),Lerp(y,h,v)});
                }
            }
        }

        struct Builder
        {
            Plan plan;

            void AxisBox(float x0,float y0,float z0,float x1,float y1,float z1,bool collision=true,Finish finish=Finish::Tile,bool draw=true)
            {
                const Vec3 lo{x0,y0,z0},hi{x1,y1,z1};
                const Box shape{(lo+hi)*.5f,hi-lo};
                if (collision) plan.collisionBoxes.push_back(shape);
                if (draw) plan.boxes.push_back({shape,finish,{}});
            }

            void Prism(Vec3 a,Vec3 b,float bottom,float top,float width,bool collision=true,Finish finish=Finish::Tile,bool draw=true)
            {
                const Vec3 v{b.x-a.x,0.f,b.z-a.z};
                const float length = Length(v);
                if (top-bottom < 1e-3f || length < 1e-3f) return;
                const Box shape{{(a.x+b.x)*.5f,(bottom+top)*.5f,(a.z+b.z)*.5f},{width,top-bottom,length},v/length};
                if (collision) plan.collisionBoxes.push_back(shape);
                if (draw) plan.boxes.push_back({shape,finish,{}});
            }

            void WallX(float z,float x0,float x1,float bottom,float top,float opening0,float opening1,float sill,float head)
            {
                // This hall's north wall has one rectangular Grotto opening. WallRun cuts it into four height intervals.
                Prism({x0,0,z},{opening0,0,z},bottom,top,.3f);
                Prism({opening0,0,z},{opening1,0,z},bottom,sill,.3f);
                Prism({opening0,0,z},{opening1,0,z},head,top,.3f);
                Prism({opening1,0,z},{x1,0,z},bottom,top,.3f);
            }

            void Block(float x0,float z0,float x1,float z1,float top,float bottom)
            {
                AxisBox(x0,bottom,z0,x1,top,z1);
            }

            void Slab(float x0,float z0,float x1,float z1,float top,float thick)
            {
                Block(x0,z0,x1,z1,top,top-thick);
            }

            void TileGuard(Vec3 a,Vec3 b,float floor)
            {
                Prism(a,b,floor,floor+Guard,.2f,true,Finish::Tile,false);
                Prism(a,b,floor,floor+Guard-CapThick,.2f,false);
                Prism(a,b,floor+Guard-CapThick,floor+Guard,.2f,false,Finish::Cap);
            }

            void Rake(Vec3 a,Vec3 b,float floor)
            {
                const Vec3 direction=Normal(Vec3{b.x-a.x,0.f,b.z-a.z});
                const Vec3 side{direction.z,0.f,-direction.x};
                const Vec3 slope=Normal(b-a);
                Vec3 up=Cross(slope,side);
                if (up.y<0.f) up=-up;
                plan.collisionBoxes.push_back({(a+b)*.5f+Up*(Guard*.5f),{.2f,Guard*std::max(.2f,up.y),Length(a-b)},slope,up});
                const Vec3 h=side*.1f;
                const Vec3 start{a.x,floor,a.z},end{b.x,floor,b.z};
                const Vec3 topA=a+Up*Guard,topB=b+Up*Guard;
                Face(start+h,end+h,topB+h-Up*CapThick,topA+h-Up*CapThick,side,Finish::Tile);
                Face(start-h,end-h,topB-h-Up*CapThick,topA-h-Up*CapThick,-side,Finish::Tile);
                Face(start+h,start-h,topA-h,topA+h,-direction,Finish::Tile);
                Face(end+h,end-h,topB-h,topB+h,direction,Finish::Tile);
                Cap(topA,topB,h,side);
            }

            void Cap(Vec3 a,Vec3 b,Vec3 half,Vec3 side)
            {
                Face(a+half,b+half,b-half,a-half,Up,Finish::Cap);
                Face(a+half,b+half,b+half-Up*CapThick,a+half-Up*CapThick,side,Finish::Cap);
                Face(a-half,b-half,b-half-Up*CapThick,a-half-Up*CapThick,-side,Finish::Cap);
            }

            void Face(Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 normal,Finish finish)
            {
                plan.faces.push_back({{{a,b,c,d}},normal,finish});
            }

            void Solid(Vec3 a,Vec3 b,Vec3 c,Vec3 d)
            {
                if (Dot(Cross(b-a,d-a),Up)<0.f) std::swap(b,d);
                plan.solidQuads.push_back({{a,b,c,d}});
            }

            void Flight(Vec3 foot,Vec3 dir,float width,int count,float rise,float step)
            {
                const Vec3 side{dir.z,0.f,-dir.x};
                for (int k=1;k<count;++k)
                {
                    const float top=foot.y+k*rise;
                    const Vec3 a=foot+dir*((k-1)*step), b=foot+dir*(k*step);
                    Prism(a,b,foot.y,top,width,false,Finish::Tile);
                    plan.boxes.back().top=Finish::Tread;
                    Prism(a,a+dir*.05f,top-.025f,top+.003f,width,false,Finish::Nosing);
                }
                const Vec3 end=foot+dir*((count-1)*step);
                Prism(end+dir*.001f,end+dir*.021f,foot.y+(count-1)*rise,foot.y+count*rise-.002f,width,false,Finish::Riser);
                Prism(end,end+dir*.05f,foot.y+count*rise-.025f,foot.y+count*rise+.003f,width,false,Finish::Nosing);
                const Vec3 start=foot-dir*step;
                const Vec3 hi=end+Up*(count*rise);
                const Vec3 along=hi-start,slope=Normal(along);
                Vec3 up=Cross(slope,side);
                if (up.y<0.f) up=-up;
                plan.collisionBoxes.push_back({(start+hi)*.5f-up*.15f,{width,.3f,Length(along)},slope,up});
            }

            void StepRun(Vec3 edge,Vec3 up,float width,float low,float high)
            {
                const int count=std::max(1,int(std::nearbyint((high-low)/.15f)));
                Vec3 foot=edge-up*((count-1)*.3f);
                foot.y=low;
                Flight(foot,up,width,count,(high-low)/count,.3f);
            }

            void Coping(Vec3 a,Vec3 b) { Prism(a,b,Deck-.08f,Deck+.03f,.32f,true,Finish::Coping); }

            void Spiral(bool bIncludeLegacyTreadSkin=true)
            {
                std::vector<Sample> ramp{{SpiralStart-SpiralStep*.5f,Deck}},nosing{{SpiralStart,Deck}};
                float a=SpiralStart;
                for (int k=0;k<17;++k)
                {
                    const float b=a+SpiralStep,top=Deck+(k+1)*SpiralRise;
                    plan.treads.push_back({a,b,top,k==0?Deck:top-SpiralRise});
                    if (k>0) nosing.push_back({a,top});
                    ramp.push_back({a+SpiralStep*.5f,top});
                    a=b;
                }
                nosing.push_back({a,Deck+18*SpiralRise});
                ramp.push_back({a+SpiralStep*.5f,Deck+18*SpiralRise});
                ArcSegments(ramp,[&](Sample A,Sample B)
                {
                    Solid(Polar(SpiralAxis,SpiralInner+.01f,A.angle,A.height),Polar(SpiralAxis,SpiralInner+.01f,B.angle,B.height),
                        Polar(SpiralAxis,SpiralOuter-.01f,B.angle,B.height),Polar(SpiralAxis,SpiralOuter-.01f,A.angle,A.height));
                });
                const auto ribbon=[&](float r0,float r1)
                {
                    ArcSegments(nosing,[&](Sample A,Sample B)
                    {
                        const float mid=(A.angle+B.angle)*.5f,rad=mid*Degrees;
                        const auto I=Polar(SpiralAxis,r0,A.angle,A.height),J=Polar(SpiralAxis,r0,B.angle,B.height);
                        const auto K=Polar(SpiralAxis,r1,B.angle,B.height),L=Polar(SpiralAxis,r1,A.angle,A.height);
                        const Vec3 radial{std::cos(rad),0.f,std::sin(rad)};
                        const Vec3 tangent{-std::sin(rad),0.f,std::cos(rad)};
                        const float chord=Length(Polar(SpiralAxis,r1,B.angle,0.f)-Polar(SpiralAxis,r1,A.angle,0.f))+.02f;
                        plan.collisionBoxes.push_back({Polar(SpiralAxis,(r0+r1)*.5f,mid,(A.height+B.height)*.5f+(Guard-.3f)*.5f),
                            {std::max(.05f,r1-r0),Guard+.3f+std::abs(B.height-A.height),chord},tangent,Up});
                        if (!bIncludeLegacyTreadSkin) return;
                        Face(L-Up*.3f,K-Up*.3f,K+Up*(Guard-CapThick),L+Up*(Guard-CapThick),radial,Finish::Tile);
                        Face(I-Up*.3f,J-Up*.3f,J+Up*(Guard-CapThick),I+Up*(Guard-CapThick),-radial,Finish::Tile);
                        Face(I+Up*Guard,J+Up*Guard,K+Up*Guard,L+Up*Guard,Up,Finish::Cap);
                    });
                };
                ribbon(SpiralOuter,SpiralOuter+.08f);
                ribbon(SpiralInner-.08f,SpiralInner);
            }
        };
    }

    inline Plan Build(bool bIncludeLegacyTreadSkin=true)
    {
        detail::Builder b;
        // FrontRoomsStructuresPoolTerrain.BuildDomeHall, fixed original authored cells.
        b.Block(-3.f,36.f,0.f,45.f,Deck,Basin-.1f);
        b.Block(0.f,36.f,3.f,39.f,Deck,Basin-.1f);
        b.Block(3.f,36.f,9.f,42.f,Deck,Basin-.1f);
        b.Block(6.f,42.f,9.f,48.f,Deck,Basin-.1f);
        b.Slab(0.f,39.f,3.f,48.f,Basin,.25f);
        b.Slab(3.f,42.f,6.f,48.f,Basin,.25f);
        b.Slab(-3.f,45.f,0.f,48.f,Basin,.25f);
        b.StepRun({1.5f,0.f,39.f},-Ahead,3.f,Basin,Deck);
        b.StepRun({-.9f,0.f,45.f},-Ahead,1.2f,Basin,Deck);
        b.Coping({0.f,0.f,41.1f},{0.f,0.f,45.f});
        b.Coping({3.f,0.f,42.f},{6.f,0.f,42.f});
        b.Coping({6.f,0.f,42.f},{6.f,0.f,48.f});
        b.Coping({-3.f,0.f,45.f},{-1.5f,0.f,45.f});
        b.Slab(3.f,42.f,9.f,45.f,Gallery,.2f);
        b.Slab(-3.f,45.f,9.f,48.f,Gallery,.2f);
        b.TileGuard({3.1f,0.f,42.1f},{3.1f,0.f,45.1f},Gallery);
        b.TileGuard({-1.8f,0.f,45.1f},{3.1f,0.f,45.1f},Gallery);
        b.TileGuard({3.f,0.f,42.1f},{6.8f,0.f,42.1f},Gallery);
        b.TileGuard({8.1f,0.f,42.1f},{8.9f,0.f,42.1f},Gallery);
        b.Flight({-2.4f,Deck,38.4f},Ahead,1.2f,10,.15f,.3f);
        b.Block(-3.f,41.1f,-1.8f,42.3f,-.3f,Deck);
        b.Flight({-2.4f,-.3f,42.3f},Ahead,1.2f,10,.15f,.3f);
        b.AxisBox(-3.f,Deck,42.3f,-1.8f,-.3f,45.f);
        b.Rake({-1.7f,Deck+.15f,38.4f},{-1.7f,-.3f,41.1f},Deck);
        b.AxisBox(-1.8f,Deck,41.1f,-1.6f,-.3f+Guard,42.3f);
        b.Rake({-1.7f,-.15f,42.3f},{-1.7f,Gallery,45.f},Deck);
        b.Prism({-3.f,0.f,36.f},{-3.f,0.f,48.15f},Basin-.1f,Lid+.2f,.3f);
        b.WallX(48.f,-3.15f,9.15f,Basin-.1f,Lid+.2f,-1.5f,1.5f,Basin,Basin+2.4f);
        b.Prism({9.f,0.f,42.f},{9.f,0.f,48.f},Basin-.1f,Lid+.2f,.3f);
        // BuildB4M: 17 physical treads over 18 risers and two tile ribbons.
        b.Spiral(bIncludeLegacyTreadSkin);
        b.Slab(6.8f,39.f,8.1f,42.f,Gallery,.2f);
        b.TileGuard({6.75f,0.f,39.1f},{6.75f,0.f,42.1f},Gallery);
        b.TileGuard({8.15f,0.f,39.f},{8.15f,0.f,42.1f},Gallery);
        return b.plan;
    }

    inline std::optional<float> FloorAt(const Plan& plan,float x,float z,float start)
    {
        std::optional<float> best;
        auto record=[&](float y){ if (y<=start+1e-4f && (!best || y>*best)) best=y; };
        for (const auto& shape:plan.collisionBoxes)
        {
            const Vec3 right=Normal(Cross(shape.up,shape.forward));
            const Vec3 f=Normal(shape.forward);
            if (shape.up.y<.7071f) continue;
            const Vec3 centre=shape.centre+shape.up*(shape.size.y*.5f);
            const Vec3 delta{x-centre.x,0.f,z-centre.z};
            const float lift=-(shape.up.x*delta.x+shape.up.z*delta.z)/shape.up.y;
            const Vec3 d=delta+Up*lift;
            if (std::abs(Dot(d,right))<=shape.size.x*.5f+1e-5f && std::abs(Dot(d,f))<=shape.size.z*.5f+1e-5f)
                record(centre.y+lift);
        }
        const auto tri=[&](Vec3 a,Vec3 b,Vec3 c)
        {
            const Vec3 v=b-a,w=c-a,p{x-a.x,0.f,z-a.z};
            const float det=v.x*w.z-v.z*w.x;
            if (std::abs(det)<1e-6f) return;
            const float u=(p.x*w.z-p.z*w.x)/det,vv=(v.x*p.z-v.z*p.x)/det;
            if (u>=-1e-4f && vv>=-1e-4f && u+vv<=1.f+1e-4f) record(a.y+u*v.y+vv*w.y);
        };
        for (const auto& q:plan.solidQuads)
        {
            const auto& p=q.corners;
            tri(p[0],p[1],p[2]);
            tri(p[0],p[2],p[3]);
        }
        return best;
    }
}