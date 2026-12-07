#pragma once

#include "FrontRoomsStructuresSP3Eastern.hpp"

namespace frontrooms::migration::structures_sp3::islands {

inline constexpr int OriginX=9300, Columns=13, Rows=9, EndX=13200;
inline constexpr auto IslandRoom=static_cast<Room>(24);
inline constexpr double PatchFloor=-390., PatchLid=-100.;
inline constexpr double BeamFaceBack=2.3, BeamWidth=18., StructureDepth=66.9;

struct Rect {int x0,z0,x1,z1;};
struct EdgeFace {Point from,to,outward; double floor;};
struct HalfWall {Point from,to; double floor;};
struct Plate {
    std::array<Tile,Columns*Rows> cells{};
    std::vector<WallRun> walls;
    std::vector<HalfWall> guards;
    std::vector<EdgeFace> voidFaces;
    const Tile& At(int x,int z) const {
        static constexpr Tile outside{Kind::Outside,Room::Void};
        return x>=0 && x<Columns && z>=0 && z<Rows ? cells[x+z*Columns] : outside;
    }
};

inline Plate MakePlate()
{
    Plate plate;
    const auto fill=[&](int x0,int z0,int x1,int z1,Kind kind,int floor,int ceil,Room room) {
        for(int z=z0;z<=z1;++z)
        for(int x=x0;x<=x1;++x)
            plate.cells[x+z*Columns]={kind,room,floor,ceil};
    };
    fill(0,1,12,1,Kind::Floor,0,290,east::Corridor);
    fill(2,2,12,8,Kind::Floor,0,290,IslandRoom);
    fill(3,3,11,7,Kind::Void,0,0,Room::Void);
    fill(4,4,6,6,Kind::Floor,30,290,IslandRoom);
    fill(8,4,10,6,Kind::Floor,60,290,IslandRoom);

    constexpr struct Crossing {Axis axis;int line,along;} cuts[] {
        {Axis::X,3,5},{Axis::X,4,5},{Axis::X,7,5},{Axis::X,8,5},
        {Axis::Z,7,9},{Axis::Z,8,9},{Axis::Z,3,9},{Axis::Z,4,9}
    };
    struct Segment {int from,floor,ceiling;};
    for(const auto axis:{Axis::X,Axis::Z}) {
        const bool alongZ=axis==Axis::X;
        const int lines=alongZ?Columns+1:Rows+1, count=alongZ?Rows:Columns;
        for(int line=0;line<lines;++line) {
            const int at=(alongZ?OriginX:0)+line*Cell;
            std::vector<Segment> sections;
            for(int c=0;c<count;++c) {
                if(alongZ && c==1 && (line==0 || line==Columns)) continue;
                const auto& a=alongZ?plate.At(line-1,c):plate.At(c,line-1);
                const auto& b=alongZ?plate.At(line,c):plate.At(c,line);
                if(!a.Occupied()&&!b.Occupied()) continue;
                const bool between=a.Occupied()&&b.Occupied();
                const int start=(alongZ?0:OriginX)+Cell*c;
                if((between && a.room!=b.room) || (!between && (a.Occupied()?b.kind:a.kind)==Kind::Outside)) {
                    const auto& occupied=a.Occupied()?a:b;
                    sections.push_back({start,between?std::min(a.floor,b.floor):occupied.floor,
                        between?std::max(a.ceiling,b.ceiling):occupied.ceiling});
                    continue;
                }
                const bool facesVoid=(a.Occupied()&&b.kind==Kind::Void)||(b.Occupied()&&a.kind==Kind::Void);
                if(!facesVoid) continue;
                const bool cut=std::any_of(std::begin(cuts),std::end(cuts),[&](Crossing r){
                    return r.axis==axis&&r.line==line&&r.along==c;
                });
                const double inward=a.Occupied()?-1.:1., height=a.Occupied()?a.floor:b.floor;
                const auto point=[&](double u,double offset=0.) -> Point {
                    return alongZ?Point{at+offset,0,start+u}:Point{start+u,0,at+offset};
                };
                const auto guard=[&](double from,double to){
                    plate.guards.push_back({point(from,inward*8.),point(to,inward*8.),height});
                };
                const auto outward=alongZ?Point{-inward,0,0}:Point{0,0,-inward};
                plate.voidFaces.push_back({point(0),point(300),outward,height});
                if(cut){guard(0.,60.);guard(240.,300.);}else guard(0.,300.);
            }
            for(std::size_t first=0;first<sections.size();) {
                const auto& item=sections[first];
                std::size_t end=first+1;
                while(end<sections.size()&&sections[end].from==sections[end-1].from+Cell&&
                    sections[end].floor==item.floor&&sections[end].ceiling==item.ceiling) ++end;
                const int last=sections[end-1].from+Cell;
                const bool continuation=!alongZ&&(line==1||line==2);
                const bool before=(first>0&&sections[first-1].from+Cell==item.from)||(continuation&&item.from==OriginX);
                const bool after=(end<sections.size()&&sections[end].from==last)||(continuation&&last==EndX);
                WallRun wall{axis,at,item.from-(before?0:8),last+(after?0:8),item.floor,item.ceiling,{}};
                if(!alongZ&&line==2&&item.from<=10200&&last>10200)
                    wall.openings.push_back({10280-wall.from,10430-wall.from,0,220});
                plate.walls.push_back(std::move(wall));
                first=end;
            }
        }
    }
    return plate;
}

struct Bridge {Box deck; HalfWall sideA,sideB; Point stairEdge,up; int floor,top;};
inline constexpr std::array Bridges{
    Bridge{{{10200,-25,1560},{10500,0,1740}},
        {{10200,0,1565},{10500,0,1565},0},{{10200,0,1735},{10500,0,1735},0},{10500,0,1650},{1,0,0},0,30},
    Bridge{{{11400,5,1560},{11700,30,1740}},
        {{11400,0,1565},{11700,0,1565},30},{{11400,0,1735},{11700,0,1735},30},{11700,0,1650},{1,0,0},30,60},
    Bridge{{{12060,-25,2100},{12240,0,2400}},
        {{12065,0,2100},{12065,0,2400},0},{{12235,0,2100},{12235,0,2400},0},{12150,0,2100},{0,0,-1},0,60},
    Bridge{{{12060,-25,900},{12240,0,1200}},
        {{12065,0,900},{12065,0,1200},0},{{12235,0,900},{12235,0,1200},0},{12150,0,1200},{0,0,1},0,60}
};
inline constexpr std::array IslandLids{Rect{10500,1200,11400,2100},Rect{11700,1200,12600,2100}};

struct PatchPartition {Point from,to;double floor,head;};
inline constexpr Box PatchCollider{{10200,-410,900},{12900,-390,2400}};
inline constexpr std::array PatchWallColliders{
    PatchPartition{{10192,0,900},{12908,0,900},PatchFloor,-30},
    PatchPartition{{10192,0,2400},{12908,0,2400},PatchFloor,-30},
    PatchPartition{{10200,0,900},{10200,0,2400},PatchFloor,-30},
    PatchPartition{{12900,0,900},{12900,0,2400},PatchFloor,-30}
};
inline constexpr double PatchWeb=BeamFaceBack+BeamWidth*.5;
inline constexpr double PatchBack=PatchWeb+WallThickness*.5;
inline constexpr Box PatchFinish{{10200-PatchBack,-410,900-PatchBack},{12900+PatchBack,-390,2400+PatchBack}};
inline constexpr std::array PatchWallFinishes{
    PatchPartition{{10200-PatchBack,0,900-PatchWeb},{12900+PatchBack,0,900-PatchWeb},PatchFloor,-StructureDepth},
    PatchPartition{{10200-PatchBack,0,2400+PatchWeb},{12900+PatchBack,0,2400+PatchWeb},PatchFloor,-StructureDepth},
    PatchPartition{{10200-PatchWeb,0,900-PatchWeb+8},{10200-PatchWeb,0,2400+PatchWeb-8},PatchFloor,-StructureDepth},
    PatchPartition{{12900+PatchWeb,0,900-PatchWeb+8},{12900+PatchWeb,0,2400+PatchWeb-8},PatchFloor,-StructureDepth}
};

struct Run {std::array<Point,6> path{};int count;double floor;};
inline constexpr Point P(double x,double z){return {x,0,z};}
inline constexpr std::array BeamLoops{
    Run{{P(10200,900),P(10200,2400),P(12900,2400),P(12900,900)},4,0},
    Run{{P(10500,2100),P(10500,1200),P(11400,1200),P(11400,2100)},4,30},
    Run{{P(11700,2100),P(11700,1200),P(12600,1200),P(12600,2100)},4,60}
};
inline constexpr std::array PourStops{
    Run{{P(12060,1200),P(12060,900),P(10200,900),P(10200,1560),P(10500+BeamFaceBack,1560)},5,0},
    Run{{P(10500,1560),P(10500,1200),P(11400,1200),P(11400,1560),P(11700+BeamFaceBack,1560)},5,30},
    Run{{P(11700,1560),P(11700,1200),P(12060,1200)},3,60},
    Run{{P(12240,1200),P(12600,1200),P(12600,2100),P(12240,2100)},4,60},
    Run{{P(12240,2100),P(12240,2400),P(12900,2400),P(12900,900),P(12240,900),P(12240,1200)},6,0},
    Run{{P(10500+BeamFaceBack,1740),P(10200,1740),P(10200,2400),P(12060,2400),P(12060,2100)},5,0},
    Run{{P(12060,2100),P(11700,2100),P(11700,1740)},3,60},
    Run{{P(11700+BeamFaceBack,1740),P(11400,1740),P(11400,2100),P(10500,2100),P(10500,1740)},5,30}
};
inline constexpr std::array BridgeFill{
    Box{{10500,-25,1560},{10500+BeamFaceBack,0,1740}},Box{{11700,5,1560},{11700+BeamFaceBack,30,1740}}
};
inline constexpr std::array UpperRisers{
    EdgeFace{P(10500,1565),P(10500,1735),{-1,0,0},30},
    EdgeFace{P(12065,1200),P(12235,1200),{0,0,-1},60},
    EdgeFace{P(12065,2100),P(12235,2100),{0,0,1},60},
    EdgeFace{P(11700,1565),P(11700,1735),{-1,0,0},60}
};
inline constexpr Point Stop{10350,0,760};

} // namespace frontrooms::migration::structures_sp3::islands
