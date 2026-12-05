#pragma once

#include "FrontRoomsMapHash.hpp"
#include "FrontRoomsRoomMarkerPlan.hpp"

#include <string_view>

namespace frontrooms::migration {

class OfficeDressRandom final {
public:
    explicit constexpr OfficeDressRandom(std::int32_t seed)
        : state_(std::uint32_t(seed) * 2654435761u + 0x9E3779B9u) {
        if (state_ == 0u) state_ = 1u;
    }

    constexpr float Next() { return (MapHash::Next(state_) & 0xFFFFFFu) / 16777216.f; }
    constexpr float Range(float min, float max) { return min + (max - min) * Next(); }
    constexpr std::int32_t Range(std::int32_t min, std::int32_t max) {
        const auto count = max - min;
        return min + std::min(count - 1, static_cast<std::int32_t>(Next() * count));
    }
    constexpr bool Chance(float probability) { return Next() < probability; }
    constexpr std::uint32_t State() const { return state_; }

private:
    std::uint32_t state_;
};

enum class OfficeNodeKind : std::uint8_t { Group, Kit };
enum class OfficeArtHook : std::uint8_t { None, DeskScreen, WallRowOutlets, PodFloorFeed, OccludeWallOutlets };

struct OfficeDressNode final {
    std::int32_t parent = -1;
    OfficeNodeKind kind = OfficeNodeKind::Kit;
    std::string_view name, label;
    roomMarkers::Point position;
    float yaw = 0.f;
    bool colliders = true;
    OfficeArtHook hook = OfficeArtHook::None;
};

struct OfficeWorkstation final {
    std::int32_t node = -1;
    float width = 0.f, side = 0.f;
};

struct OfficeDressPlan final {
    // The desk chair hash uses the original dress graph's node index. Layout
    // can prepend wall units as the source does, or append a subtree at an
    // existing offset without renumbering the next workstation.
    std::int32_t firstNode = 0;
    std::vector<OfficeDressNode> nodes;
    std::vector<OfficeWorkstation> stations{};

    std::int32_t Add(OfficeDressNode node) {
        const auto index = firstNode + static_cast<std::int32_t>(nodes.size());
        nodes.push_back(node);
        return index;
    }
};

struct OfficeKitProfile final {
    // Values come from the desk, PC and short panel sidecars. These are
    // the Unity source's documented fallbacks when those records are absent.
    float deskDepth = .762f, deskTop = .74f, pcTop = .13f, endPanelWidth = .762f;
    bool hasPC = false, hasNavyChair = false, hasArmedChair = false, hasPoweredSpine = false;
};

inline std::string_view OfficeChair(std::uint32_t room, std::int32_t station, const OfficeKitProfile& kits) {
    constexpr std::uint32_t NavyShare = 1288490189u;
    constexpr std::uint32_t ArmedShare = 644245094u;
    const auto choice = MapHash::Mix(room ^ MapHash::Mix(std::uint32_t(station) + 0x9E3779B9u));
    if (choice < ArmedShare && kits.hasArmedChair) return "Kit_TaskChair_Armed";
    if (room < NavyShare && kits.hasNavyChair) return "Kit_TaskChair_Navy";
    return "Kit_TaskChair";
}

inline void AppendOfficeDesktop(OfficeDressPlan& out, std::int32_t station, float stationWidth, float side,
                                OfficeDressRandom& rng, const OfficeKitProfile& kits, bool forcePC = false) {
    const auto Kit = [&](std::string_view name, roomMarkers::Point at, float yaw, bool colliders = true,
                         OfficeArtHook hook = OfficeArtHook::None) {
        out.Add({station, OfficeNodeKind::Kit, name, {}, at, yaw, colliders, hook});
    };
    const float deskZ = kits.deskDepth * .5f + .045f;
    const float top = kits.deskTop;
    const float monitorX = side * stationWidth * .16f;
    float monitorY = top;
    if ((forcePC || rng.Chance(.5f)) && kits.hasPC) {
        Kit("Kit_PCDesktop", {monitorX, top, deskZ - .1f}, rng.Range(-3.f, 3.f));
        monitorY += kits.pcTop;
    }
    Kit("Kit_CRTMonitor", {monitorX, monitorY, deskZ - .1f}, rng.Range(-9.f, 9.f), true, OfficeArtHook::DeskScreen);
    const float keyboardX = monitorX + rng.Range(-.04f, .04f);
    Kit("Kit_Keyboard", {keyboardX, top, deskZ + .2f}, rng.Range(-6.f, 6.f), false);
    Kit("Kit_Mouse", {monitorX + .3f, top, deskZ + .22f}, rng.Range(-30.f, 30.f), false);
    if (rng.Chance(.6f)) {
        const float paperZ = deskZ + rng.Range(-.12f, .12f);
        Kit("Kit_PaperStack", {-side * stationWidth * .3f, top, paperZ}, rng.Range(-25.f, 25.f), false);
    }
    if (rng.Chance(.45f))
        Kit("Kit_DeskPhone", {-side * stationWidth * .1f, top, deskZ - .18f}, rng.Range(-20.f, 20.f), false);
    if (rng.Chance(.35f))
        Kit("Kit_Binders", {-side * stationWidth * .38f, top, deskZ - .24f}, rng.Range(-5.f, 5.f), false);
}

inline void AppendOfficeWorkstation(OfficeDressPlan& out, std::int32_t station, float stationWidth,
                                    OfficeDressRandom& rng, std::uint32_t chairs, const OfficeKitProfile& kits) {
    const float deskZ = kits.deskDepth * .5f + .045f;
    out.Add({station, OfficeNodeKind::Kit, "Kit_OfficeDesk", {}, {0.f, 0.f, deskZ}});
    const float side = rng.Chance(.5f) ? -1.f : 1.f;
    out.stations.push_back({station, stationWidth, side});
    if (!rng.Chance(.12f))
        AppendOfficeDesktop(out, station, stationWidth, side, rng, kits);
    if (rng.Chance(.85f)) {
        const float chairZ = deskZ + kits.deskDepth * .5f + rng.Range(.15f, .55f);
        const float chairX = rng.Range(-.25f, .25f);
        out.Add({station, OfficeNodeKind::Kit, OfficeChair(chairs, station, kits), {},
            {chairX, 0.f, chairZ}, 180.f + rng.Range(-50.f, 50.f)});
    }
    if (rng.Chance(.5f))
        out.Add({station, OfficeNodeKind::Kit, "Kit_TrashBin", {},
            {side * stationWidth * .36f, 0.f, deskZ - .12f}, rng.Range(0.f, 360.f)});
}

struct OfficeRunShape final {
    std::int32_t columns = 0, rows = 0;
    float stationWidth = 0.f, stationDepth = 0.f;
    bool wallRow = false, tallSpine = false;

    constexpr float HalfWidth() const { return columns * stationWidth * .5f; }
    constexpr float Spine() const { return wallRow || rows == 2 ? 0.f : -stationDepth * .5f; }
};

inline roomMarkers::Point OfficePodFloorFeed(const OfficeRunShape& run) {
    // The 64 mm end post, 50 mm gap and half the tombstone's depth.
    return {-(run.HalfWidth() + .064f * .5f + .05f + .038f), 0.f, run.Spine()};
}

inline void AppendOfficeRun(OfficeDressPlan& out, std::int32_t runNode, OfficeRunShape run,
                            OfficeDressRandom& rng, std::uint32_t chairs, const OfficeKitProfile& kits) {
    if (run.columns <= 0 || run.rows <= 0 || run.rows > 2) return;
    const float half = run.HalfWidth(), spine = run.Spine();
    const auto Kit = [&](std::string_view name, roomMarkers::Point at, float yaw, bool colliders,
                         std::string_view label, OfficeArtHook hook = OfficeArtHook::None) {
        out.Add({runNode, OfficeNodeKind::Kit, name, label, at, yaw, colliders, hook});
    };
    for (std::int32_t row = 0; row < run.rows; ++row) {
        const float facing = row == 0 ? 1.f : -1.f;
        for (std::int32_t column = 0; column < run.columns; ++column) {
            const auto station = out.Add({runNode, OfficeNodeKind::Group, "workstation", {},
                {-half + run.stationWidth * (column + .5f), 0.f, spine}, facing > 0.f ? 0.f : 180.f, false});
            AppendOfficeWorkstation(out, station, run.stationWidth, rng, chairs, kits);
        }
        const float z = spine + facing * (kits.endPanelWidth * .5f + .035f);
        for (std::int32_t column = 0; column <= run.columns; ++column)
            Kit("Kit_CubiclePanelShort", {-half + run.stationWidth * column, 0.f, z}, 90.f, true,
                column == 0 || column == run.columns ? "end panel" : "divider panel");
    }
    const bool powered = !run.wallRow && !run.tallSpine && kits.hasPoweredSpine;
    for (std::int32_t column = 0; column < run.columns; ++column) {
        const auto panel = run.tallSpine ? "Kit_CubiclePanelTall" :
            powered && column == 0 ? "Kit_CubiclePanel_Powered" : "Kit_CubiclePanel";
        Kit(panel, {-half + run.stationWidth * (column + .5f), 0.f, spine}, 0.f, true, "spine panel");
    }
    for (std::int32_t column = 0; column <= run.columns; ++column) {
        const auto hook = column < run.columns ? OfficeArtHook::None :
            run.wallRow ? OfficeArtHook::WallRowOutlets : OfficeArtHook::PodFloorFeed;
        Kit(run.tallSpine ? "Kit_PanelPostTall" : "Kit_PanelPost",
            {-half + run.stationWidth * column, 0.f, spine}, 0.f, false, "panel post", hook);
    }
}

}  // namespace frontrooms::migration
