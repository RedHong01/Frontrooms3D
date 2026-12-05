#pragma once

#include "FrontRoomsOfficeDressing.hpp"
#include "FrontRoomsRoomFurnishing.hpp"

#include <bit>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <span>

namespace frontrooms::migration {

struct OfficeTerminalRoom final {
    std::size_t index;
    GridCoord zone;
    roomMarkers::Point site;
    std::int32_t seed;
};

// The input plans have the original chunk room indices. Excluded rooms carry empty plans.
inline std::optional<OfficeTerminalRoom> FindOfficeTerminalRoom(const ChunkSnapshot& chunk,
    std::span<const RoomFurnishingPlan> plans, std::int32_t floorSeed,
    std::optional<GridCoord> originalKeySite = std::nullopt) {
    const auto& zone = chunk.ownZone;
    if (zone.theme != ZoneTheme::Office || !chunk.hasKey || MapGenerator::ChunkOf(originalKeySite.value_or(chunk.keySiteCell)) != chunk.coord)
        return std::nullopt;
    constexpr float Cell = MapConstants::CellSizeMeters;
    const roomMarkers::Point site{zone.siteX - chunk.coord.x * MapConstants::ChunkSizeMeters, 0.f,
        zone.siteZ - chunk.coord.y * MapConstants::ChunkSizeMeters};
    std::optional<OfficeTerminalRoom> selected;
    float distance = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < std::min(plans.size(), chunk.rooms.size()); ++index) {
        const auto& plan = plans[index];
        if (!plan.eligible || plan.kind != RoomFillKind::Office || !chunk.RoomIntact(index)) continue;
        const auto& room = chunk.rooms[index];
        if (chunk.zone[LocalIndex(room.x, room.y)] != zone.id) continue;
        const float dx = (room.x + room.w * .5f) * Cell - site.x;
        const float dz = (room.y + room.h * .5f) * Cell - site.z;
        const float squared = dx * dx + dz * dz;
        if (squared >= distance) continue;
        distance = squared;
        selected = OfficeTerminalRoom{index, zone.id, site, floorSeed};
    }
    return selected;
}

struct OfficeTerminalBox final {
    roomMarkers::Point centre;
    roomMarkers::Point half;
    float yaw = 0.f;
};

struct OfficeTerminalSetup final {
    OfficeDressPlan dressing;
    OfficeTerminalBox stand;
    std::vector<bool> omitted;
    std::int32_t station = -1, monitor = -1;
};

namespace office_terminal_detail {

struct Pose {
    roomMarkers::Point at;
    float yaw = 0.f;
};

inline roomMarkers::Point Facing(float degrees) {
    const float radians = degrees * (std::numbers::pi_v<float> / 180.f);
    return {std::sin(radians), 0.f, std::cos(radians)};
}

inline roomMarkers::Point ToRoom(const Pose& pose, roomMarkers::Point point) {
    const auto forward = Facing(pose.yaw);
    return {pose.at.x + point.x * forward.z + point.z * forward.x, pose.at.y + point.y,
        pose.at.z - point.x * forward.x + point.z * forward.z};
}

inline std::vector<Pose> Poses(const OfficeDressPlan& plan) {
    std::vector<Pose> poses;
    poses.reserve(plan.nodes.size());
    for (const auto& node : plan.nodes) {
        if (node.parent < 0) poses.push_back({node.position, node.yaw});
        else {
            const Pose& parent = poses[node.parent - plan.firstNode];
            poses.push_back({ToRoom(parent, node.position), parent.yaw + node.yaw});
        }
    }
    return poses;
}

inline OfficeTerminalBox ToRoom(const Pose& pose, const OfficeTerminalBox& local) {
    return {ToRoom(pose, local.centre), local.half, pose.yaw + local.yaw};
}

inline float Projection(const OfficeTerminalBox& box, roomMarkers::Point axis) {
    const auto direction = Facing(box.yaw);
    return box.half.x * std::abs(direction.z * axis.x - direction.x * axis.z) +
        box.half.z * std::abs(direction.x * axis.x + direction.z * axis.z);
}

inline bool Overlaps(const OfficeTerminalBox& a, const OfficeTerminalBox& b) {
    constexpr float Contact = .00001f;
    if (std::abs(a.centre.y - b.centre.y) >= a.half.y + b.half.y - Contact) return false;
    const auto aForward = Facing(a.yaw), bForward = Facing(b.yaw);
    const roomMarkers::Point axes[] = {aForward, {aForward.z, 0.f, -aForward.x},
        bForward, {bForward.z, 0.f, -bForward.x}};
    for (const auto axis : axes) {
        const float distance = (a.centre.x - b.centre.x) * axis.x + (a.centre.z - b.centre.z) * axis.z;
        if (std::abs(distance) >= Projection(a, axis) + Projection(b, axis) - Contact) return false;
    }
    return true;
}

inline bool InFloor(const OfficeTerminalBox& box, RoomFurnishingRect floor) {
    constexpr float Contact = .00001f;
    const auto x = Projection(box, {1.f, 0.f, 0.f}), z = Projection(box, {0.f, 0.f, 1.f});
    return box.centre.x - x >= floor.minX - Contact && box.centre.x + x <= floor.maxX + Contact &&
        box.centre.z - z >= floor.minZ - Contact && box.centre.z + z <= floor.maxZ + Contact;
}

inline std::int32_t Prepare(OfficeDressPlan& dressing, const OfficeWorkstation& station,
    const OfficeKitProfile& kits, const OfficeTerminalRoom& host) {
    auto& nodes = dressing.nodes;
    std::int32_t monitor = -1;
    bool hasPC = false;
    for (const auto& node : nodes) {
        if (node.parent != station.node) continue;
        if (node.name == "Kit_CRTMonitor") monitor = dressing.firstNode + static_cast<std::int32_t>(&node - nodes.data());
        if (node.name == "Kit_PCDesktop") hasPC = true;
    }
    constexpr std::int32_t TerminalSalt = 0x7465726d;
    OfficeDressRandom forced(std::bit_cast<std::int32_t>(MapHash::Hash(host.seed, host.zone.x, host.zone.y, TerminalSalt)));
    if (monitor < 0) {
        const auto first = static_cast<std::int32_t>(nodes.size());
        AppendOfficeDesktop(dressing, station.node, station.width, station.side, forced, kits, true);
        // The shared desktop assembly records PC then CRT.
        monitor = dressing.firstNode + first + 1;
    } else if (!hasPC) {
        auto& crt = nodes[monitor - dressing.firstNode];
        const auto position = crt.position;
        crt.position.y += kits.pcTop;
        dressing.Add({station.node, OfficeNodeKind::Kit, "Kit_PCDesktop", {}, position, forced.Range(-3.f, 3.f)});
    }
    for (auto& node : nodes) {
        if (node.parent != station.node) continue;
        if (node.name == "Kit_CRTMonitor" || node.name == "Kit_PCDesktop" ||
            node.name == "Kit_Keyboard" || node.name == "Kit_Mouse")
            node.position.z += .03f;
    }
    return monitor;
}

template <class Colliders>
bool Clear(OfficeTerminalSetup& setup, const RoomFurnishingPlan& room, Colliders& colliders) {
    if (!InFloor(setup.stand, room.floor)) return false;
    for (const auto rect : room.obstacles) {
        const OfficeTerminalBox obstacle{{(rect.minX + rect.maxX) * .5f, room.ceiling * .5f, (rect.minZ + rect.maxZ) * .5f},
            {(rect.maxX - rect.minX) * .5f, room.ceiling * .5f, (rect.maxZ - rect.minZ) * .5f}};
        if (Overlaps(setup.stand, obstacle)) return false;
    }

    const auto poses = Poses(setup.dressing);
    const auto& nodes = setup.dressing.nodes;
    setup.omitted.resize(nodes.size(), false);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto& node = nodes[index];
        if (node.kind != OfficeNodeKind::Kit || !node.colliders) continue;
        const bool chair = node.name.starts_with("Kit_TaskChair");
        if (chair && node.parent == setup.station) {
            setup.omitted[index] = true;
            continue;
        }
        for (const auto local : colliders(node.name)) {
            if (!Overlaps(setup.stand, ToRoom(poses[index], local))) continue;
            if (!chair) return false;
            setup.omitted[index] = true;
            break;
        }
    }
    return true;
}

} // namespace office_terminal_detail

template <class Colliders>
std::optional<OfficeTerminalSetup> PlanOfficeTerminalSetup(const OfficeDressPlan& normal,
    const RoomFurnishingPlan& room, const OfficeKitProfile& kits, const OfficeTerminalRoom& host, Colliders colliders) {
    using namespace office_terminal_detail;
    if (!kits.hasPC || room.kind != RoomFillKind::Office) return std::nullopt;
    const auto poses = Poses(normal);
    std::optional<OfficeTerminalSetup> selected;
    float best = std::numeric_limits<float>::max();
    for (const auto& station : normal.stations) {
        const auto& pose = poses[station.node - normal.firstNode];
        const float dx = pose.at.x - host.site.x, dz = pose.at.z - host.site.z;
        const float distance = dx * dx + dz * dz;
        if (distance >= best) continue;
        OfficeTerminalSetup candidate;
        candidate.dressing = normal;
        candidate.station = station.node;
        candidate.monitor = Prepare(candidate.dressing, station, kits, host);
        const auto monitorX = candidate.dressing.nodes[candidate.monitor - normal.firstNode].position.x;
        const float deskFront = kits.deskDepth + .045f;
        candidate.stand = ToRoom(pose, {{monitorX, .9f, deskFront + .45f}, {.4f, .9f, .45f}});
        if (!Clear(candidate, room, colliders)) continue;
        best = distance;
        selected = std::move(candidate);
    }
    return selected;
}

} // namespace frontrooms::migration
