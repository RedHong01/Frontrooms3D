#pragma once

#include "FrontRoomsStructuresSP3Flight.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace frontrooms::migration::structures_sp3::spiral {

inline constexpr float Pi = 3.14159265358979323846f;
inline constexpr float Deg = Pi / 180.f;
inline constexpr float RadiusIn = .12f, RadiusOut = 1.25f, Start = 128.f, Step = 23.f, Rise = .18f;
inline constexpr float TreadThickness = .20f, GuardHeight = 1.07f, OuterRibbon = .025f;
inline constexpr float CentreX = 34.5f, CentreZ = 4.5f;
inline constexpr int Risers = 15;

enum class Finish { Carpet, PaintedMetal };
struct UV { float u, v; };
struct AngleHeight { float angle, height; };
struct Face {
    std::array<Point,4> vertices;
    Point normal;
    Finish finish;
    std::array<UV,4> texels{};
    bool usesArcUV = false;
};
struct RotatedBox {
    Point center;
    Point forward;
    double width, height, length;
};
struct Plan {
    std::vector<Face> art;
    std::vector<std::array<Point,4>> walk;
    std::vector<RotatedBox> collision;
};

inline constexpr Box Landing{{3360,250,490},{3450,270,600}};
inline constexpr std::array<GuardSlope,2> LandingGlass{{
    {{3368,270,490},{3368,270,595}},
    {{3360,270,498},{3442,270,498}},
}};
inline constexpr std::array<Box,2> RelayBlockers{{
    {{3360,0,490},{3460,240,600}},
    {{3360,270,490},{3450,510,600}},
}};

inline Point Polar(float radius, float angle, float height)
{
    const float radians=angle*Deg;
    return {100.*(CentreX+radius*std::cos(radians)),100.*height,100.*(CentreZ+radius*std::sin(radians))};
}

inline Point Radial(float angle)
{
    const float radians=angle*Deg;
    return {std::cos(radians),0.,std::sin(radians)};
}

inline Point Tangent(float angle)
{
    const auto r=Radial(angle);
    return {-r.z,0.,r.x};
}

inline float Lerp(float a,float b,float t)
{
    return a + (b-a)*t;
}

inline int Segments(float a,float b,float maxAngle)
{
    return std::max(1,static_cast<int>(std::ceil(std::abs(b-a)/maxAngle)));
}

inline float TileFit(float radius)
{
    if (radius < .001f) return 1.f;
    const float circumference=2.f*Pi*radius;
    return std::max(1.f,std::round(circumference/.15f))*.15f/circumference;
}

inline void SlabFaces(Plan& plan,float inner,float outer,float a,float b,float low,float high,Finish finish)
{
    const Point up{0,1,0};
    plan.art.push_back({{Polar(inner,a,high),Polar(inner,b,high),Polar(outer,b,high),Polar(outer,a,high)},up,finish});
    plan.art.push_back({{Polar(inner,a,low),Polar(inner,b,low),Polar(outer,b,low),Polar(outer,a,low)},up*-1.,finish});
}

inline Face Band(float radius,float a,float b,float lowA,float lowB,float highA,float highB,Point normal,Finish finish,
    float from, float to)
{
    return {{Polar(radius,a,lowA),Polar(radius,b,lowB),Polar(radius,b,highB),Polar(radius,a,highA)},normal,finish,
        {{{from,lowA},{to,lowB},{to,highB},{from,highA}}},true};
}

inline void RadialEnd(Plan& plan,float inner,float outer,float angle,float low,float high,Point normal,Finish finish)
{
    const auto a=Polar(inner,angle,low), b=Polar(outer,angle,low);
    const float span=float(std::hypot(b.x-a.x,b.z-a.z)*.01);
    plan.art.push_back({{a,b,Polar(outer,angle,high),Polar(inner,angle,high)},normal,finish,
        {{{0,low},{span,low},{span,high},{0,high}}},true});
}
 
inline UV Texel(const Face& face,std::size_t index)
{
    if (face.usesArcUV) return face.texels[index];
    const auto p=face.vertices[index], n=face.normal;
    const float x=float(p.x*.01)-384.f, y=float(p.y*.01), z=float(p.z*.01)-768.f;
    const auto ax=std::abs(n.x), ay=std::abs(n.y), az=std::abs(n.z);
    if (ax>=ay && ax>=az) return {z,y};
    if (ay>=ax && ay>=az) return {x,z};
    return {x,y};
}

// Solid native contact boxes preserve the original 30-degree component
// segmentation of the visible steel newel and the wider invisible post.
inline void Ring(Plan& plan,float radius,float high,bool visible)
{
    const int count=Segments(-180.f,180.f,30.f);
    const float factor=TileFit(radius);
    for (int k=0;k<count;++k) {
        const float a=-180.f + 360.f*k/count;
        const float b=-180.f + 360.f*(k+1)/count;
        const float mid=(a+b)*.5f;
        if (visible) {
            if (k==0) RadialEnd(plan,0,radius,a,0,high,Tangent(a)*-1.,Finish::PaintedMetal);
            plan.art.push_back(Band(radius,a,b,0,0,high,high,Radial(mid),Finish::PaintedMetal,
                a*Deg*radius*factor,b*Deg*radius*factor));
            SlabFaces(plan,0,radius,a,b,0,high,Finish::PaintedMetal);
        }
        const float chord=2.f*radius*std::sin((b-a)*.5f*Deg)+.02f;
        plan.collision.push_back({Polar(radius*.5f,mid,high*.5f),Tangent(mid),100.*radius,100.*high,100.*chord});
    }
    if (visible) RadialEnd(plan,0,radius,180,0,high,Tangent(180),Finish::PaintedMetal);
}

inline void Tread(Plan& plan,float from,float to,float top)
{
    const float bottom=top-TreadThickness;
    const int count=Segments(from,to,6.f);
    const float curveFit=TileFit(RadiusOut);
    for (int k=0;k<count;++k) {
        const float a=from+(to-from)*k/count, b=from+(to-from)*(k+1)/count;
        const auto normal=Radial((a+b)*.5f);
        SlabFaces(plan,RadiusIn,RadiusOut,a,b,bottom,top,Finish::Carpet);
        plan.art.push_back(Band(RadiusOut,a,b,bottom,bottom,top,top,normal,Finish::Carpet,
            a*Deg*RadiusOut*curveFit,b*Deg*RadiusOut*curveFit));
        plan.art.push_back({{Polar(RadiusIn,a,bottom),Polar(RadiusIn,b,bottom),Polar(RadiusIn,b,top),Polar(RadiusIn,a,top)},
            normal*-1.,Finish::Carpet});
        if (k==0) RadialEnd(plan,RadiusIn,RadiusOut,a,bottom,top,Tangent(a)*-1.,Finish::Carpet);
        if (k==count-1) RadialEnd(plan,RadiusIn,RadiusOut,b,bottom,top,Tangent(b),Finish::Carpet);
    }
}

inline void Ribbon(Plan& plan,AngleHeight start,AngleHeight end)
{
    const int count=Segments(start.angle,end.angle,6.f);
    const float r1=RadiusOut+OuterRibbon;
    const Point up{0,1,0};
    for (int k=0;k<count;++k) {
        const float fa=float(k)/count, fb=float(k+1)/count;
        const float a=Lerp(start.angle,end.angle,fa), b=Lerp(start.angle,end.angle,fb);
        const float low=Lerp(start.height,end.height,fa), high=Lerp(start.height,end.height,fb);
        const float mid=(a+b)*.5f;
        const auto radial=Radial(mid);
        const float ua=a*Deg*r1, ub=b*Deg*r1;
        plan.art.push_back(Band(r1,a,b,low-.3f,high-.3f,low+GuardHeight,high+GuardHeight,radial,Finish::PaintedMetal,ua,ub));
        plan.art.push_back(Band(RadiusOut,a,b,low-.3f,high-.3f,low+GuardHeight,high+GuardHeight,radial*-1.,Finish::PaintedMetal,ua,ub));
        const auto A=Polar(RadiusOut,a,0), B=Polar(RadiusOut,b,0);
        const auto C=Polar(r1,b,0), D=Polar(r1,a,0);
        plan.art.push_back({{A+up*(100.*(low+GuardHeight)),B+up*(100.*(high+GuardHeight)),
            C+up*(100.*(high+GuardHeight)),D+up*(100.*(low+GuardHeight))},up,Finish::PaintedMetal});
        plan.art.push_back({{A+up*(100.*(low-.3f)),B+up*(100.*(high-.3f)),
            C+up*(100.*(high-.3f)),D+up*(100.*(low-.3f))},up*-1.,Finish::PaintedMetal});
        const auto delta=C-D;
        const double chord=std::sqrt(delta.x*delta.x+delta.z*delta.z)+2.;
        plan.collision.push_back({Polar((RadiusOut+r1)*.5f,mid,(low+high)*.5f+(GuardHeight-.3f)*.5f),
            Tangent(mid),5.,100.*(GuardHeight+.3f+std::abs(high-low)),chord});
    }
}

inline Plan Make()
{
    Plan plan;
    Ring(plan,.12f,3.7f,true);
    Ring(plan,.32f,2.7f,false);
    std::array<AngleHeight,Risers+1> ramp{};
    std::array<AngleHeight,Risers> rail{};
    ramp[0]={Start-Step*.5f,0};
    rail[0]={Start,0};
    float angle=Start;
    for (int k=0;k<Risers-1;++k) {
        const float top=(k+1)*Rise;
        Tread(plan,angle,angle+Step,top);
        ramp[k+1]={angle+Step*.5f,top};
        if (k>0) rail[k]={angle,top};
        angle+=Step;
    }
    ramp.back()={angle+Step*.5f,Risers*Rise};
    rail.back()={angle,Risers*Rise};
    for (std::size_t k=0;k+1<ramp.size();++k) {
        const auto s=ramp[k], e=ramp[k+1];
        const int count=Segments(s.angle,e.angle,6.f);
        for (int q=0;q<count;++q) {
            const float fa=float(q)/count, fb=float(q+1)/count;
            const float a=Lerp(s.angle,e.angle,fa), b=Lerp(s.angle,e.angle,fb);
            const float low=Lerp(s.height,e.height,fa), high=Lerp(s.height,e.height,fb);
            const Point ia=Polar(RadiusIn+.01f,a,low), ib=Polar(RadiusIn+.01f,b,high);
            const Point oa=Polar(RadiusOut-.01f,a,low), ob=Polar(RadiusOut-.01f,b,high);
            // This increasing-angle sector already faces up under source SolidQuad.
            plan.walk.push_back({ia,ib,ob,oa});
        }
    }
    for (std::size_t k=0;k+1<rail.size();++k) Ribbon(plan,rail[k],rail[k+1]);
    return plan;
}

} // namespace frontrooms::migration::structures_sp3::spiral
