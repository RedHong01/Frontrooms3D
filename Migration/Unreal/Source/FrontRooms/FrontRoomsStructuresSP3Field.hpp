#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace frontrooms::migration::structures_sp3 {

// District-local Unity X/Z with height along Y. Whole centimetres preserve the
// authored plate's dimensions and yield Unreal (Z, X, Y) without rescaling.
inline constexpr int Width = 16, Depth = 8, Cell = 300, WallThickness = 16;
inline constexpr int FloorThickness = 5, LidThickness = 16, GuardDrop = 76, TrofferNorthOffset = 30;

enum class Kind : std::uint8_t { Outside, Floor, Void, Held };
enum class Room : int {
    Void = -1, Outside = 0, Corridor, CutSuite, PlainNorth, PlainSouth, Computer,
    Drop, Split, Tall, SouthEast, NorthEast
};
enum class Axis : std::uint8_t { X, Z };
enum class Side : std::uint8_t { West, East, South, North };
enum class Guard : std::uint8_t { None, Rail, Glass };
struct Span { int from = 0, to = 0; };
struct Opening { int from = 0, to = 0, sill = 0, lintel = 0; };
struct Tile {
    Kind kind = Kind::Outside;
    Room room = Room::Outside;
    int floor = 0, ceiling = 0;
    bool dark = false, noLid = false;

    bool Occupied() const { return kind == Kind::Floor || kind == Kind::Held; }
    bool DrawFloor() const { return kind == Kind::Floor; }
    bool DrawLid() const { return DrawFloor() && !noLid && ceiling > floor + 50; }
    bool HasTroffer() const { return DrawLid() && !dark; }
};
struct EdgeKey { Axis axis; int line, along; };
struct EdgeRule {
    EdgeKey key{};
    bool omitWall = false;
    Guard guard = Guard::None;
    std::vector<Opening> openings;
    std::vector<Span> crossings, stepRuns;
};
struct WallRun {
    Axis axis;
    int at, from, to, floor, ceiling;
    std::vector<Opening> openings; // Offsets from the finished run's start.
};
struct GuardPart { Span span; int joinFrom = 0, joinTo = 0; };
struct GuardRun {
    EdgeKey key;
    Guard style;
    int occupiedSide, height; // Negative or positive side of the boundary.
    std::vector<GuardPart> parts;
};
struct LedgeRun {
    EdgeKey key;
    int lowerSide, bottom, top;
    std::vector<Span> spans;
};
struct StepRun {
    EdgeKey key;
    int riseSide, bottom, top;
    Span span;
};

inline EdgeKey EdgeAt(int x, int z, Side side) {
    switch (side) {
    case Side::West: return {Axis::X, x, z};
    case Side::East: return {Axis::X, x + 1, z};
    case Side::South: return {Axis::Z, z, x};
    case Side::North: return {Axis::Z, z + 1, x};
    }
    return {};
}

inline std::vector<Span> RemainingSpans(const std::vector<Span>& crossings) {
    std::vector<Span> spans{{0, Cell}};
    for (const auto& cut : crossings) {
        std::vector<Span> next;
        for (const auto& span : spans) {
            if (cut.from >= span.to || cut.to <= span.from) {
                next.push_back(span);
                continue;
            }
            if (cut.from > span.from) next.push_back({span.from, cut.from});
            if (cut.to < span.to) next.push_back({cut.to, span.to});
        }
        spans = std::move(next);
    }
    return spans;
}

struct Field {
    std::array<Tile, Width * Depth> tiles;
    std::vector<EdgeRule> edges;
    std::vector<WallRun> walls;
    std::vector<GuardRun> guards;
    std::vector<LedgeRun> ledges;
    std::vector<StepRun> steps;

    const Tile& At(int x, int z) const {
        static constexpr Tile Outside{Kind::Outside, Room::Void};
        return x >= 0 && x < Width && z >= 0 && z < Depth ? tiles[x + z * Width] : Outside;
    }

    EdgeRule& Rule(EdgeKey key) {
        const auto found = std::find_if(edges.begin(), edges.end(), [&](const EdgeRule& item) {
            return item.key.axis == key.axis && item.key.line == key.line && item.key.along == key.along;
        });
        if (found != edges.end()) return *found;
        edges.emplace_back().key = key;
        return edges.back();
    }
};

inline Field MakeField() {
    Field field{};
    const auto fill = [&](int x0, int z0, int x1, int z1, Kind kind, Room room, int floor, int ceiling) {
        for (int z = z0; z <= z1; ++z) for (int x = x0; x <= x1; ++x)
            field.tiles[x + z * Width] = {kind, room, floor, ceiling};
    };
    const auto addGuard = [&](EdgeKey key, Guard style, int side, int height, const std::vector<Span>& spans) {
        GuardRun guard{key, style, side, height, {}};
        for (const auto& span : spans)
            if (span.to - span.from >= 5) guard.parts.push_back({span});
        if (!guard.parts.empty()) field.guards.push_back(std::move(guard));
    };
    const auto dark = [&](int x0, int z0, int x1, int z1) {
        for (int z = z0; z <= z1; ++z) for (int x = x0; x <= x1; ++x)
            field.tiles[x + z * Width].dark = true;
    };

    // FrontRoomsStructuresLevel0.BuildField, inclusive cells. Held cells
    // reserve the room edges for the hand-built computer ramp.
    fill(0, 3, 11, 3, Kind::Floor, Room::Corridor, 0, 290);
    fill(12, 0, 12, 7, Kind::Floor, Room::Corridor, 0, 290);
    fill(0, 4, 4, 7, Kind::Floor, Room::CutSuite, 0, 290);
    fill(2, 4, 3, 5, Kind::Void, Room::Void, 0, 0);
    fill(5, 4, 7, 7, Kind::Floor, Room::PlainNorth, 0, 290);
    fill(4, 0, 7, 2, Kind::Floor, Room::PlainSouth, 0, 290);
    fill(13, 0, 15, 1, Kind::Floor, Room::SouthEast, 0, 290);
    fill(13, 6, 15, 7, Kind::Floor, Room::NorthEast, 0, 290);
    fill(0, 0, 2, 2, Kind::Floor, Room::Computer, 30, 290);
    fill(1, 0, 2, 0, Kind::Held, Room::Computer, 30, 290);
    fill(3, 0, 3, 2, Kind::Floor, Room::Computer, 0, 290);
    fill(8, 4, 11, 6, Kind::Floor, Room::Drop, -240, 290);
    fill(8, 7, 11, 7, Kind::Floor, Room::Drop, -150, 290);
    fill(8, 0, 11, 0, Kind::Floor, Room::Split, 120, 540);
    fill(8, 1, 11, 2, Kind::Floor, Room::Split, 0, 540);
    fill(13, 2, 15, 5, Kind::Floor, Room::Tall, 0, 1460);

    dark(8, 4, 11, 7);
    dark(8, 0, 11, 2);
    dark(13, 2, 15, 5);
    dark(7, 3, 12, 3);
    field.tiles[7 * Width].noLid = true;

    const auto rule = [&](int x, int z, Side side) -> EdgeRule& { return field.Rule(EdgeAt(x, z, side)); };
    std::vector<EdgeKey> orderedStepKeys;
    const auto run = [&](int x, int z, Side side, int from, int to) {
        auto& edge = rule(x, z, side);
        edge.crossings.push_back({from, to});
        edge.stepRuns.push_back({from, to});
        orderedStepKeys.push_back(edge.key);
    };
    const auto opening = [&](int x, int z, Side side, int from, int to) {
        rule(x, z, side).openings.push_back({from, to, 0, 220});
    };
    for (int x = 8; x <= 11; ++x) rule(x, 4, Side::South).omitWall = true;
    run(9, 7, Side::South, 0, 300);
    for (int x = 8; x <= 11; ++x) rule(x, 0, Side::North).guard = Guard::Glass;
    rule(8, 0, Side::North).crossings.push_back({0, 125});
    run(10, 0, Side::North, 100, 220);
    run(2, 1, Side::East, 0, 300);
    rule(2, 0, Side::East).crossings.push_back({0, 120});

    opening(0, 3, Side::North, 60, 210);
    opening(4, 6, Side::East, 50, 200);
    opening(6, 3, Side::North, 90, 240);
    opening(5, 2, Side::North, 70, 220);
    opening(3, 1, Side::East, 80, 230);
    opening(7, 2, Side::East, 60, 210);
    opening(11, 2, Side::East, 90, 240);
    opening(11, 7, Side::East, 110, 270);
    opening(12, 0, Side::East, 80, 220);
    opening(12, 7, Side::East, 60, 200);
    opening(12, 3, Side::East, 90, 250);
    opening(15, 1, Side::East, 80, 230);

    struct Segment { int from, floor, ceiling; const EdgeRule* override; };
    for (auto axis : {Axis::X, Axis::Z}) {
        const int lines = axis == Axis::X ? Width + 1 : Depth + 1;
        const int cells = axis == Axis::X ? Depth : Width;
        for (int line = 0; line < lines; ++line) {
            std::vector<Segment> segments;
            for (int c = 0; c < cells; ++c) {
                const auto& a = axis == Axis::X ? field.At(line - 1, c) : field.At(c, line - 1);
                const auto& b = axis == Axis::X ? field.At(line, c) : field.At(c, line);
                const bool occupiedA = a.Occupied(), occupiedB = b.Occupied();
                if (!occupiedA && !occupiedB) continue;
                const EdgeKey key{axis, line, c};
                const auto found = std::find_if(field.edges.begin(), field.edges.end(), [&](const EdgeRule& r) {
                    return r.key.axis == axis && r.key.line == line && r.key.along == c;
                });
                const auto* custom = found != field.edges.end() ? &*found : nullptr;
                if (custom && custom->omitWall) continue;
                const bool between = occupiedA && occupiedB;
                const bool wall = between ? a.room != b.room : (occupiedA ? b.kind : a.kind) == Kind::Outside;
                if (wall) {
                    const int floor = between ? std::min(a.floor, b.floor) : (occupiedA ? a.floor : b.floor);
                    const int ceiling = between ? std::max(a.ceiling, b.ceiling) : (occupiedA ? a.ceiling : b.ceiling);
                    segments.push_back({Cell * c, floor, ceiling, custom});
                    continue;
                }
                const std::vector<Span> spans = custom ? RemainingSpans(custom->crossings) : std::vector<Span>{{0, Cell}};
                const bool voidEdge = (occupiedA && b.kind == Kind::Void) || (occupiedB && a.kind == Kind::Void);
                if (voidEdge) {
                    addGuard(key, Guard::Rail, occupiedA ? -1 : 1, occupiedA ? a.floor : b.floor, spans);
                    continue;
                }
                if (!between || a.floor == b.floor) continue;
                const int low = std::min(a.floor, b.floor), high = std::max(a.floor, b.floor);
                const int highSide = a.floor < b.floor ? 1 : -1;
                field.ledges.push_back({key, -highSide, low, high, spans});
                auto guard = custom ? custom->guard : Guard::None;
                if (guard == Guard::None && high - low > GuardDrop) guard = Guard::Rail;
                if (guard != Guard::None) addGuard(key, guard, highSide, high, spans);
            }
            for (std::size_t first = 0; first < segments.size();) {
                const auto& entry = segments[first];
                std::size_t end = first + 1;
                while (end < segments.size() && segments[end].from == segments[end - 1].from + Cell &&
                       segments[end].floor == entry.floor && segments[end].ceiling == entry.ceiling) ++end;
                const bool previous = first > 0 && segments[first - 1].from + Cell == entry.from;
                const int last = segments[end - 1].from + Cell;
                const bool next = end < segments.size() && segments[end].from == last;
                WallRun merged{axis, line * Cell, entry.from - (previous ? 0 : WallThickness / 2),
                    last + (next ? 0 : WallThickness / 2), entry.floor, entry.ceiling, {}};
                for (auto i = first; i < end; ++i) {
                    if (!segments[i].override) continue;
                    for (auto o : segments[i].override->openings) {
                        o.from += segments[i].from - merged.from;
                        o.to += segments[i].from - merged.from;
                        merged.openings.push_back(o);
                    }
                }
                field.walls.push_back(std::move(merged));
                first = end;
            }
        }
    }
    // NEW rail geometry shares the actual return post. The joined endpoints
    // move in rendering; the physical guard keeps its original inset and span.
    for (auto& guard : field.guards) {
        if (guard.style != Guard::Rail) continue;
        const auto key = guard.key;
        const bool axisX = key.axis == Axis::X;
        const auto join = [&](int end, int u) {
            const int ix = axisX ? key.line : end;
            const int iz = axisX ? end : key.line;
            const auto peerMeets = [&](int direction, int peerSide) {
                const EdgeKey peerKey{axisX ? Axis::Z : Axis::X, end, key.line - (direction < 0)};
                return std::any_of(field.guards.begin(), field.guards.end(), [&](const GuardRun& peer) {
                    return peer.key.axis == peerKey.axis && peer.key.line == peerKey.line &&
                        peer.key.along == peerKey.along && peer.style == Guard::Rail &&
                        peer.height == guard.height && peer.occupiedSide == peerSide &&
                        std::any_of(peer.parts.begin(), peer.parts.end(), [direction](const GuardPart& part) {
                            return direction > 0 ? part.span.from == 0 : part.span.to == Cell;
                        });
                });
            };
            if (peerMeets(guard.occupiedSide, u)) return -8;
            if (!peerMeets(-guard.occupiedSide, -u)) return 0;
            const auto cell = [&](int along, int inward) -> const Tile& {
                const int xDir = axisX ? inward : along;
                const int zDir = axisX ? along : inward;
                return field.At(ix - (xDir < 0), iz - (zDir < 0));
            };
            const auto& first = cell(u, guard.occupiedSide);
            const auto& behind = cell(-u, guard.occupiedSide);
            const auto& across = cell(-u, -guard.occupiedSide);
            return behind.Occupied() && behind.room == first.room && behind.room == across.room &&
                behind.floor == first.floor && behind.floor == across.floor ? 8 : 0;
        };
        for (auto& part : guard.parts) {
            part.joinFrom = part.span.from == 0 ? join(key.along, 1) : 0;
            part.joinTo = part.span.to == Cell ? join(key.along + 1, -1) : 0;
        }
    }

    for (const auto& key : orderedStepKeys) {
        const auto& edge = field.Rule(key);
        const bool alongZ = key.axis == Axis::X;
        const int a = alongZ ? field.At(key.line - 1, key.along).floor : field.At(key.along, key.line - 1).floor;
        const int b = alongZ ? field.At(key.line, key.along).floor : field.At(key.along, key.line).floor;
        for (const auto& step : edge.stepRuns)
            field.steps.push_back({key, b > a ? 1 : -1, std::min(a, b), std::max(a, b), step});
    }
    return field;
}

struct V1Section {
    int minX, minZ, maxX, maxZ;
    int visibleFloor, slabBottom, slabTop, patchFloor, patchCeiling;
};
inline constexpr V1Section V1Cut{600, 1200, 1200, 1800, 0, -25, -5, -390, -100};

} // namespace frontrooms::migration::structures_sp3
