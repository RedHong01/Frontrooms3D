#pragma once

#include "FrontRoomsMapGenerator.hpp"

// FrontRoomsMapRooms.cs at c6fbf18f: rooms that end at doorways. With
// MapSettings::doorRooms on, a room is the cells joined by open floor. It
// holds at most roomCells cells and stops at a doorway, door, pane, wall or
// Office portal on every side. Off, the map is the older one byte for byte.
//
// Chunk borders come from the seed alone, so both chunks agree on them. The
// inside of a chunk depends on the seed, the chunk and its revision. Draw
// order, tie breaks and the order edges are written all follow Unity.
namespace frontrooms::migration {

// East edges are 0-63 and north edges 64-127, as in the module stamp.
struct MapGenerator::RoomWork final {
    static constexpr std::uint8_t Authored = 1, KeepOpen = 2;
    static constexpr std::int32_t LinkDoorway = 8;
    // The largest carved room (4 x 4) with a bridge's two other cells.
    static constexpr std::int32_t WholeRoomCells = 18;

    std::int32_t roomCells;
    std::array<std::int32_t, Count> of{}, size{};
    // The border (1 east, 2 north, 3 west, 4 south) whose bridge a room holds,
    // and the borders where it holds a doorway beside a bridge.
    std::array<std::uint8_t, Count> bridge{}, beside{};
    std::array<std::uint8_t, 2 * Count> edge{};
    // kind << 48 | hash << 8 | edge, sorted from open floor to doorway.
    std::array<std::uint64_t, 2 * Count> links{};
    std::int32_t linkCount = 0;

    explicit RoomWork(std::int32_t cells) : roomCells(cells) {
        for (auto k = 0; k < Count; ++k) {
            of[k] = k;
            size[k] = 1;
        }
    }

    std::int32_t Find(std::int32_t k) {
        while (of[k] != k) {
            of[k] = of[of[k]];
            k = of[k];
        }
        return k;
    }

    // Half a room lies on each side of a bridged border.
    bool Fits(std::int32_t a, std::int32_t b) const {
        const auto side = bridge[a] != 0 ? bridge[a] : bridge[b];
        if (bridge[b] != 0 && bridge[b] != side) return false;
        if (side != 0 && ((beside[a] | beside[b]) >> side & 1) != 0) return false;
        return size[a] + size[b] <= (side != 0 ? roomCells / 2 : roomCells);
    }

    void Join(std::int32_t a, std::int32_t b) {
        a = Find(a);
        b = Find(b);
        if (a == b) return;
        if (b < a) std::swap(a, b);
        of[b] = a;
        size[a] += size[b];
        if (bridge[a] == 0) bridge[a] = bridge[b];
        beside[a] |= beside[b];
    }

    static std::int32_t LinkKind(std::uint64_t link) { return static_cast<std::int32_t>(link >> 48); }
    static std::int32_t LinkEdge(std::uint64_t link) { return static_cast<std::int32_t>(link & 0xff); }
    static std::pair<std::int32_t, std::int32_t> Ends(std::uint64_t link) {
        const auto e = LinkEdge(link);
        const auto a = e % Count;
        return {a, e < Count ? a + 1 : a + N};
    }
};

inline EdgeKind MapGenerator::BorderRoomEdge(GridCoord cell, bool east) {
    switch (RoomSides(cell, east)) {
    case RoomSide::Other: return BorderRoll(cell, east);
    case RoomSide::Hall: return BorderRoll(cell, east) != EdgeKind::Wall ? EdgeKind::Open : EdgeKind::Wall;
    default: break;
    }
    const auto chunk = ChunkOf(cell);
    const auto plan = RoomBorder(chunk, east);
    const auto bit = 1 << (east ? cell.y - chunk.y * N : cell.x - chunk.x * N);
    return (plan.bridge & bit) != 0 ? EdgeKind::Open : (plan.doorways & bit) != 0 ? EdgeKind::Arch : EdgeKind::Wall;
}

inline MapGenerator::RoomSide MapGenerator::RoomSides(GridCoord cell, bool east) {
    const auto za = ZoneOf(cell);
    const auto zb = ZoneOf(east ? GridCoord{cell.x + 1, cell.y} : GridCoord{cell.x, cell.y + 1});
    if (za.height != zb.height || za.theme != zb.theme) return RoomSide::Other;
    return za.height == ZoneHeight::Tall && za.id == zb.id ? RoomSide::Hall : RoomSide::Rooms;
}

inline MapGenerator::RoomBorderPlan MapGenerator::RoomBorder(GridCoord chunk, bool east) {
    auto& cache = roomBorders_[east ? 0 : 1];
    if (const auto found = cache.find(chunk); found != cache.end()) return found->second;

    RoomBorderPlan plan;
    const auto at = [&](std::int32_t k) { return east ? Cell(chunk, N - 1, k) : Cell(chunk, k, N - 1); };
    const auto hash = Hash(chunk, east ? MapHash::RoomEast : MapHash::RoomNorth);
    if (MapHash::Unit(hash) < settings_.roomBridges) {
        const auto span = 2 + static_cast<std::int32_t>(hash & 1u);
        const auto start = 1 + static_cast<std::int32_t>(((hash >> 1) & 0x7fu) % static_cast<uint32>(N - 1 - span));
        for (auto k = start; k < start + span; ++k) {
            const auto zone = ZoneOf(at(k));
            if (RoomSides(at(k), east) != RoomSide::Rooms || zone.height == ZoneHeight::Tall) continue;
            // One height and theme along the border too, in one run.
            const auto last = ZoneOf(at(k - 1));
            if (plan.bridge == 0
                || ((plan.bridge >> (k - 1) & 1) != 0 && last.height == zone.height && last.theme == zone.theme)) {
                plan.bridge |= static_cast<std::uint8_t>(1 << k);
            }
        }
        // One open cell is a gap. The border keeps its gate instead.
        if ((plan.bridge & (plan.bridge - 1)) == 0) plan.bridge = 0;
    }

    // Decide outward from the bridge, or from the required gate.
    auto from = BorderGate(chunk, east), to = from;
    if (plan.bridge != 0) {
        for (from = 0; (plan.bridge >> from & 1) == 0;) ++from;
        for (to = from; (plan.bridge >> (to + 1) & 1) != 0;) ++to;
    } else if (RoomSides(at(from), east) == RoomSide::Rooms) {
        plan.doorways = static_cast<std::uint8_t>(1 << from);
    }
    for (const auto way : {1, -1}) {
        auto taken = plan.bridge != 0 || (plan.doorways >> from & 1) != 0;
        for (auto k = way > 0 ? to + 1 : from - 1; k >= 0 && k < N; k += way) {
            taken = !taken && RoomSides(at(k), east) == RoomSide::Rooms && BorderRoll(at(k), east) != EdgeKind::Wall;
            if (taken) plan.doorways |= static_cast<std::uint8_t>(1 << k);
        }
    }
    cache.emplace(chunk, plan);
    return plan;
}

inline std::uint8_t MapGenerator::BridgeOf(GridCoord chunk, std::int32_t side) {
    switch (side) {
    case 1: return RoomBorder(chunk, true).bridge;
    case 2: return RoomBorder(chunk, false).bridge;
    case 3: return RoomBorder({chunk.x - 1, chunk.y}, true).bridge;
    default: return RoomBorder({chunk.x, chunk.y - 1}, false).bridge;
    }
}

// A carved room may hold one bridge at most. One that would hold two steps
// off the border of the second as it is rolled.
inline void MapGenerator::StepOffBridges(GridCoord chunk, CellRect& room) {
    if (!settings_.doorRooms) return;
    const auto holds = [&](std::int32_t side) {
        const auto bits = BridgeOf(chunk, side);
        for (auto k = 0; k < N; ++k) {
            if ((bits >> k & 1) == 0) continue;
            const auto cell = BridgeCell(side, k);
            if (room.Contains(cell % N, cell / N)) return true;
        }
        return false;
    };
    for (auto tries = 0; tries < 2; ++tries) {
        auto sides = 0, last = 0;
        for (auto side = 1; side <= 4; ++side) {
            if (!holds(side)) continue;
            ++sides;
            last = side;
        }
        if (sides < 2) return;
        if (last == 1 && room.x > 0) --room.x;
        else if (last == 2 && room.y > 0) --room.y;
        else if (last == 3 && room.x + room.w < N) ++room.x;
        else if (last == 4 && room.y + room.h < N) ++room.y;
        else return;
    }
}

// Cells are joined from the openest passage to the narrowest until a room is
// full. Every passage left between two rooms becomes a doorway.
inline void MapGenerator::CloseRooms(ChunkSnapshot& chunk) {
    if (!settings_.doorRooms) return;
    RoomWork work(settings_.roomCells);
    const auto put = [&chunk](std::int32_t d, std::int32_t a, EdgeKind kind) { (d == 0 ? chunk.east : chunk.north)[a] = kind; };

    for (std::size_t r = 0; r < chunk.rooms.size(); ++r) {
        if (!ModuleOf(chunk, r)) continue;
        const auto room = chunk.rooms[r];
        for (auto j = room.y; j < room.y + room.h; ++j) {
            for (auto i = room.x; i < room.x + room.w; ++i) {
                const auto k = LocalIndex(i, j);
                work.edge[k] = work.edge[Count + k] = RoomWork::Authored;
                if (i == room.x && i > 0) work.edge[k - 1] = RoomWork::Authored;
                if (j == room.y && j > 0) work.edge[Count + k - N] = RoomWork::Authored;
            }
        }
    }

    // 1. The open cells of one bridge lie in one room.
    for (auto side = 1; side <= 4; ++side) {
        const auto bits = BridgeOf(chunk.coord, side);
        for (auto k = 0; k < N; ++k) {
            if ((bits >> k & 1) == 0) continue;
            const auto cell = BridgeCell(side, k);
            work.bridge[work.Find(cell)] = static_cast<std::uint8_t>(side);
            if (k + 1 >= N || (bits >> (k + 1) & 1) == 0) continue;
            const auto d = side == 1 || side == 3 ? 1 : 0;
            work.Join(cell, BridgeCell(side, k + 1));
            if (work.edge[d * Count + cell] == RoomWork::Authored) continue;
            put(d, cell, EdgeKind::Open);
            work.edge[d * Count + cell] = RoomWork::KeepOpen;
        }
        // The bridge's room keeps off the cells behind that border's doorways.
        // They would lead from the room back into itself.
        if (side > 2 || bits == 0) continue;
        const auto doorways = RoomBorder(chunk.coord, side == 1).doorways;
        for (auto k = 0; k < N; ++k) {
            if ((doorways >> k & 1) != 0) work.beside[BridgeCell(side, k)] |= static_cast<std::uint8_t>(1 << side);
        }
    }

    // 2. Every passage between two cells of one height and theme.
    for (auto d = 0; d < 2; ++d) {
        for (auto j = 0; j < N - d; ++j) {
            for (auto i = 0; i < N - 1 + d; ++i) {
                const auto a = LocalIndex(i, j), b = d == 0 ? a + 1 : a + N, e = d * Count + a;
                const auto kind = (d == 0 ? chunk.east : chunk.north)[a];
                if (kind != EdgeKind::Open && kind != EdgeKind::Arch) continue;
                if (chunk.height[a] != chunk.height[b]) continue;
                const auto zoneBorder = chunk.zone[a] != chunk.zone[b];
                if (chunk.height[a] == ZoneHeight::Tall) {
                    // A hall is its zone. A module's own doorways stay in it.
                    if (zoneBorder) put(d, a, EdgeKind::Arch);
                    else if (work.edge[e] != RoomWork::Authored) put(d, a, EdgeKind::Open);
                    continue;
                }
                if (Zone(chunk.zone[a]).theme != Zone(chunk.zone[b]).theme) continue;
                if (work.edge[e] == RoomWork::Authored && kind == EdgeKind::Arch) continue;
                const auto link = InOneRoom(chunk, i, j, d) ? 0 : RoomLink(chunk, i, j, d, kind, zoneBorder);
                const auto hash = Hash(Cell(chunk.coord, i, j), d == 0 ? MapHash::RoomEast : MapHash::RoomNorth, chunk.revision + 1);
                work.links[work.linkCount++] = static_cast<std::uint64_t>(link) << 48
                    | static_cast<std::uint64_t>(hash) << 8 | static_cast<std::uint64_t>(e);
            }
        }
    }
    const auto links = work.linkCount;
    std::sort(work.links.begin(), work.links.begin() + links);

    // 3. Join, openest first, while the room stays within its cap. A carved
    // room stays whole. Only a hall carved over lower floor is ever cut.
    for (auto l = 0; l < links && RoomWork::LinkKind(work.links[l]) < RoomWork::LinkDoorway; ++l) {
        const auto [a, b] = RoomWork::Ends(work.links[l]);
        const auto ra = work.Find(a), rb = work.Find(b);
        if (ra == rb) continue;
        const auto whole = RoomWork::LinkKind(work.links[l]) == 0 && work.size[ra] + work.size[rb] <= RoomWork::WholeRoomCells
            && (work.bridge[ra] == 0 || work.bridge[rb] == 0 || work.bridge[ra] == work.bridge[rb]);
        if (work.Fits(ra, rb) || whole) work.Join(ra, rb);
    }

    // 4. The smallest room first, into its smallest neighbour. Equal costs
    // keep the links' order.
    for (auto pass = 0; pass < Count; ++pass) {
        auto bestLink = -1, best = std::numeric_limits<std::int32_t>::max();
        for (auto l = 0; l < links; ++l) {
            const auto [a, b] = RoomWork::Ends(work.links[l]);
            const auto ra = work.Find(a), rb = work.Find(b);
            if (ra == rb) continue;
            const auto least = std::min(work.size[ra], work.size[rb]);
            if (least >= settings_.roomMinCells || !work.Fits(ra, rb)) continue;
            const auto cost = least * 256 + work.size[ra] + work.size[rb];
            if (cost < best) {
                best = cost;
                bestLink = l;
            }
        }
        if (bestLink < 0) break;
        const auto [a, b] = RoomWork::Ends(work.links[bestLink]);
        work.Join(a, b);
        // It may be the only way in.
        auto& joined = work.edge[RoomWork::LinkEdge(work.links[bestLink])];
        if (joined != RoomWork::Authored) joined = RoomWork::KeepOpen;
    }

    // 5. Open floor inside a room, a doorway between two rooms. A doorway the
    // map had inside a room ends nothing and becomes wall or open floor.
    for (auto l = 0; l < links; ++l) {
        const auto link = work.links[l];
        const auto [a, b] = RoomWork::Ends(link);
        const auto d = b == a + 1 ? 0 : 1;
        if (work.Find(a) != work.Find(b)) {
            put(d, a, EdgeKind::Arch);
            continue;
        }
        const auto idle = RoomWork::LinkKind(link) >= RoomWork::LinkDoorway && work.edge[RoomWork::LinkEdge(link)] != RoomWork::KeepOpen;
        put(d, a, idle && MapHash::Unit(static_cast<uint32>(link >> 8)) < settings_.roomIdleWall ? EdgeKind::Wall : EdgeKind::Open);
    }

    // 6. Between the same two rooms at most doorsPerPair doorways, no two side
    // by side in one wall. The ones the map already had are kept first.
    if (settings_.doorsPerPair <= 0) return;
    for (auto l = links - 1; l >= 0; --l) {
        const auto [a, b] = RoomWork::Ends(work.links[l]);
        const auto ra = work.Find(a), rb = work.Find(b);
        if (ra == rb) continue;
        const auto d = b == a + 1 ? 0 : 1;
        if (work.edge[d * Count + a] == RoomWork::Authored) continue;
        auto kept = 0;
        for (auto m = l + 1; m < links && kept < settings_.doorsPerPair; ++m) {
            const auto [c, e] = RoomWork::Ends(work.links[m]);
            const auto dm = e == c + 1 ? 0 : 1;
            if ((dm == 0 ? chunk.east : chunk.north)[c] != EdgeKind::Arch) continue;
            const auto rc = work.Find(c), re = work.Find(e);
            if (!((rc == ra && re == rb) || (rc == rb && re == ra))) continue;
            const auto beside = dm == d && (d == 0 ? std::abs(c - a) == N : std::abs(c - a) == 1 && c / N == a / N);
            kept += beside ? settings_.doorsPerPair : 1;
        }
        if (kept >= settings_.doorsPerPair) put(d, a, EdgeKind::Wall);
    }
}

// How open the floor is at a passage: 1 part of an open 2 x 2 bay, 2 an
// opening two cells wide or more, 3 a step along a corridor, 4 other, 5 a gap
// in a wall line, 6 across a zone border, 8 a doorway the map had.
inline std::int32_t MapGenerator::RoomLink(const ChunkSnapshot& chunk, std::int32_t i, std::int32_t j, std::int32_t d,
                                           EdgeKind kind, bool zoneBorder) {
    if (kind == EdgeKind::Arch) return RoomWork::LinkDoorway;
    // The next edge of the same wall line. The chunk's outside is shut.
    const auto line = [&](std::int32_t s) {
        const auto x = d == 0 ? i : i + s, y = d == 0 ? j + s : j;
        const auto along = d == 0 ? y : x;
        return along >= 0 && along < N && (d == 0 ? chunk.east : chunk.north)[LocalIndex(x, y)] == EdgeKind::Open;
    };
    // The edge beside the passage on its near (0) or far (1) cell.
    const auto beside = [&](std::int32_t far, std::int32_t s) {
        auto x = i, y = j;
        (d == 0 ? x : y) += far;
        if (s < 0) --(d == 0 ? y : x);
        const auto along = d == 0 ? y : x;
        return along >= 0 && along < N - 1 && (d == 0 ? chunk.north : chunk.east)[LocalIndex(x, y)] == EdgeKind::Open;
    };
    const auto lineA = line(1), lineB = line(-1);
    const auto a1 = beside(0, 1), b1 = beside(1, 1), a2 = beside(0, -1), b2 = beside(1, -1);
    if ((lineA && a1 && b1) || (lineB && a2 && b2)) return 1;
    if (zoneBorder) return 6;
    if (lineA || lineB) return 2;
    if (!a1 && !b1 && !a2 && !b2) return 3;
    return (!a1 || !b1) && (!a2 || !b2) ? 5 : 4;
}

// Both cells lie in the same carved or module room, by the last one over
// each, and the edge between them is open floor.
inline bool MapGenerator::InOneRoom(const ChunkSnapshot& chunk, std::int32_t i, std::int32_t j, std::int32_t d) {
    if ((d == 0 ? chunk.east : chunk.north)[LocalIndex(i, j)] != EdgeKind::Open) return false;
    const auto x = d == 0 ? i + 1 : i, y = d == 0 ? j : j + 1;
    for (auto r = chunk.rooms.size(); r > 0; --r) {
        const auto a = chunk.rooms[r - 1].Contains(i, j), b = chunk.rooms[r - 1].Contains(x, y);
        if (a || b) return a && b;
    }
    return false;
}

}  // namespace frontrooms::migration
