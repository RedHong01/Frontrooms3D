#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <cmath>

namespace frontrooms::migration {

enum class ModuleEdge : std::uint8_t { Wall, Open, Arch, Door };
enum class ModuleTrigger : std::uint8_t { None, Alarm };
enum class ModuleFinish : std::uint8_t { Zone, Run };
enum class ModulePlacement : std::uint8_t { Room, Corridor };
enum class ModuleColumns : std::uint8_t { Auto, None, Custom };
enum class ModuleFill : std::uint8_t { None, Auto, Office, Pile };
enum class ModuleMarkerKind : std::uint8_t { KeySpot, RelayEntry, StationBeacon, Placard, StationEntrance, StationArch };
enum class ModuleSide : std::uint8_t { South, North, West, East };

struct ModuleProp final {
    std::string kit;
    float x = 0, z = 0, y = 0, yaw = 0;
    bool noCollider = false;
};

struct ModuleColumn final {
    std::int32_t x = 0, y = 0;
    bool large = false;
};

struct ModuleMarker final {
    ModuleMarkerKind kind = ModuleMarkerKind::KeySpot;
    float x = 0, z = 0, y = 0, yaw = 0;
    std::string tag, host;
};

struct ModuleEdgeRecord final {
    ModuleSide side = ModuleSide::South;
    std::int32_t index = 0;
    float archWidth = 0;
};

// Unity's serialized RoomModuleData. The catalog provides identity and order.
// Pool plans carry additional runtime-only data and are outside room stamping.
struct RoomModuleData final {
    std::string id, name;
    std::int32_t width = 3, depth = 3;
    ZoneHeight height = ZoneHeight::Standard;
    ZoneTheme theme = ZoneTheme::Level0;

    std::vector<ModuleEdge> south, north, west, east, innerEast, innerNorth;
    std::vector<ModuleEdgeRecord> edgeRecords;
    ModuleColumns columns = ModuleColumns::Auto;
    std::vector<ModuleColumn> customColumns;
    ModuleFill fill = ModuleFill::Auto;
    std::vector<ModuleProp> props;
    std::vector<ModuleMarker> markers;
    std::vector<ModuleLamp> lamps;

    float weight = 1.0f;
    bool allowRotate = true;
    std::int32_t minTier = 0, maxTier = 4;
    ModulePlacement placement = ModulePlacement::Room;
    ModuleTrigger trigger = ModuleTrigger::None;
    ModuleFinish finish = ModuleFinish::Zone;
    bool backOfHouse = false;

    float WidthMetres() const noexcept { return width * MapConstants::CellSizeMeters; }
    float DepthMetres() const noexcept { return depth * MapConstants::CellSizeMeters; }

    void Normalize() {
        const auto limit = placement == ModulePlacement::Corridor ? 9 : MapConstants::ChunkCells;
        width = std::clamp(width, 1, limit);
        depth = std::clamp(depth, 1, limit);
        if (theme == ZoneTheme::Office) height = ZoneHeight::Standard;
        south.resize(width, ModuleEdge::Wall);
        north.resize(width, ModuleEdge::Wall);
        west.resize(depth, ModuleEdge::Wall);
        east.resize(depth, ModuleEdge::Wall);
        innerEast.resize((width - 1) * depth, ModuleEdge::Open);
        innerNorth.resize(width * (depth - 1), ModuleEdge::Open);
        lamps.resize(width * depth, ModuleLamp::Auto);
        weight = weight > 0.0f ? std::min(weight, 1000.0f) : 0.0f;
        minTier = std::clamp(minTier, 0, 9);
        maxTier = std::clamp(maxTier, minTier, 9);
    }

    ModuleEdge EdgeAt(std::int32_t i, std::int32_t j, std::int32_t dx, std::int32_t dy) const noexcept {
        if (dx == 1) return i == width - 1 ? east[j] : innerEast[i + j * (width - 1)];
        if (dx == -1) return i == 0 ? west[j] : innerEast[i - 1 + j * (width - 1)];
        if (dy == 1) return j == depth - 1 ? north[i] : innerNorth[i + j * width];
        return j == 0 ? south[i] : innerNorth[i + (j - 1) * width];
    }

    void SetEdge(std::int32_t i, std::int32_t j, std::int32_t dx, std::int32_t dy, ModuleEdge kind) noexcept {
        if (dx == 1) {
            if (i == width - 1) east[j] = kind;
            else innerEast[i + j * (width - 1)] = kind;
        } else if (dx == -1) {
            if (i == 0) west[j] = kind;
            else innerEast[i - 1 + j * (width - 1)] = kind;
        } else if (dy == 1) {
            if (j == depth - 1) north[i] = kind;
            else innerNorth[i + j * width] = kind;
        } else {
            if (j == 0) south[i] = kind;
            else innerNorth[i + (j - 1) * width] = kind;
        }
    }

    ModuleLamp LampAt(std::int32_t i, std::int32_t j) const noexcept { return lamps[i + j * width]; }

    // Normalize before rotating, as the Unity generator does.
    RoomModuleData Rotated(std::int32_t quarterTurns) const {
        auto result = *this;
        const auto turns = ((quarterTurns % 4) + 4) % 4;
        for (auto turn = 0; turn < turns; ++turn) result = result.RotatedOnce();
        return result;
    }

    EdgeKind ToEdge(ModuleEdge edge) const noexcept {
        switch (edge) {
        case ModuleEdge::Open: return EdgeKind::Open;
        case ModuleEdge::Arch: return EdgeKind::Arch;
        case ModuleEdge::Door: return trigger == ModuleTrigger::None ? EdgeKind::Wall : EdgeKind::Door;
        default: return EdgeKind::Wall;
        }
    }

private:
    RoomModuleData RotatedOnce() const {
        auto result = *this;
        result.width = depth;
        result.depth = width;
        result.south.clear();
        result.north.clear();
        result.west.clear();
        result.east.clear();
        result.innerEast.clear();
        result.innerNorth.clear();
        result.lamps.clear();
        result.Normalize();

        for (auto j = 0; j < depth; ++j) {
            for (auto i = 0; i < width; ++i) {
                const auto x = j, y = width - 1 - i;
                result.lamps[x + y * result.width] = LampAt(i, j);
                result.SetEdge(x, y, 0, -1, EdgeAt(i, j, 1, 0));
                result.SetEdge(x, y, 1, 0, EdgeAt(i, j, 0, 1));
                result.SetEdge(x, y, 0, 1, EdgeAt(i, j, -1, 0));
                result.SetEdge(x, y, -1, 0, EdgeAt(i, j, 0, -1));
            }
        }

        for (auto& record : result.edgeRecords) {
            switch (record.side) {
            case ModuleSide::East: record.side = ModuleSide::South; break;
            case ModuleSide::West: record.side = ModuleSide::North; break;
            case ModuleSide::North:
                record.side = ModuleSide::East;
                record.index = width - 1 - record.index;
                break;
            case ModuleSide::South:
                record.side = ModuleSide::West;
                record.index = width - 1 - record.index;
                break;
            }
        }
        const auto widthMetres = WidthMetres();
        const auto rotatePosition = [widthMetres](auto& item) {
            const auto oldX = item.x;
            item.x = item.z;
            item.z = widthMetres - oldX;
            item.yaw = std::fmod(item.yaw + 90.0f, 360.0f);
        };
        for (auto& prop : result.props) rotatePosition(prop);
        for (auto& column : result.customColumns) {
            const auto oldX = column.x;
            column.x = column.y;
            column.y = width - oldX;
        }
        for (auto& marker : result.markers) rotatePosition(marker);
        return result;
    }
};

}  // namespace frontrooms::migration
