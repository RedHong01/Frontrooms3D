#pragma once

#include "FrontRoomsWallFixturePlan.hpp"
#include "FrontRoomsMapGenerator.hpp"
#include <bit>
#include <optional>

namespace frontrooms::wallfixture {
using migration::MapGenerator;
using migration::RoomModuleData;

struct Aperture { float from=0, to=0, bottom=0, top=0; };

// Each Unity BuildEdge owns its chunk's east or north edge. A west/south
// perimeter cap used to close a missing UE neighbour never owns another set.
template<class SkipSide>
void AppendFaces(std::vector<WallFace>& into, const ChunkSnapshot& chunk, MapGenerator& generator,
                 GridCoord a, bool north, EdgeKind kind, Aperture opening, CellRect startArea,
                 bool hasTransition, const SkipSide& skipSide) {
    const GridCoord b{a.x + !north, a.y + north};
    if (kind == EdgeKind::Open || startArea.Contains(a.x,a.y) || startArea.Contains(b.x,b.y)) return;
    const int originX = chunk.coord.x * MapConstants::ChunkCells;
    const int originZ = chunk.coord.y * MapConstants::ChunkCells;
    const Point start{(a.x-originX+!north)*MapConstants::CellSizeMeters, 0,
                      (a.y-originZ+north)*MapConstants::CellSizeMeters};
    const Point along = north ? Right : Forward;
    const Point across = north ? Forward : Right;
    const auto rawId = (std::uint64_t(std::uint32_t(a.x))<<33) ^
                       (std::uint64_t(std::uint32_t(a.y)&0x7fffffffU)<<1) ^ std::uint64_t(!north);
    const auto zoneA = generator.ZoneOf(a), zoneB = generator.ZoneOf(b);
    for (std::uint8_t side=0; side<2; ++side) {
        const auto cell = side ? b : a;
        if (skipSide(cell)) continue;
        const auto& zone = side ? zoneB : zoneA;
        WallFace face;
        face.normal = across * (side ? 1.f : -1.f);
        face.start = start + face.normal*.08f;
        face.direction = along;
        face.kind = kind;
        face.openFrom=opening.from; face.openTo=opening.to;
        face.openBottom=opening.bottom; face.openTop=opening.top;
        face.edgeId=std::bit_cast<std::int64_t>(rawId);
        face.side=side;
        face.cell=cell;
        int x=cell.x-originX, z=cell.y-originZ;
        face.foreign = x<0 || z<0 || x>=MapConstants::ChunkCells || z>=MapConstants::ChunkCells;
        if (!face.foreign) face.room=RoomOf(chunk,x,z);
        face.zone=zone.id;
        face.theme=zone.theme;
        face.height=zone.height;
        face.ceiling=MapConstants::CeilingMeters(zone.height);
        face.zoneBorder=zoneA.id!=zoneB.id;
        face.baseTop=hasTransition && zone.theme==ZoneTheme::Office ? .1f : 0.f;
        into.push_back(face);
    }
}
struct KitExtent { float x0,z0,x1,z1,height; };
struct ChunkRules {
    std::array<ZoneTheme,MapConstants::CellsPerChunk> themes;
    std::vector<std::uint8_t> dressed;
    std::vector<KeepOut> keepOut;
};

template<class FindExtent>
ChunkRules ReadChunkRules(const ChunkSnapshot& chunk, MapGenerator& generator, const FindExtent& findExtent) {
    ChunkRules result;
    const int originX=chunk.coord.x*MapConstants::ChunkCells;
    const int originZ=chunk.coord.y*MapConstants::ChunkCells;
    for (int z=0; z<MapConstants::ChunkCells; ++z)
        for (int x=0; x<MapConstants::ChunkCells; ++x)
            result.themes[LocalIndex(x,z)]=generator.ZoneOf({originX+x,originZ+z}).theme;
    result.dressed.resize(chunk.rooms.size());
    for (std::size_t i=0; i<chunk.rooms.size(); ++i) {
        const auto& room=chunk.rooms[i];
        const auto* module=generator.ModuleOf(chunk,i);
        bool dressed=chunk.RoomIntact(i) && (!module || module->fill!=migration::ModuleFill::None);
        const auto first=generator.ZoneOf({originX+room.x, originZ+room.y});
        for (int z=room.y; dressed && z<room.y+room.h; ++z)
            for (int x=room.x; dressed && x<room.x+room.w; ++x) {
                const auto zone=generator.ZoneOf({originX+x,originZ+z});
                dressed=zone.height==first.height && zone.theme==first.theme;
            }
        result.dressed[i]=dressed;
        if (!module) continue;
        const float ox=room.x*MapConstants::CellSizeMeters, oz=room.y*MapConstants::CellSizeMeters;
        for (const auto& prop:module->props) {
            if (prop.kit.empty() || prop.y>2.1f) continue;
            const auto bounds=findExtent(prop.kit);
            if (!bounds) continue;
            const double angle=prop.yaw*(3.14159265358979323846/180.);
            const float c=float(std::cos(angle)), s=float(std::sin(angle));
            float x0=std::numeric_limits<float>::max(), z0=x0, x1=-x0, z1=-z0;
            for (float x:{bounds->x0,bounds->x1})
                for (float z:{bounds->z0,bounds->z1}) {
                    const float px=prop.x+x*c+z*s, pz=prop.z-x*s+z*c;
                    x0=std::min(x0,px); x1=std::max(x1,px);
                    z0=std::min(z0,pz); z1=std::max(z1,pz);
                }
            result.keepOut.push_back({ox+x0,oz+z0,ox+x1,oz+z1,prop.y,prop.y+bounds->height});
        }
        for (const auto& marker:module->markers) {
            if (marker.kind!=migration::ModuleMarkerKind::RelayEntry) continue;
            const float x=ox+marker.x, z=oz+marker.z;
            result.keepOut.push_back({x-.8f,z-.8f,x+.8f,z+.8f,0,2.1f});
        }
    }
    if (chunk.hasKey && chunk.keySpot)
        result.keepOut.push_back({chunk.keyX-.6f,chunk.keyZ-.6f,chunk.keyX+.6f,chunk.keyZ+.6f,0,2.1f});
    return result;
}
} // namespace frontrooms::wallfixture
