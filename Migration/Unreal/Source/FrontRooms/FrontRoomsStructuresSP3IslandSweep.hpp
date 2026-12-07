#pragma once

#include "FrontRoomsStructuresSP3Islands.hpp"
#include <span>

namespace frontrooms::migration::structures_sp3::islands {

struct UV {double x,y;};
struct Quad {std::array<Point,4> corners;Point normal;std::array<UV,4> uv;};
inline double Dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline double Length(Point a){return std::sqrt(Dot(a,a));}
inline Point Normalized(Point a){return a*(1./Length(a));}
inline Point Side(Point direction){return {direction.z,0,-direction.x};}
inline double Dist(UV a,UV b){return std::hypot(a.x-b.x,a.y-b.y);}
inline constexpr Point UnityDistrictSite{-38400,0,-76800};
inline constexpr std::array CoatedBeamSection{
    UV{-20.3,-41.9},UV{-2.3,-41.9},UV{-2.3,-39.02},UV{-8.98,-39.02},UV{-8.98,-2.88},
    UV{-2.3,-2.88},UV{-2.3,0},UV{-20.3,0},UV{-20.3,-2.88},UV{-13.62,-2.88},UV{-13.62,-39.02},UV{-20.3,-39.02}
};
inline constexpr std::array PourStopSection{UV{-4.8,-23.6},UV{.2,-23.6},UV{.2,0}};
inline constexpr std::array IslandAngleSection{UV{-2.22,0},UV{0,0},UV{0,2.22}};

// The original G5.8 profiles are plumb, hard-edged, uncapped, and use horizontal
// paths. Retain the common miter location and each face's own texture station.
inline std::vector<Quad> Sweep(std::span<const Point> path,std::span<const UV> section,bool closed,int strip)
{
    const std::size_t faces=section.size()-(closed?0:1);
    std::vector<Point> tangent, side;
    std::vector<double> along(path.size()), perimeter(faces+1);
    for(std::size_t i=1;i<path.size();++i) {
        const Point delta=path[i]-path[i-1];
        const double size=Length(delta);
        tangent.push_back(delta*(1./size));
        side.push_back(Side(tangent.back()));
        along[i]=along[i-1]+size;
    }
    for(std::size_t p=0;p<faces;++p)
        perimeter[p+1]=perimeter[p]+Dist(section[p],section[(p+1)%section.size()]);
    const double u0=Dot(UnityDistrictSite+path.front(),tangent.front())/100.;
    const double v0=strip<0?0.:1.-(strip+1)/16.+1.5/1024.;
    const double v1=strip<0?perimeter.back()/100.:1.-strip/16.-1.5/1024.;
    const auto at=[&](std::size_t k,std::size_t segment,UV q) {
        const Point current=path[k];
        const std::size_t previous=k==0?0:k-1;
        const auto offset=current+side[previous]*q.x+Point{0,q.y,0};
        if(k==0||k==path.size()-1) return std::pair{offset,u0+along[k]/100.};
        const Point in=tangent[previous], out=tangent[k];
        const Point bis=Normalized(in+out);
        const Point point=offset+in*(Dot(current-offset,bis)/Dot(in,bis));
        const double correction=Dot(in,out)<.98?Dot(point-current,tangent[segment]):0.;
        return std::pair{point,u0+(along[k]+correction)/100.};
    };
    std::vector<Quad> result;
    for(std::size_t k=0;k<tangent.size();++k) {
        for(std::size_t edge=0;edge<faces;++edge) {
            const auto low=section[edge], high=section[(edge+1)%section.size()];
            const auto [p,uP]=at(k,k,low);
            const auto [q,uQ]=at(k+1,k,low);
            const auto [r,uR]=at(k+1,k,high);
            const auto [s,uS]=at(k,k,high);
            const double vLow=v0+(v1-v0)*(perimeter[edge]/perimeter.back());
            const double vHigh=v0+(v1-v0)*(perimeter[edge+1]/perimeter.back());
            const Point normal=Normalized(side[k]*(high.y-low.y)+Point{0,low.x-high.x,0});
            result.push_back({{p,q,r,s},normal,{{{uP,vLow},{uQ,vLow},{uR,vHigh},{uS,vHigh}}}});
        }
    }
    return result;
}

inline std::array<Point,6> BeamPath(const Run& loop)
{
    const auto height=[&](Point p){p.y=loop.floor-25.;return p;};
    const Point middle=height((loop.path[0]+loop.path[1])*.5);
    return {middle,height(loop.path[1]),height(loop.path[2]),height(loop.path[3]),height(loop.path[0]),middle};
}

inline std::array<Point,6> GridAnglePath(Rect rect)
{
    const double x0=rect.x0-.10,x1=rect.x1+.10,z0=rect.z0-.10,z1=rect.z1+.10,zmid=(rect.z0+rect.z1)*.5,y=PatchLid-.10;
    return {{{x0,y,zmid},{x0,y,z0},{x1,y,z0},{x1,y,z1},{x0,y,z1},{x0,y,zmid}}};
}

} // namespace frontrooms::migration::structures_sp3::islands
