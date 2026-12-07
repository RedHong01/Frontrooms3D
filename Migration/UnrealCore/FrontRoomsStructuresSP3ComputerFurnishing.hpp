#pragma once

#include <array>
#include <cstddef>

namespace frontrooms::migration::sp3_computer_furnishing {

// FrontRoomsStructuresLevel0.ComputerRoomNew at 2472238a, excluding the independently mounted access floor.
// Authored placement order, metres in Unity axes. Box offsets are mesh-local values from each kit sidecar.
// Four render-only reels use the original tape drive anchors and fixed SP3 district transform.
struct Vector { float east, up, north; };
struct Box { Vector offset, size; };
struct Asset
{
    const char* name;
    const char* importedObject;
    std::size_t firstBox, boxCount;
    bool castsShadow;
};
struct Placement
{
    std::size_t asset;
    Vector origin;
    float yaw;
    bool useSidecarBoxes;
};

inline constexpr std::array<Box, 19> Bodies{{
    {{0.0f, 0.95f, 0.0f}, {1.83f, 1.9f, 0.86f}},
    {{0.0f, 0.34f, 0.0f}, {0.7f, 0.68f, 0.5f}},
    {{0.0f, 0.5f, 0.0f}, {0.68f, 1.0f, 0.32f}},
    {{0.0f, 0.565f, 0.0f}, {0.87f, 1.13f, 0.755f}},
    {{0.f, 0.3705f, 0.f}, {1.524f, 0.741f, 0.762f}},
    {{0.0f, 0.915f, 0.0f}, {0.76f, 1.83f, 0.86f}},
    {{0.0f, 0.915f, 0.0f}, {0.76f, 1.83f, 0.86f}},
    {{0.0f, 0.76f, 0.0f}, {0.76f, 1.52f, 0.86f}},
    {{0.0f, 0.76f, 0.0f}, {0.76f, 1.52f, 0.86f}},
    {{0.0f, 0.915f, 0.0f}, {0.76f, 1.83f, 0.86f}},
    {{0.0f, 0.475f, 0.0f}, {0.76f, 0.95f, 0.76f}},
    {{0.0f, 0.915f, 0.0f}, {0.76f, 1.83f, 0.86f}},
    {{0.0f, 0.76f, 0.0f}, {0.76f, 1.52f, 0.86f}},
    {{0.0f, 0.6f, 0.0f}, {0.91f, 1.2f, 0.51f}},
    {{0.0f, 0.845f, 0.0f}, {0.76f, 1.69f, 0.75f}},
    {{0.0f, 0.845f, 0.0f}, {0.76f, 1.69f, 0.75f}},
    {{0.0f, 0.845f, 0.0f}, {0.76f, 1.69f, 0.75f}},
    {{0.0f, 0.99f, 0.0f}, {1.07f, 1.98f, 0.38f}},
    {{-0.0027338266372680664f, 0.4665699899196625f, -0.029533252120018005f}, {0.6171379685401917f, 0.9327400326728821f, 0.6543867588043213f}},
}};

inline constexpr std::array<Asset, 26> Assets{{
    {"Kit_CRACUnit", "Kit_CRACUnit_Kit_CRACUnit_LOD0", 0, 1, true},
    {"Kit_ChartRecorder", "Kit_ChartRecorder_Kit_ChartRecorder_LOD0", 1, 0, true},
    {"Kit_DataTerminal", "Kit_DataTerminal_Kit_DataTerminal_LOD0", 1, 0, true},
    {"Kit_DotMatrixPrinter_OnStand", "Kit_DotMatrixPrinter_OnStand_Kit_DotMatrixPrinter_OnStand_LOD0", 1, 1, true},
    {"Kit_EPOStation_Halon", "Kit_EPOStation_Halon_Kit_EPOStation_Halon_LOD0", 2, 0, true},
    {"Kit_FanfoldBox", "Kit_FanfoldBox_Kit_FanfoldBox_LOD0", 2, 0, true},
    {"Kit_HalonCylinder_Pair", "Kit_HalonCylinder_Pair_Kit_HalonCylinder_Pair_LOD0", 2, 1, true},
    {"Kit_Keyboard", "Kit_Keyboard_Kit_Keyboard_LOD0", 3, 0, true},
    {"Kit_LinePrinter", "Kit_LinePrinter_Kit_LinePrinter_LOD0", 3, 1, true},
    {"Kit_OfficeDesk", "Kit_OfficeDesk_Kit_OfficeDesk_LOD0", 4, 1, true},
    {"Kit_SystemCabinet_CPU", "Kit_SystemCabinet_CPU_Kit_SystemCabinet_CPU_LOD0", 5, 1, true},
    {"Kit_SystemCabinet_CPU_Charcoal", "Kit_SystemCabinet_CPU_Charcoal_Kit_SystemCabinet_CPU_LOD0", 6, 1, true},
    {"Kit_SystemCabinet_Comms", "Kit_SystemCabinet_Comms_Kit_SystemCabinet_Comms_LOD0", 7, 1, true},
    {"Kit_SystemCabinet_Comms_Charcoal", "Kit_SystemCabinet_Comms_Charcoal_Kit_SystemCabinet_Comms_LOD0", 8, 1, true},
    {"Kit_SystemCabinet_Disk", "Kit_SystemCabinet_Disk_Kit_SystemCabinet_Disk_LOD0", 9, 1, true},
    {"Kit_SystemCabinet_DiskPack", "Kit_SystemCabinet_DiskPack_Kit_SystemCabinet_DiskPack_LOD0", 10, 1, true},
    {"Kit_SystemCabinet_Disk_Charcoal", "Kit_SystemCabinet_Disk_Charcoal_Kit_SystemCabinet_Disk_LOD0", 11, 1, true},
    {"Kit_SystemCabinet_PDU", "Kit_SystemCabinet_PDU_Kit_SystemCabinet_PDU_LOD0", 12, 1, true},
    {"Kit_TapeCart", "Kit_TapeCart_Kit_TapeCart_LOD0", 13, 1, true},
    {"Kit_TapeDrive_Cartridge", "Kit_TapeDrive_Cartridge_Kit_TapeDrive_Cartridge_LOD0", 14, 1, true},
    {"Kit_TapeDrive_Reel", "Kit_TapeDrive_Reel_Kit_TapeDrive_Reel_LOD0", 15, 1, true},
    {"Kit_TapeDrive_Reel_Static", "Kit_TapeDrive_Reel_Static_Kit_TapeDrive_Reel_Static_LOD0", 16, 1, true},
    {"Kit_TapeRack", "Kit_TapeRack_Kit_TapeRack_LOD0", 17, 1, true},
    {"Kit_TapeReel_File", "Kit_TapeReel_File_Kit_TapeReel_File_LOD0", 18, 0, false},
    {"Kit_TapeReel_Machine", "Kit_TapeReel_Machine_Kit_TapeReel_Machine_LOD0", 18, 0, false},
    {"Kit_TaskChair", "Kit_TaskChair_Kit_TaskChair_LOD0", 18, 1, true},
}};

inline constexpr std::array<Placement, 36> Furniture{{
    {17, {1.98f, 0.3066f, 4.3f}, 0.f, true},
    {10, {2.74f, 0.3066f, 4.3f}, 0.f, true},
    {11, {3.5f, 0.3066f, 4.3f}, 0.f, true},
    {14, {4.26f, 0.3066f, 4.3f}, 0.f, true},
    {14, {5.02f, 0.3066f, 4.3f}, 0.f, true},
    {16, {5.7799997f, 0.3066f, 4.3f}, 0.f, true},
    {12, {6.54f, 0.3066f, 4.3f}, 0.f, true},
    {13, {7.2999997f, 0.3066f, 4.3f}, 0.f, true},
    {15, {1.98f, 0.3066f, 6.75f}, 180.f, true},
    {14, {2.74f, 0.3066f, 6.75f}, 180.f, true},
    {10, {3.5f, 0.3066f, 6.75f}, 180.f, true},
    {16, {4.26f, 0.3066f, 6.75f}, 180.f, true},
    {11, {5.02f, 0.3066f, 6.75f}, 180.f, true},
    {12, {5.7799997f, 0.3066f, 6.75f}, 180.f, true},
    {17, {6.54f, 0.3066f, 6.75f}, 180.f, true},
    {0, {1.9f, 0.3066f, 8.49f}, 180.f, true},
    {20, {3.78f, 0.3066f, 8.545f}, 180.f, true},
    {23, {3.6099854f, 1.5216f, 8.240967f}, 180.f, false},
    {24, {3.9500122f, 1.5216f, 8.240967f}, 180.f, false},
    {20, {4.54f, 0.3066f, 8.545f}, 180.f, true},
    {23, {4.369995f, 1.5216f, 8.240967f}, 180.f, false},
    {24, {4.710022f, 1.5216f, 8.240967f}, 180.f, false},
    {19, {5.3f, 0.3066f, 8.545f}, 180.f, true},
    {21, {6.06f, 0.3066f, 8.545f}, 180.f, true},
    {22, {6.975f, 0.3066f, 8.72f}, 180.f, true},
    {6, {8.4f, 0.3066f, 8.72f}, 180.f, true},
    {18, {6.4f, 0.3066f, 7.75f}, 90.f, true},
    {9, {1.4f, 0.3066f, 1.95f}, 180.f, true},
    {2, {1.2f, 1.0466f, 2.03f}, 180.f, true},
    {7, {1.2f, 1.0466f, 1.705f}, 180.f, true},
    {25, {1.2f, 0.3066f, 1.33f}, 0.f, true},
    {3, {2.9f, 0.3066f, 2.f}, 180.f, true},
    {8, {4.6f, 0.3f, 2.2f}, 0.f, true},
    {5, {5.55f, 0.3f, 2.35f}, 15.f, true},
    {1, {0.08f, 1.8066f, 3.4f}, 90.f, true},
    {4, {11.92f, 1.2f, 3.4f}, -90.f, true},
}};

inline constexpr std::size_t MountedBoxCount = 27;

} // namespace frontrooms::migration::sp3_computer_furnishing
