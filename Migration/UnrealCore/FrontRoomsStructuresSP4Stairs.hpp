#pragma once

#include <array>
#include <cmath>
#include <initializer_list>

// SP4, FrontRoomsStructuresOffice.cs BuildSlot/BuildCore at 58356626.
// Coordinates are district-relative Unity metres (X right, Y up, Z north).
namespace frontrooms::structures::sp4
{
struct V
{
    float x, y, z;
    constexpr V operator+(V b) const { return {x+b.x, y+b.y, z+b.z}; }
    constexpr V operator-(V b) const { return {x-b.x, y-b.y, z-b.z}; }
    constexpr V operator*(float s) const { return {x*s, y*s, z*s}; }
};
inline float Length(V v) { return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z); }
constexpr V Cross(V a, V b)
{
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
constexpr float Dot(V a, V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline constexpr V Site{384.f,0.f,-768.f}, Up{0.f,1.f,0.f}, Right{1.f,0.f,0.f};
inline constexpr float S1=3.9f, S2=7.8f, L2=10.7f, GuardHeight=1.07f;

enum class Finish { Wall, Carpet, Ceiling, Slab, NosingToday, PaintedMetal, GlassToday, BandToday, Stainless };
enum class Guard { Glass, Rail, RakingGlass };
enum class Profile { Today, New };
enum class Route { Slot, Core };
enum class SweepSection { AbrasiveNosing, GlassShoe, GlassCap };
struct Shell { float ceiling, floor; };
struct Box { V lo, hi; Finish finish; bool solid=true; };
struct Prism { V a,b; float bottom,top,thickness; Finish finish; bool solid; };
struct AxisBox
{
    V center, size, forward, up;
    // Unity Mesh.Box: width, height, length are the box's local X, Y, Z.
};
struct BevelBox { AxisBox pose; Finish finish; };
struct Sweep { V a,b; SweepSection section; };
struct Pane { V a,b; float height, depth, floorY, alpha, dust; };
struct Opening { float from,to,sill,head; };
struct Wall
{
    V a,b;
    float floor, head;
    std::array<Opening,3> openings{};
    int count=0;
};
struct Rail { V a,b; Guard guard; };
struct Flight { V foot,direction; float width; int count; bool solidBase; float rise=.15f,going=.30f; };
struct Spot { const char* name; V position; float outer,inner,intensity,range; bool view; V fixture; };
struct Troffer { V position; bool view, office; float scale, range; };
struct PlateCells { int i0,j0,i1,j1; float floor,ceiling; };
struct PlateCrossing { float floor; int i,j; char side; float from,to; };
struct Stop { int ordinal; V feet, target; float pitchLimit; };

inline AxisBox Between(V a, V b, float width, float height, V up=Up)
{
    const V delta=b-a;
    const float distance=Length(delta);
    const V forward=delta*(1.f/distance);
    const V right=Cross(up,forward);
    return {(a+b)*.5f,{width,height,distance},forward,Cross(forward,right)*(1.f/Length(right))};
}

template<class Emit>
void Build(Route route, Emit&& out)
{
    out(Shell{L2,0.f});
    if (route==Route::Slot)
    {
        out(Wall{{3.f,0.f,18.f},{12.f,0.f,18.f},0.f,S1-.05f});
        out(Flight{{3.f,0.f,18.98f},Right,1.8f,12,true});
        out(Box{{6.3f,0.f,18.08f},{8.1f,1.8f,19.88f},Finish::Slab});
        out(Flight{{8.1f,1.8f,18.98f},Right,1.8f,14,true});
        out(Box{{8.1f,0.f,18.08f},{12.f,1.8f,19.88f},Finish::Slab});
        out(Rail{{3.f,.15f,19.92f},{6.3f,1.8f,19.92f},Guard::RakingGlass});
        out(Rail{{6.3f,1.8f,19.92f},{8.1f,1.8f,19.92f},Guard::Glass});
        out(Rail{{8.1f,1.95f,19.92f},{12.f,S1,19.92f},Guard::RakingGlass});
        out(Shell{L2,S1});
        out(Flight{{15.f,S1,23.02f},Right*-1.f,1.8f,12,false});
        out(Box{{9.9f,5.7f-.2f,22.12f},{11.7f,5.7f,23.92f},Finish::Slab});
        out(Flight{{9.9f,5.7f,23.02f},Right*-1.f,1.8f,14,false});
        out(Rail{{15.f,S1+.15f,22.08f},{11.7f,5.7f,22.08f},Guard::RakingGlass});
        out(Rail{{9.9f,5.7f,22.08f},{11.7f,5.7f,22.08f},Guard::Glass});
        out(Rail{{9.9f,5.85f,22.08f},{6.f,S2,22.08f},Guard::RakingGlass});
        for (V point : {V{1.5f,2.6f,19.5f},V{7.2f,4.4f,19.f},V{15.f,6.6f,21.f},
            V{10.8f,8.3f,23.f},V{1.5f,10.4f,22.f}})
            out(Spot{"slot landing",point,120.f,80.f,2.4f,7.f,true,{.3f,.3f,.08f}});
        return;
    }

    const std::array<Opening,3> doors{{{18.1f,19.1f,0.f,2.1f},
        {18.1f,19.1f,S1,S1+2.1f},{18.1f,19.1f,S2,S2+2.1f}}};
    out(Wall{{18.f,0.f,18.f},{24.f,0.f,18.f},0.f,L2+.16f,doors,3});
    out(Wall{{18.f,0.f,21.f},{24.f,0.f,21.f},0.f,L2+.16f});
    out(Wall{{18.f,0.f,18.f},{18.f,0.f,21.f},0.f,L2+.16f});
    out(Wall{{24.f,0.f,18.f},{24.f,0.f,21.f},0.f,L2+.16f});
    out(Box{{18.f,-.05f,18.f},{24.f,0.f,21.f},Finish::Carpet});
    out(Box{{18.f,L2,18.f},{24.f,L2+.16f,21.f},Finish::Ceiling});
    for (float floor : {0.f,S1})
    {
        const float upper=floor+S1, landing=floor+1.95f;
        out(Flight{{19.2f,floor,18.73f},Right,1.3f,13,false});
        out(Box{{22.8f,landing-.2f,18.08f},{23.92f,landing,20.92f},Finish::Slab});
        out(Flight{{22.8f,landing,20.27f},Right*-1.f,1.3f,13,false});
        const bool topStorey=floor==S1;
        out(Prism{{19.2f,0.f,19.5f},{22.8f,0.f,19.5f},floor,
            topStorey?upper+GuardHeight:upper-.2f,.1f,Finish::Wall,true});
        out(Box{{18.08f,upper-.2f,18.08f},{19.2f,upper,20.92f},Finish::Slab});
        if (topStorey)
            out(Rail{{19.2f,upper,18.08f},{19.2f,upper,19.45f},Guard::Rail});
    }
    for (float floor : {0.f,S1,S2})
    {
        out(Spot{"core landing",{18.6f,floor+2.6f,19.5f},140.f,100.f,1.6f,5.f,false,{.4f,.4f,.08f}});
        if (floor<S2)
            out(Spot{"core half landing",{23.4f,floor+1.95f+2.4f,19.5f},140.f,100.f,1.4f,5.f,false,{.4f,.4f,.08f}});
    }
}

// The portions owned by BuildF0, BuildF1 and BuildF2, not BuildSlot.
// Plate crossings trim the adjacent guard, not an opening in a full wall.
template<class Emit>
void SlotConnections(Emit&& out)
{
    out(PlateCells{0,6,5,7,0.f,L2});
    for (int i=0;i<=5;++i)
        for (int j=6;j<=7;++j)
            out(Troffer{{3.f*i+1.5f,L2,3.f*j+1.5f+.30f},true,true,3.f,20.f});
    out(PlateCells{4,6,5,6,S1,L2});
    out(PlateCells{5,7,5,7,S1,L2});
    out(PlateCrossing{S1,4,6,'W',.05f,1.9f});
    out(PlateCrossing{S1,5,7,'W',1.1f,2.95f});
    out(Box{{12.f,S1-.30f,18.f},{18.f,S1-.05f,21.f},Finish::Slab});
    out(Box{{15.f,S1-.30f,21.f},{18.f,S1-.05f,24.f},Finish::Slab});
    out(PlateCells{0,6,0,6,S2,L2});
    out(PlateCells{0,7,1,7,S2,L2});
    out(PlateCrossing{S2,1,7,'E',1.1f,2.95f});
    out(Box{{0.f,S2-.30f,21.f},{6.f,S2-.05f,24.f},Finish::Slab});
    out(Box{{0.f,S2-.30f,18.f},{3.f,S2-.05f,21.f},Finish::Slab});
}

inline constexpr std::array<Stop,2> StairStops{{
    {11,{1.5f,0.f,20.9f},{15.f,6.f,20.9f},30.f},
    {15,{18.6f,0.f,18.7f},{22.8f,2.9f,18.73f},45.f}
}};

// Expanded from Unity Flight / FlightNew. The solid walkable shape is a single
// oriented box on the nosing line in both profiles. All tread parts are render-only.
inline V RampStart(Flight f) { return f.foot-f.direction*f.going; }
inline V RampEnd(Flight f) { return f.foot+f.direction*((f.count-1)*f.going)+Up*(f.count*f.rise); }
inline AxisBox FlightCollider(Flight f)
{
    auto result=Between(RampStart(f),RampEnd(f),f.width,.30f);
    result.center=result.center-result.up*.15f;
    return result;
}

template<class Emit>
void FlightVisuals(Flight f, Profile profile, Emit&& out)
{
    V foot=f.foot;
    foot.y=0.f;
    const V side{f.direction.z,0.f,-f.direction.x};
    for (int k=1;k<=f.count;++k)
    {
        const float y=f.foot.y+k*f.rise;
        const V a=foot+f.direction*((k-1)*f.going);
        if (k<f.count)
        {
            const V b=foot+f.direction*(k*f.going);
            const float bottom=f.solidBase?f.foot.y:y-f.rise-(profile==Profile::Today?.2f:0.f);
            out(Prism{a,b,bottom,y,f.width,Finish::Slab,false});
        }
        if (profile==Profile::Today)
            out(Prism{a,a+f.direction*.05f,y-.025f,y+.003f,f.width+.002f,Finish::NosingToday,false});
        else
        {
            const V center=a+Up*y;
            const V off=side*(f.width*.5f+.001f);
            out(Sweep{center-off,center+off,SweepSection::AbrasiveNosing});
        }
    }
    const V end=foot+f.direction*((f.count-1)*f.going);
    out(Prism{end+f.direction*.001f,end+f.direction*.021f,f.foot.y+(f.count-1)*f.rise,
        f.foot.y+f.count*f.rise-.002f,f.width,Finish::Slab,false});
    if (profile==Profile::New && !f.solidBase)
    {
        const V endWaist=end+Up*(f.foot.y+(f.count-1)*f.rise);
        auto waist=Between(f.foot,endWaist,f.width-.004f,.15f);
        waist.center=waist.center-waist.up*.075f;
        out(BevelBox{waist,Finish::Slab});
    }
}

inline AxisBox GuardCollider(Rail rail)
{
    // SlopedGlass raises the centre in world Y before LookRotation tilts the collision box.
    return Between(rail.a+Up*(GuardHeight*.5f),rail.b+Up*(GuardHeight*.5f),
        rail.guard==Guard::Rail?.05f:.06f,GuardHeight);
}

template<class Emit>
void RakingGlassVisuals(Rail rail, Emit&& out)
{
    const V flat{rail.b.x-rail.a.x,0.f,rail.b.z-rail.a.z};
    const float run=Length(flat);
    if (run<.05f) return;
    out(Sweep{rail.a,rail.b,SweepSection::GlassShoe});
    constexpr float capY=GuardHeight-.038f;
    out(Sweep{rail.a+Up*capY,rail.b+Up*capY,SweepSection::GlassCap});
    const int count=static_cast<int>(std::ceil(run/1.52f));
    const float length=(run-(count-1)*.006f)/count;
    const V dir=flat*(1.f/run);
    const float rise=(rail.b.y-rail.a.y)/run;
    for (int i=0;i<count;++i)
    {
        const float start=i*(length+.006f);
        V a=rail.a+dir*start, b=rail.a+dir*(start+length);
        a.y=rail.a.y+rise*start+.025f;
        b.y=a.y+rise*length;
        out(Pane{a,b,capY+.018f-.025f,.012f,std::fmin(rail.a.y,rail.b.y),.15f,.08f});
    }
}

// SP4 only uses full walls or rectangular stacked apertures at a common plan interval.
template<class Emit>
void WallCollision(Wall wall, Emit&& out)
{
    const auto piece=[&](V a,V b,float bottom,float top)
    {
        V delta=Up*((bottom+top)*.5f);
        out(Between(a+delta,b+delta,.16f,top-bottom));
    };
    if (!wall.count)
    {
        piece(wall.a,wall.b,wall.floor,wall.head);
        return;
    }
    const V a{wall.openings[0].from,0.f,wall.a.z};
    const V b{wall.openings[0].to,0.f,wall.a.z};
    piece(wall.a,a,wall.floor,wall.head);
    float bottom=wall.floor;
    for (int i=0;i<wall.count;++i)
    {
        const auto& hole=wall.openings[i];
        if (hole.sill>bottom+.001f)
            piece(a,b,bottom,hole.sill);
        bottom=hole.head;
    }
    piece(a,b,bottom,wall.head);
    piece(b,wall.b,wall.floor,wall.head);
}
}
