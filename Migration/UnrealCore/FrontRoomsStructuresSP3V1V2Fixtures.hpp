#pragma once

#include "FrontRoomsStructuresSP3ComputerFurnishing.hpp"

namespace frontrooms::migration::sp3_v1_v2 {

using sp3_computer_furnishing::Asset;
using sp3_computer_furnishing::Box;
using sp3_computer_furnishing::Placement;
using sp3_computer_furnishing::Vector;

// Fixed mounts reproduced from FrontRoomsStructuresLevel0.BuildPatch and BuildDrop at 2472238a.
// Positions in Unity district metres. V1 stays behind its existing floor cut and guard.
inline constexpr std::array<Box, 3> V1Bodies{{
    {{0.f, 0.66f, 0.f}, {0.38f, 1.32f, 0.66f}},
    {{0.f, 0.3705f, 0.f}, {1.524f, 0.741f, 0.762f}},
    {{-0.0027338266372680664f, 0.4665699899196625f, -0.029533252120018005f}, {0.6171379685401917f, 0.9327400326728821f, 0.6543867588043213f}},
}};

inline constexpr std::array<Asset, 3> V1Assets{{
    {"Kit_FilingCabinet", "Kit_FilingCabinet_Kit_FilingCabinet_LOD0", 0, 1, true},
    {"Kit_OfficeDesk", "Kit_OfficeDesk_Kit_OfficeDesk_LOD0", 1, 1, true},
    {"Kit_TaskChair", "Kit_TaskChair_Kit_TaskChair_LOD0", 2, 1, true},
}};

inline constexpr std::array<Placement, 4> V1Furniture{{
    {1, {8.2f, -3.9f, 15.4f}, 20.f, true},
    {2, {8.4f, -3.9f, 14.5f}, 200.f, true},
    {0, {10.8f, -3.9f, 17.3f}, 180.f, true},
    {0, {11.4f, -3.9f, 17.3f}, 180.f, true},
}};

inline constexpr Vector V2RelayFeet{25.5f, -1.5f, 22.6f};
inline constexpr Vector V2RelayFacingPoint{30.f, 0.f, 11.f};

} // namespace frontrooms::migration::sp3_v1_v2
