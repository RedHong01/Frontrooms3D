#pragma once

#include "FrontRoomsMapGenerator.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <optional>
#include <tuple>
#include <vector>

// FrontRoomsLampCircuits: the floor's cells split into areas that count as one place. A 4 x 4-cell block, a room of at most
// 16 cells, a Tall hall, or the station. A pure function of a chunk's data and the station's footprint.
namespace frontrooms::migration::lamp_circuits {

constexpr int BlockCells = 4, Blocks = 4, RoomCells = 16, FragmentCells = 3;
constexpr int StationCode = -1, NoCode = INT_MIN;

enum class Kind : std::uint8_t { None, Block, Room, Station };

struct Key final {
    GridCoord chunk;
    Kind kind = Kind::None;
    int index = 0;

    static constexpr Key Station() { return {{}, Kind::Station, 0}; }
    constexpr bool Valid() const { return kind != Kind::None; }

    // One number a circuit of a chunk: a block 0-3, a room 4 + its index, the station -1.
    constexpr int Code() const {
        return kind == Kind::Block ? index : kind == Kind::Room ? Blocks + index : kind == Kind::Station ? StationCode : NoCode;
    }

    constexpr bool operator==(const Key& other) const { return kind == other.kind && index == other.index && chunk == other.chunk; }
    constexpr bool operator!=(const Key& other) const { return !(*this == other); }
    bool operator<(const Key& other) const {
        return std::tie(chunk.x, chunk.y, kind, index) < std::tie(other.chunk.x, other.chunk.y, other.kind, other.index);
    }
};

struct Partition final {
    GridCoord chunk;
    std::array<int, MapConstants::CellsPerChunk> code{};
    int circuits = 0; // The station is not counted.

    Key KeyOf(GridCoord cell) const {
        const auto origin = MapGenerator::Cell(chunk, 0, 0);
        const int at = code[LocalIndex(cell.x - origin.x, cell.y - origin.y)];
        if (at == StationCode) return Key::Station();
        return at < Blocks ? Key{chunk, Kind::Block, at} : Key{chunk, Kind::Room, at - Blocks};
    }

    // Row by row, y then x. The station's cells are its footprint's (CellsOf).
    std::vector<GridCoord> Cells(Key key) const {
        std::vector<GridCoord> cells;
        const auto origin = MapGenerator::Cell(chunk, 0, 0);
        for (int j = 0; j < MapConstants::ChunkCells; ++j)
            for (int i = 0; i < MapConstants::ChunkCells; ++i)
                if (code[LocalIndex(i, j)] == key.Code()) cells.push_back({origin.x + i, origin.y + j});
        return cells;
    }
};

inline std::vector<GridCoord> CellsOf(const CellRect& station) {
    std::vector<GridCoord> cells;
    for (int y = station.y; y < station.y + station.h; ++y)
        for (int x = station.x; x < station.x + station.w; ++x) cells.push_back({x, y});
    return cells;
}

namespace detail {

// The first circuit beside one of c's cells in the same zone: its cells row by row, each cell's east, west, north and south.
inline int Neighbour(const std::array<int, MapConstants::CellsPerChunk>& code, const ChunkSnapshot& data, int c) {
    constexpr int N = MapConstants::ChunkCells;
    constexpr GridCoord sides[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const int at = LocalIndex(i, j);
            if (code[at] != c) continue;
            for (const auto side : sides) {
                const int x = i + side.x, y = j + side.y;
                if (x < 0 || x >= N || y < 0 || y >= N) continue;
                const int next = LocalIndex(x, y);
                if (code[next] == c || code[next] == StationCode || data.zone[next] != data.zone[at]) continue;
                return code[next];
            }
        }
    return NoCode;
}

} // namespace detail

inline Partition Divide(const ChunkSnapshot& data, const std::optional<CellRect>& station) {
    constexpr int N = MapConstants::ChunkCells;
    Partition part;
    part.chunk = data.coord;
    auto& code = part.code;
    const auto origin = MapGenerator::Cell(data.coord, 0, 0);
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i)
            code[LocalIndex(i, j)] = station && station->Contains(origin.x + i, origin.y + j)
                ? StationCode : i / BlockCells + 2 * (j / BlockCells);

    // Later rooms win overlaps. A small room or a Tall hall leaves its blocks; a larger room's cells stay in them.
    std::array<int, MapConstants::CellsPerChunk> owner;
    owner.fill(-1);
    const int rooms = static_cast<int>(data.rooms.size());
    for (int r = 0; r < rooms; ++r) {
        const auto& rect = data.rooms[r];
        for (int y = std::max(0, rect.y); y < std::min(N, rect.y + rect.h); ++y)
            for (int x = std::max(0, rect.x); x < std::min(N, rect.x + rect.w); ++x) owner[LocalIndex(x, y)] = r;
    }
    for (int r = 0; r < rooms; ++r) {
        int owned = 0;
        bool tall = false;
        for (int k = 0; k < MapConstants::CellsPerChunk; ++k) {
            if (owner[k] != r || code[k] == StationCode) continue;
            ++owned;
            tall |= data.height[k] == ZoneHeight::Tall;
        }
        if (owned == 0 || (!tall && owned > RoomCells)) continue;
        for (int k = 0; k < MapConstants::CellsPerChunk; ++k)
            if (owner[k] == r && code[k] != StationCode) code[k] = Blocks + r;
    }

    // Circuits of 1-3 cells join the first neighbour of their zone, blocks first, until none can.
    for (int c = 0; c < Blocks + rooms;) {
        const auto cells = std::count(code.begin(), code.end(), c);
        const int into = cells > 0 && cells <= FragmentCells ? detail::Neighbour(code, data, c) : NoCode;
        if (into == NoCode) {
            ++c;
            continue;
        }
        std::replace(code.begin(), code.end(), c, into);
        c = 0;
    }
    for (int c = 0; c < Blocks + rooms; ++c) part.circuits += std::find(code.begin(), code.end(), c) != code.end();
    return part;
}

} // namespace frontrooms::migration::lamp_circuits
