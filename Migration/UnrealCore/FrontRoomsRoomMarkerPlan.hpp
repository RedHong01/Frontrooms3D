#pragma once

#include "FrontRoomsMapData.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

namespace frontrooms::migration::roomMarkers {

inline constexpr std::int32_t OrientationSalt = 401;

constexpr std::uint32_t Hash(std::int32_t seed, GridCoord room, std::int32_t salt = OrientationSalt) {
    auto h = std::uint32_t(seed) * 0x9E3779B1u + std::uint32_t(salt) * 0x85EBCA77u;
    h ^= std::uint32_t(room.x) * 0xC2B2AE3Du;
    h = std::rotl(h, 13);
    h *= 0x27D4EB2Fu;
    h ^= std::uint32_t(room.y) * 0x165667B1u;
    h = std::rotl(h, 17);
    h *= 0x9E3779B1u;
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    return h ^ (h >> 16);
}

constexpr float YawFor(bool stripAlongZ, std::int32_t seed, GridCoord room, std::int32_t salt = OrientationSalt) {
    return (stripAlongZ ? 90.f : 0.f) + ((Hash(seed, room, salt) & 0x10000u) ? 180.f : 0.f);
}


enum class SpaceKind : std::uint8_t { Room, Hall, Station, Stair };
enum class LampKind : std::uint8_t { Troffer, Pendant, Wrap, Square };
enum EdgeBit : std::uint8_t { East = 1, North = 2, West = 4, South = 8 };

struct CellFacts {
    GridCoord cell;
    float ceiling = 0.f;
    bool lamp = false;
    LampKind lampKind = LampKind::Troffer;
    bool exitFront = false;
    bool run = false;
    bool southPendant = false;
    std::uint8_t open = 0;
    std::uint8_t header = 0;
};

struct Point { float x = 0.f, y = 0.f, z = 0.f; };
struct Rect { float minX, minZ, maxX, maxZ; };
struct Disc { float x, z, radius; };

struct Choice {
    GridCoord cell;
    int tile = -1;
    Point local;
    float yaw = 0.f;
    float score = 0.f;
    int relax = 0;
    bool found = false;
};

namespace detail {
    inline constexpr float Tile = .6f, Cell = MapConstants::CellSizeMeters, HeaderHalf = .10f;
    inline constexpr int TileCount = 5;
    inline constexpr float PlateHalfLong = .060f, PlateHalfShort = .036f;
    inline constexpr float LampClearance = .10f, StructureClearance = .15f, PileClearance = .30f, RenovationClearance = .30f;
    inline constexpr float TieEpsilon = 1.e-4f;
    inline constexpr std::array<GridCoord, 4> Neighbours{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};

    inline float Length(float x, float z) { return std::sqrt(x * x + z * z); }

    inline float Gap(float x, float z, float hx, float hz, Rect r) {
        const float dx = std::max(r.minX - (x + hx), x - hx - r.maxX);
        const float dz = std::max(r.minZ - (z + hz), z - hz - r.maxZ);
        if (dx < 0.f && dz < 0.f) return std::max(dx, dz);
        if (dx < 0.f) return dz;
        if (dz < 0.f) return dx;
        return Length(dx, dz);
    }

    inline bool PlateClear(float x, float z, Rect r, float clear) {
        return Gap(x, z, PlateHalfLong, PlateHalfShort, r) >= clear && Gap(x, z, PlateHalfShort, PlateHalfLong, r) >= clear;
    }

    inline float DiscGap(float x, float z, float hx, float hz, Disc disc) {
        return Length(std::max(0.f, std::abs(disc.x - x) - hx), std::max(0.f, std::abs(disc.z - z) - hz));
    }

    inline bool DiscClear(float x, float z, Disc disc) {
        return DiscGap(x, z, PlateHalfLong, PlateHalfShort, disc) >= disc.radius &&
               DiscGap(x, z, PlateHalfShort, PlateHalfLong, disc) >= disc.radius;
    }

    inline float LensPenalty(int a, int b) {
        if (a == 2 && (b == 1 || b == 4)) return .8f;
        if ((a == 1 || a == 3) && (b == 2 || b == 3)) return .8f;
        if ((a == 1 || a == 3) && (b == 1 || b == 4)) return .4f;
        return 0.f;
    }

    // Next to one lamp of a square pair, tiles (2, 1) and (2, 3). The tile between them is kept out.
    inline float SquareLensPenalty(int a, int b) {
        if (a == 2 && (b == 0 || b == 2 || b == 4)) return .8f;
        if ((a == 1 || a == 3) && (b == 1 || b == 3)) return .8f;
        return a == 1 || a == 3 ? .4f : 0.f;
    }

    struct NearestKeepouts {
        std::vector<Rect> structures, renovations;
        std::vector<Disc> piles;
    };

    inline bool TileFree(const CellFacts& f, int a, int b, float x, float z, float x0, float z0, int relax,
                         const NearestKeepouts& near) {
        const float lampClear = relax < 3 ? LampClearance : 0.f;
        if (f.lamp) {
            if (f.lampKind == LampKind::Pendant) {
                if (a == 2 || (f.exitFront && b == 2)) return false;
            } else {
                const Rect lens = f.lampKind == LampKind::Wrap
                    ? Rect{x0 + 1.375f, z0 + 1.1825f, x0 + 1.625f, z0 + 2.4175f}
                    : f.lampKind == LampKind::Square
                    ? Rect{x0 + 1.188f, z0 + .588f, x0 + 1.812f, z0 + 2.412f}
                    : Rect{x0 + 1.188f, z0 + 1.188f, x0 + 1.812f, z0 + 2.412f};
                if (!PlateClear(x, z, lens, lampClear)) return false;
            }
        }
        if (f.southPendant && a == 2 && b == 0) return false;
        if ((f.header & East) && !PlateClear(x, z, {x0+Cell-HeaderHalf,z0,x0+Cell+HeaderHalf,z0+Cell}, StructureClearance)) return false;
        if ((f.header & West) && !PlateClear(x, z, {x0-HeaderHalf,z0,x0+HeaderHalf,z0+Cell}, StructureClearance)) return false;
        if ((f.header & North) && !PlateClear(x, z, {x0,z0+Cell-HeaderHalf,x0+Cell,z0+Cell+HeaderHalf}, StructureClearance)) return false;
        if ((f.header & South) && !PlateClear(x, z, {x0,z0-HeaderHalf,x0+Cell,z0+HeaderHalf}, StructureClearance)) return false;
        if (relax < 1 && f.exitFront && z + PlateHalfLong > z0 + Cell - 1.2f) return false;
        for (Rect r : near.structures)
            if (!PlateClear(x, z, r, StructureClearance)) return false;
        const float renovationClear = relax < 4 ? RenovationClearance : 0.f;
        for (Rect r : near.renovations)
            if (!PlateClear(x, z, r, renovationClear)) return false;
        if (relax < 2)
            for (Disc d : near.piles)
                if (!DiscClear(x, z, d)) return false;
        return true;
    }

    struct SpaceGrid {
        GridCoord min;
        int width, height;
        std::vector<int> members;

        int Member(int x, int y) const {
            x -= min.x;
            y -= min.y;
            return x < 0 || y < 0 || x >= width || y >= height ? -1 : members[Index(x, y)];
        }

        std::size_t Index(int localX, int localY) const { return std::size_t(localX + localY * width); }

        bool AlongZ(SpaceKind kind, GridCoord cell) const {
            int runX = 1, runZ = 1;
            for (int x = cell.x + 1; Member(x, cell.y) >= 0; ++x) ++runX;
            for (int x = cell.x - 1; Member(x, cell.y) >= 0; --x) ++runX;
            for (int y = cell.y + 1; Member(cell.x, y) >= 0; ++y) ++runZ;
            for (int y = cell.y - 1; Member(cell.x, y) >= 0; --y) ++runZ;
            if (kind == SpaceKind::Hall && runX != runZ) return runX > runZ;
            if (width != height) return width > height;
            return runX >= runZ;
        }
    };
}

/** Unity's N9 Plan. Points, mesh keep-outs and radius are in metres relative to the supplied chunk. */
inline Choice Plan(SpaceKind kind, std::span<const CellFacts> facts, GridCoord chunkOrigin, std::int32_t seed, GridCoord id,
                   std::span<const Rect> renovations = {}, std::span<const Disc> piles = {},
                   std::span<const Rect> structures = {}, bool parallelToLamps = false) {
    using namespace detail;
    Choice result;
    result.cell = id;
    if (facts.empty()) return result;

    GridCoord min = facts.front().cell, max = min;
    for (const auto& fact : facts) {
        min.x = std::min(min.x, fact.cell.x);
        min.y = std::min(min.y, fact.cell.y);
        max.x = std::max(max.x, fact.cell.x);
        max.y = std::max(max.y, fact.cell.y);
    }
    const int w = max.x - min.x + 1;
    const int h = max.y - min.y + 1;
    SpaceGrid grid{min, w, h, std::vector<int>(std::size_t(w) * std::size_t(h), -1)};
    for (std::size_t k = 0; k < facts.size(); ++k) {
        const GridCoord here = facts[k].cell;
        grid.members[grid.Index(here.x - min.x, here.y - min.y)] = static_cast<int>(k);
    }

    std::vector<int> depth(facts.size());
    std::vector<std::size_t> queue;
    queue.reserve(facts.size());
    for (std::size_t k = 0; k < facts.size(); ++k) {
        const GridCoord c = facts[k].cell;
        for (GridCoord d : Neighbours) {
            if (grid.Member(c.x + d.x, c.y + d.y) >= 0) continue;
            depth[k] = 1;
            queue.push_back(k);
            break;
        }
    }
    int deepest = 1;
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const auto k = queue[head];
        const GridCoord c = facts[k].cell;
        const int next = depth[k] + 1;
        for (GridCoord d : Neighbours) {
            const int member = grid.Member(c.x + d.x, c.y + d.y);
            if (member < 0 || depth[std::size_t(member)] != 0) continue;
            depth[std::size_t(member)] = next;
            deepest = std::max(deepest, next);
            queue.push_back(std::size_t(member));
        }
    }

    float tx = 0.f, tz = 0.f;
    int centralCells = 0;
    for (std::size_t k = 0; k < facts.size(); ++k) {
        if (depth[k] != deepest) continue;
        const GridCoord c = facts[k].cell;
        tx += (float(c.x - id.x) + .5f) * Cell;
        tz += (float(c.y - id.y) + .5f) * Cell;
        ++centralCells;
    }
    if (centralCells == 0) return result;
    tx /= float(centralCells);
    tz /= float(centralCells);

    bool inside = false;
    for (std::size_t k = 0; k < facts.size(); ++k) {
        if (depth[k] != deepest) continue;
        const GridCoord c = facts[k].cell;
        const float x = float(c.x - id.x) * Cell;
        const float z = float(c.y - id.y) * Cell;
        if (tx >= x - TieEpsilon && tx <= x + Cell + TieEpsilon && tz >= z - TieEpsilon && tz <= z + Cell + TieEpsilon) {
            inside = true;
            break;
        }
    }
    if (!inside) {
        float bx = 0.f, bz = 0.f, best = std::numeric_limits<float>::max();
        for (std::size_t k = 0; k < facts.size(); ++k) {
            if (depth[k] != deepest) continue;
            const auto c = facts[k].cell;
            const float cx = (float(c.x - id.x) + .5f) * Cell;
            const float cz = (float(c.y - id.y) + .5f) * Cell;
            const float dx = cx - tx, dz = cz - tz;
            const float distance = dx * dx + dz * dz;
            if (distance < best - TieEpsilon || (distance <= best + TieEpsilon &&
                (cz < bz - TieEpsilon || (cz <= bz + TieEpsilon && cx < bx)))) {
                best = distance;
                bx = cx;
                bz = cz;
            }
        }
        tx = bx;
        tz = bz;
    }

    float wx = 1.f, wz = 1.f;
    if (float(std::max(w, h)) >= 1.5f * float(std::min(w, h))) {
        if (w > h) wz = 2.f;
        else wx = 2.f;
    }
    const float offX = float(id.x - chunkOrigin.x) * Cell;
    const float offZ = float(id.y - chunkOrigin.y) * Cell;
    const Rect bounds{float(min.x - id.x) * Cell - .5f, float(min.y - id.y) * Cell - .5f,
                      float(max.x + 1 - id.x) * Cell + .5f, float(max.y + 1 - id.y) * Cell + .5f};
    NearestKeepouts near;
    const auto filter = [&](std::span<const Rect> all, std::vector<Rect>& list) {
        for (Rect r : all) {
            r = {r.minX - offX, r.minZ - offZ, r.maxX - offX, r.maxZ - offZ};
            if (r.maxX < bounds.minX || r.minX > bounds.maxX || r.maxZ < bounds.minZ || r.minZ > bounds.maxZ) continue;
            list.push_back(r);
        }
    };
    filter(structures, near.structures);
    filter(renovations, near.renovations);
    for (Disc disc : piles) {
        disc.x -= offX;
        disc.z -= offZ;
        if (disc.x + disc.radius < bounds.minX || disc.x - disc.radius > bounds.maxX ||
            disc.z + disc.radius < bounds.minZ || disc.z - disc.radius > bounds.maxZ) continue;
        disc.radius += PileClearance;
        near.piles.push_back(disc);
    }

    for (int relax = 0; relax <= 4; ++relax) {
        float bestScore = std::numeric_limits<float>::max(), bestX = 0.f, bestZ = 0.f;
        bool bestDeep = false;
        for (std::size_t k = 0; k < facts.size(); ++k) {
            const auto& f = facts[k];
            if (f.run) continue;
            const float x0 = float(f.cell.x - id.x) * Cell;
            const float z0 = float(f.cell.y - id.y) * Cell;
            const bool deep = depth[k] == deepest;
            const bool lens = f.lamp && f.lampKind != LampKind::Pendant;
            for (int b = 0; b < TileCount; ++b)
            for (int a = 0; a < TileCount; ++a) {
                const float x = x0 + Tile * (float(a) + .5f);
                const float z = z0 + Tile * (float(b) + .5f);
                if (!TileFree(f, a, b, x, z, x0, z0, relax, near)) continue;
                float score = Length((x - tx) * wx, (z - tz) * wz);
                if (lens) score += f.lampKind == LampKind::Square ? SquareLensPenalty(a, b) : LensPenalty(a, b);
                const int sides = (a == 0 ? West : 0) | (a == TileCount - 1 ? East : 0) |
                                  (b == 0 ? South : 0) | (b == TileCount - 1 ? North : 0);
                if ((sides & ~f.open) != 0) score += .3f;
                bool take = !result.found || score < bestScore - TieEpsilon;
                if (!take && score <= bestScore + TieEpsilon) {
                    if (deep != bestDeep) take = deep;
                    else if (z < bestZ - TieEpsilon) take = true;
                    else if (z <= bestZ + TieEpsilon && x < bestX - TieEpsilon) take = true;
                }
                if (!take) continue;
                bestScore = score;
                bestX = x;
                bestZ = z;
                bestDeep = deep;
                result.cell = f.cell;
                result.tile = a + TileCount * b;
                result.local = {x + offX, f.ceiling, z + offZ};
                result.score = score;
                result.relax = relax;
                result.found = true;
            }
        }
        if (result.found) {
            result.yaw = YawFor(parallelToLamps || grid.AlongZ(kind, result.cell), seed, id);
            return result;
        }
    }
    return result;
}

} // namespace frontrooms::migration::roomMarkers
