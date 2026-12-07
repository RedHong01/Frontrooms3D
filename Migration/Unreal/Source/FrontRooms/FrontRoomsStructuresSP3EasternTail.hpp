#pragma once

#include "FrontRoomsStructuresSP3Lounge.hpp"

namespace frontrooms::migration::structures_sp3::tail {

inline constexpr int OriginX=15600,MezzEndX=18300,EndX=21000,Rows=6;
inline constexpr int Columns=(EndX-OriginX)/Cell;
inline constexpr Room FileMezzanine=static_cast<Room>(26),FlatLid=static_cast<Room>(27);

struct Plate {
    std::array<Tile,Columns*Rows> cells{};
    std::vector<WallRun> walls;
    std::vector<LedgeRun> ledges;
    std::vector<Flight> flights;
    const Tile& At(int x,int z) const {
        static constexpr Tile outside{Kind::Outside,Room::Void};
        return x>=0&&x<Columns&&z>=0&&z<Rows?cells[x+z*Columns]:outside;
    }
};

inline constexpr int EdgeOffset(Axis axis){return axis==Axis::X?OriginX:0;}
inline constexpr int AlongOffset(Axis axis){return axis==Axis::Z?OriginX:0;}
inline bool Same(EdgeKey a,EdgeKey b){return a.axis==b.axis&&a.line==b.line&&a.along==b.along;}

inline Plate MakePlate(bool flatLid)
{
    Plate out;
    const int width=((flatLid?EndX:MezzEndX)-OriginX)/Cell;
    const int limit=OriginX+width*Cell;
    const auto fill=[&](int x0,int z0,int x1,int z1,Room room,int floor,int ceiling) {
        for(int z=z0;z<=z1;++z)for(int x=x0;x<=x1;++x)
            out.cells[x+z*Columns]={Kind::Floor,room,floor,ceiling};
    };
    fill(0,1,width-1,1,east::Corridor,0,290);
    fill(5,2,8,4,FileMezzanine,0,540);
    if(flatLid) {
        constexpr std::array Floors{-120,-60,0,60};
        for(int x=13;x<=16;++x)fill(x,2,x,5,FlatLid,Floors[x-13],290);
    }
    struct Aperture {EdgeKey key;Opening range;};
    constexpr std::array openings{
        Aperture{{Axis::Z,2,6},{90,240,0,220}},
        Aperture{{Axis::Z,2,15},{80,230,0,220}}
    };
    struct Run {EdgeKey key;Span span;};
    constexpr std::array runs{
        Run{{Axis::X,14,3},{60,180}},Run{{Axis::X,14,5},{90,210}},
        Run{{Axis::X,15,2},{120,240}},Run{{Axis::X,15,4},{60,180}},
        Run{{Axis::X,16,3},{30,150}},Run{{Axis::X,16,5},{120,240}}
    };
    struct Segment {int from,floor,ceiling;};
    for(const Axis axis:{Axis::X,Axis::Z}) {
        const bool alongZ=axis==Axis::X;
        const int lines=alongZ?width+1:Rows+1, count=alongZ?Rows:width;
        for(int line=0;line<lines;++line) {
            const int at=EdgeOffset(axis)+line*Cell;
            std::vector<Segment> segments;
            for(int c=0;c<count;++c) {
                // An intermediate composition ends on the corridor seam. The
                // true SP3 corridor end is closed only in the full F8 stage.
                if(alongZ && c==1 && (line==0||(!flatLid&&line==width)))continue;
                const auto& a=alongZ?out.At(line-1,c):out.At(c,line-1);
                const auto& b=alongZ?out.At(line,c):out.At(c,line);
                if(!a.Occupied()&&!b.Occupied())continue;
                const bool both=a.Occupied()&&b.Occupied();
                const int from=AlongOffset(axis)+c*Cell;
                if(!both||a.room!=b.room) {
                    const auto& occupied=a.Occupied()?a:b;
                    segments.push_back({from,both?std::min(a.floor,b.floor):occupied.floor,
                        both?std::max(a.ceiling,b.ceiling):occupied.ceiling});
                    continue;
                }
                if(a.floor==b.floor)continue;
                const EdgeKey edge{axis,line,c};
                std::vector<Span> cuts;
                for(const auto& run:runs)if(Same(run.key,edge))cuts.push_back(run.span);
                out.ledges.push_back({edge,a.floor<b.floor?-1:1,std::min(a.floor,b.floor),std::max(a.floor,b.floor),RemainingSpans(cuts)});
            }
            for(std::size_t first=0;first<segments.size();) {
                const auto& section=segments[first];
                std::size_t end=first+1;
                while(end<segments.size()&&segments[end].from==segments[end-1].from+Cell&&
                      segments[end].floor==section.floor&&segments[end].ceiling==section.ceiling)++end;
                const int last=segments[end-1].from+Cell;
                const bool continuous=!alongZ&&(line==1||line==2);
                const bool before=(first>0&&segments[first-1].from+Cell==section.from)||(continuous&&section.from==OriginX);
                const bool after=(end<segments.size()&&segments[end].from==last)||(!flatLid&&continuous&&last==limit);
                WallRun wall{axis,at,section.from-(before?0:8),last+(after?0:8),section.floor,section.ceiling,{}};
                for(const auto& aperture:openings) {
                    const auto coordinate=AlongOffset(axis)+Cell*aperture.key.along;
                    if(aperture.key.axis!=axis||aperture.key.line!=line||coordinate<section.from||coordinate>=last)continue;
                    auto opening=aperture.range;
                    opening.from+=coordinate-wall.from;
                    opening.to+=coordinate-wall.from;
                    wall.openings.push_back(opening);
                }
                out.walls.push_back(std::move(wall));
                first=end;
            }
        }
    }
    if(flatLid) {
        for(const auto& run:runs) {
            const auto [axis,line,c]=run.key;
            const int fa=out.At(line-1,c).floor,fb=out.At(line,c).floor;
            const double mid=c*Cell+(run.span.from+run.span.to)*.5;
            out.flights.push_back(PlateFlight({double(EdgeOffset(axis)+line*Cell),0,mid},
                {1,0,0},run.span.to-run.span.from,fa,fb));
        }
    }
    return out;
}

inline constexpr Point MezzStop{17850,0,740};
inline constexpr Point F8Stop{20250,0,750};
struct Probe {Point centre,extent,eye;int resolution;};
inline constexpr Probe MezzProbe{{17700,270,1050},{1200,540,900},{17700,150,800},256};
inline constexpr Probe F8Probe{{20100,85,1200},{1200,410,1200},{20100,85,1200},128};

inline constexpr Box Gallery{{17100,250,1050},{18300,270,1500}};
inline constexpr Box SpiralLanding{{17160,250,900},{17250,270,1050}};
inline constexpr Box FlightLanding{{18120,0,930},{18292,270,1050}};
inline constexpr Box FlightBlocker{{17990,0,930},{18120,170,1050}};
inline constexpr Flight Straight{{17610,0,990},{1,0,0},120,15,30,18};
inline constexpr GuardSlope StraightGuard{{17610,15,926},{18120,270,926}};
inline constexpr Point SpiralOffset{13800,0,410};
inline constexpr std::array Glass{
    GuardSlope{{17168,270,900},{17168,270,1045}},
    GuardSlope{{17160,270,908},{17242,270,908}},
    GuardSlope{{17275,270,985},{17275,270,1055}},
    GuardSlope{{18120,270,926},{18292,270,926}},
    GuardSlope{{17250,270,1058},{18120,270,1058}}
};
inline constexpr std::array RelayBlockers{
    Box{{17160,0,900},{17260,240,1050}},
    Box{{17160,270,900},{17250,510,1050}}
};

inline std::vector<east::Prop> Furniture()
{
    std::vector<east::Prop> result;
    result.reserve(31);
    for(int k=0;k<10;++k)
        result.push_back({k==2||k==6||k==8?"Kit_OpenShelfFile_Gappy":"Kit_OpenShelfFile",
            {100.*(173.257f+.914f*static_cast<float>(k)),0,1160},180});
    constexpr std::array carts{
        east::Prop{"Kit_MobileShelving_4",{17472.25,0,1300},0},
        east::Prop{"Kit_MobileShelving_5_Cartons",{17997.9,0,1300},180},
        east::Prop{"Kit_MobileShelving_4",{17472.25,0,1440},0},
        east::Prop{"Kit_MobileShelving_5",{17997.9,0,1440},180}
    };
    result.insert(result.end(),carts.begin(),carts.end());
    for(double x:{17320.,17472.,17620.,17820.,17998.,18180.})
        result.push_back({"Kit_MobileShelving_Rail",{x,0,1342},0,false});
    constexpr std::array office{
        east::Prop{"Kit_LateralFile_4",{18269,0,670},-90},
        east::Prop{"Kit_LateralFile_4_Open",{18269,0,765},-90},
        east::Prop{"Kit_LateralFile_5",{18269,0,860},-90},
        east::Prop{"Kit_FileCart",{18125,0,775},10},
        east::Prop{"Kit_RecordsCarton_Stack5",{17145,0,1260},90},
        east::Prop{"Kit_RecordsCarton_Sagging",{17140,0,1355},80},
        east::Prop{"Kit_RecordsCarton_Stack3",{17140,0,1435},95},
        east::Prop{"Kit_RecordsCarton_LidOff",{17710,0,1220},5,false},
        east::Prop{"Kit_OfficeDesk",{17960,0,700},0},
        east::Prop{"Kit_MicroficheReader_Carousel",{17940,74,692},0,false},
        east::Prop{"Kit_TaskChair",{17980,0,762},180}
    };
    result.insert(result.end(),office.begin(),office.end());
    return result;
}

} // namespace frontrooms::migration::structures_sp3::tail
