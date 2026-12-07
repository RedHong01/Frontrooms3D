#pragma once

#include "FrontRoomsStructuresSP3Islands.hpp"

namespace frontrooms::migration::structures_sp3::lounge {

inline constexpr int CorridorFrom=13200,CorridorTo=15600;
inline constexpr int CorridorCells=(CorridorTo-CorridorFrom)/Cell;
inline constexpr Point Stop{14780,0,680};
inline constexpr int PitFloor=-60,Ceiling=290;
inline constexpr Box Pit{{14880,-80,780},{15480,-60,1380}};
inline constexpr std::array Rims{
    Box{{14700,-25,600},{15600,0,780}},Box{{14700,-25,1380},{15600,0,1500}},
    Box{{14700,-25,780},{14880,0,1380}},Box{{15480,-25,780},{15600,0,1380}}
};
inline constexpr std::array Faces{
    Box{{14880,-60,1380},{15480,0,1384}}, Box{{15476,-60,780},{15480,0,1380}}
};
inline constexpr std::array Guards{
    islands::HalfWall{{14880,0,1388},{15488,0,1388},0},
    islands::HalfWall{{15488,0,780},{15488,0,1388},0}
};
inline const std::array Walls{
    WallRun{Axis::X,14700,592,1508,0,290,{}},
    WallRun{Axis::X,15600,592,1508,0,290,{}},
    WallRun{Axis::Z,300,CorridorFrom,CorridorTo,0,290,{}},
    WallRun{Axis::Z,600,CorridorFrom,CorridorTo,0,290,{{1870,2020,0,220}}},
    WallRun{Axis::Z,1500,14692,15608,0,290,{}}
};
inline const std::array Flights{
    PlateFlight({15180,0,780},{0,0,-1},600,-60,0),
    PlateFlight({14880,0,1125},{-1,0,0},510,-60,0)
};
inline constexpr std::array Furniture{
    east::Prop{"Kit_Sofa3_Charcoal",{15240,-60,1330},180},
    east::Prop{"Kit_ClubChair",{15420,-60,1140},-90},
    east::Prop{"Kit_ClubChair",{15100,-60,1020},40},
    east::Prop{"Kit_SideTableTurned",{15400,-60,1295},0},
    east::Prop{"Kit_TableLampPleated",{15400,6,1295},0,false},
    east::Prop{"Kit_SideTableTurned",{15230,-60,1120},0},
    east::Prop{"Kit_Ashtray",{15230,6,1120},20,false},
    east::Prop{"Kit_SmokingStand",{15060,-60,1290},0},
};

} // namespace frontrooms::migration::structures_sp3::lounge
