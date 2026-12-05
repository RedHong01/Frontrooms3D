#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace frontrooms::migration {

enum class OfficeRecordAsset : std::uint8_t {
    Lateral2, Lateral4, Lateral4Open, Lateral5, OpenShelf, OpenShelfGappy,
    Carton, CartonLidOff, Stack3, Stack5, Sagging, Chairs, ChairsCharcoal, ChairsTeal,
    ScreenLow, ScreenMid, Count
};

inline constexpr std::array<std::string_view, static_cast<std::size_t>(OfficeRecordAsset::Count)> OfficeRecordKitNames{{
    "Kit_LateralFile_2", "Kit_LateralFile_4", "Kit_LateralFile_4_Open", "Kit_LateralFile_5",
    "Kit_OpenShelfFile", "Kit_OpenShelfFile_Gappy",
    "Kit_RecordsCarton", "Kit_RecordsCarton_LidOff", "Kit_RecordsCarton_Stack3", "Kit_RecordsCarton_Stack5",
    "Kit_RecordsCarton_Sagging", "Kit_StackChair_Stack6", "Kit_StackChair_Stack6_Charcoal", "Kit_StackChair_Stack6_Teal",
    "Kit_PanelFreestanding_1350", "Kit_PanelFreestanding_1650"
}};

struct OfficeRecordBounds final {
    float halfWidth = 0.f, depth = 0.f, height = 0.f;
    float maxZ = 0.f, meshWidth = 0.f, centreX = 0.f, centreZ = 0.f;
    std::optional<float> top;
};

struct OfficeRecordKit final {
    // Unity resolves model availability and sidecar metadata independently.
    bool available = false;
    std::optional<OfficeRecordBounds> bounds;
};

struct OfficeRecordsKits final {
    std::array<OfficeRecordKit, OfficeRecordKitNames.size()> kits;

    const OfficeRecordKit& At(OfficeRecordAsset asset) const {
        return kits[static_cast<std::size_t>(asset)];
    }
};

}  // namespace frontrooms::migration
