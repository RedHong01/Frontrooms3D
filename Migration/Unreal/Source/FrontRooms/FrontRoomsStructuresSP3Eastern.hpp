#pragma once

#include "FrontRoomsStructuresSP3Field.hpp"
#include "FrontRoomsStructuresSP3Flight.hpp"
#include <string_view>

namespace frontrooms::migration::structures_sp3::east {

inline constexpr int OriginX=4800;
inline constexpr int Columns=15;
inline constexpr int Rows=10;
inline constexpr int EndX=OriginX+Columns*Cell;
inline constexpr std::array LampsAfterSliceByRow{0,39,19,10,16,12,8,2,11,0};
inline constexpr auto Corridor=static_cast<Room>(20), Training=static_cast<Room>(21);
inline constexpr auto TrainingAisle=static_cast<Room>(22), Bowl=static_cast<Room>(23);

struct Plate {
    std::array<Tile,Columns*Rows> tiles{};
    std::vector<WallRun> walls;
    std::vector<LedgeRun> ledges;
    std::vector<Box> soffits;
    std::vector<Flight> flights;

    const Tile& At(int x,int z) const {
        static constexpr Tile outside{Kind::Outside,Room::Void};
        return x>=0 && x<Columns && z>=0 && z<Rows ? tiles[x+z*Columns] : outside;
    }
};

inline constexpr int EdgeOffset(Axis axis) { return axis==Axis::X ? OriginX : 0; }
inline constexpr int AlongOffset(Axis axis) { return axis==Axis::Z ? OriginX : 0; }

inline Plate MakePlate()
{
    Plate plate;
    const auto fill=[&](int west,int south,int east,int north,Room room,int floor,int ceiling) {
        for(int z=south;z<=north;++z)
        for(int x=west;x<=east;++x)
            plate.tiles[x+z*Columns]={Kind::Floor,room,floor,ceiling};
    };
    fill(0,1,14,1,Corridor,0,290);
    for(int z=2;z<=5;++z) fill(2,z,5,z,Training,-30*(z-2),290);
    fill(6,2,6,5,TrainingAisle,0,290);
    constexpr std::array BowlFloors{0,-60,-120,-120,-120,-60,-60,0};
    for(int z=2;z<=9;++z) fill(9,z,14,z,Bowl,BowlFloors[z-2],BowlFloors[z-2]+290);
    for(int z=8;z<=9;++z)
    for(int x=9;x<=14;++x)
        plate.tiles[x+z*Columns].dark=true;

    struct OpeningAt {EdgeKey edge; Opening opening;};
    const std::array openings{
        OpeningAt{EdgeAt(3,1,Side::North),{60,210,0,220}},
        OpeningAt{EdgeAt(6,1,Side::North),{70,220,0,220}},
        OpeningAt{EdgeAt(5,5,Side::East),{90,210,0,220}},
        OpeningAt{EdgeAt(10,1,Side::North),{70,220,0,220}}
    };
    struct FlightAt {EdgeKey edge; Span span;};
    std::vector<FlightAt> runs;
    const auto run=[&](int x,int z,Side side,int from,int to) { runs.push_back({EdgeAt(x,z,side),{from,to}}); };
    for(int z=3;z<=5;++z) {
        run(2,z,Side::South,0,120);
        run(5,z,Side::South,180,300);
    }
    run(9,3,Side::South,60,180); run(13,3,Side::South,30,150);
    run(11,4,Side::South,120,240); run(14,4,Side::South,60,180);
    run(10,7,Side::South,90,210); run(12,7,Side::South,150,270);
    run(9,9,Side::South,150,270); run(13,9,Side::South,60,180);

    const auto equal=[](EdgeKey a,EdgeKey b) { return a.axis==b.axis && a.line==b.line && a.along==b.along; };
    struct Segment {int from, floor, ceiling;};
    for(const Axis axis:{Axis::X,Axis::Z}) {
        const bool alongZ=axis==Axis::X;
        const int lines=alongZ ? Columns+1 : Rows+1;
        const int cells=alongZ ? Rows : Columns;
        for(int line=0;line<lines;++line) {
            const int at=EdgeOffset(axis)+line*Cell;
            std::vector<Segment> segments;
            for(int c=0;c<cells;++c) {
                // West corridor is open to the existing field arch. At the eastern
                // cut the original corridor continues into the next authored unit.
                if(alongZ && c==1 && (line==0 || line==Columns)) continue;
                const Tile& a=alongZ ? plate.At(line-1,c) : plate.At(c,line-1);
                const Tile& b=alongZ ? plate.At(line,c) : plate.At(c,line);
                if(!a.Occupied() && !b.Occupied()) continue;
                const bool between=a.Occupied() && b.Occupied();
                const int along=AlongOffset(axis)+c*Cell;
                if(!between || a.room!=b.room) {
                    const auto& occupied=a.Occupied()?a:b;
                    segments.push_back({along,between?std::min(a.floor,b.floor):occupied.floor,
                        between?std::max(a.ceiling,b.ceiling):occupied.ceiling});
                    continue;
                }
                const EdgeKey edge{axis,line,c};
                if(a.floor!=b.floor) {
                    std::vector<Span> cuts;
                    for(const auto& step:runs) if(equal(step.edge,edge)) cuts.push_back(step.span);
                    plate.ledges.push_back({edge,a.floor<b.floor?-1:1,std::min(a.floor,b.floor),
                        std::max(a.floor,b.floor),RemainingSpans(cuts)});
                }
                if(a.ceiling!=b.ceiling) {
                    const double lower=std::min(a.ceiling,b.ceiling),upper=std::max(a.ceiling,b.ceiling)+LidThickness;
                    // Authored 8cm soffit: draw only. Same room retains full original physical lid planes.
                    if(alongZ) plate.soffits.push_back({{double(at-4),lower,double(along)},{double(at+4),upper,double(along+Cell)}});
                    else plate.soffits.push_back({{double(along),lower,double(at-4)},{double(along+Cell),upper,double(at+4)}});
                }
            }
            for(std::size_t start=0;start<segments.size();) {
                const Segment& first=segments[start];
                std::size_t end=start+1;
                while(end<segments.size() && segments[end].from==segments[end-1].from+Cell &&
                      segments[end].floor==first.floor && segments[end].ceiling==first.ceiling) ++end;
                const int last=segments[end-1].from+Cell;
                const bool prior=start>0 && segments[start-1].from+Cell==first.from;
                const bool next=(end<segments.size() && segments[end].from==last) ||
                    (!alongZ && last==EndX && (line==1 || line==2));
                WallRun wall{axis,at,first.from-(prior?0:8),last+(next?0:8),first.floor,first.ceiling,{}};
                for(const auto& aperture:openings) {
                    if(aperture.edge.axis!=axis || aperture.edge.line!=line) continue;
                    const int coordinate=AlongOffset(axis)+aperture.edge.along*Cell;
                    if(coordinate<first.from || coordinate>=last) continue;
                    auto opening=aperture.opening;
                    opening.from+=coordinate-wall.from;
                    opening.to+=coordinate-wall.from;
                    wall.openings.push_back(opening);
                }
                plate.walls.push_back(std::move(wall));
                start=end;
            }
        }
    }
    for(const auto& step:runs) {
        const auto [axis,line,c]=step.edge;
        const bool alongZ=axis==Axis::X;
        const int fa=alongZ?plate.At(line-1,c).floor:plate.At(c,line-1).floor;
        const int fb=alongZ?plate.At(line,c).floor:plate.At(c,line).floor;
        const double sign=fb>fa?1.:-1.;
        const double at=EdgeOffset(axis)+line*Cell;
        const double mid=AlongOffset(axis)+c*Cell+(step.span.from+step.span.to)*.5;
        plate.flights.push_back(PlateFlight(alongZ?Point{at,0,mid}:Point{mid,0,at},
            alongZ?Point{sign,0,0}:Point{0,0,sign},step.span.to-step.span.from,std::min(fa,fb),std::max(fa,fb)));
    }
    // Original TrainingNew reached via BuildTraining's six-riser bottom arch.
    plate.flights.push_back(PlateFlight({6600,0,1650},{1,0,0},120,-90,0));
    return plate;
}

struct Prop { std::string_view name; Point floor; double yaw; bool body=true; };

inline std::vector<Prop> Furniture()
{
    constexpr double x[]{5732.7,6000,6267.2};
    constexpr std::string_view rows[][3]{
        {"Kit_TrainingTable_Row2_Tucked","Kit_TrainingTable","Kit_TrainingTable_Row2_Tucked_Teal"},
        {"Kit_TrainingTable_Row2_Tucked_Charcoal","Kit_TrainingTable_Dove","Kit_TrainingTable_Row2_Tucked"},
        {"Kit_TrainingTable_Row2_Handouts","Kit_TrainingTable","Kit_TrainingTable_Row2_Handouts"}
    };
    std::vector<Prop> out;
    out.reserve(29);
    for(int z=2;z<=4;++z) {
        const double y=-30.*(z-2);
        const double row=300.*z+150.+(z==4?20.:0.);
        for(int i=0;i<3;++i) out.push_back({rows[z-2][i],{x[i],y,row},180});
        if(z==4) {
            for(double chair:{5610.,5690.,5770.,5850.,5960.,6040.,6150.,6230.,6310.,6390.})
                out.push_back({chair>6080 && chair<6200?"Kit_StackChair_Teal":"Kit_StackChair",{chair,y,row-62},0});
        }
    }
    constexpr std::array presenter{
        Prop{"Kit_ProjectionScreen_WallLit",{5880,275,1792},180,false},
        Prop{"Kit_AVCart_Low",{5880,-90,1620},0},
        Prop{"Kit_OverheadProjector_Lit",{5880,-23.9,1620},0,false},
        Prop{"Kit_Lectern",{6160,-90,1695},0},
        Prop{"Kit_MarkerBoard_Written",{6260,-90,1792},180,false},
        Prop{"Kit_TrainingTable_Row2_Modesty",{6320,-90,1600},0},
        Prop{"Kit_FlipChartEasel_Written",{6500,-90,1690},200},
        Prop{"Kit_AVCart_Tall",{5560,-90,1680},30},
        Prop{"Kit_CRTTV",{5560,16.8,1680},30,false},
        Prop{"Kit_StackChair_Stack6",{5470,-60,1350},75}
    };
    out.insert(out.end(),presenter.begin(),presenter.end());
    return out;
}

inline constexpr Point TrainingStop{5600,0,760};
inline constexpr Point BowlStop{8400,0,760};
inline constexpr Point RelayWitness{8400,0,2900};
inline constexpr Point RelayLookAt{8400,0,700};

} // namespace frontrooms::migration::structures_sp3::east
