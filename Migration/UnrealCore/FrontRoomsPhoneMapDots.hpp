#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

// The phone's floor map on the dot grid, dot for dot as Unity's FrontRoomsPhoneMapDots draws it (Goldens/phone-map.txt): north up, 5, 8 or
// 12 dots to a cell, and only what the phone holds of the floor. What belongs to a spot (the plan's glyphs, a locked door, a seen EXIT)
// keeps its cell; the player's arrow, a room's marks and its stamps share a row that gives way to it anywhere in the room.
namespace frontrooms::migration::phone_map {

inline constexpr int Width = 144, Height = 192;

// A dot: clear, inked, or one of the pattern that fills a room walked before. The glass inks the last two alike.
inline constexpr std::uint8_t Clear = 0, Ink = 1, Walked = 2;

// A small picture, a row a byte, its left dot in the lowest bit.
struct Bits final {
    int width = 0, height = 0;
    std::array<std::uint8_t, 7> rows{};
};

enum class Mark : std::uint8_t { LockedDoor, Exit, StairDoor, Station, DocumentSource };

struct Icons final {
    std::array<Bits, 8> arrows;   // North, then clockwise.
    std::array<Bits, 5> marks;    // As Mark counts them. The plan's own EXIT and stairs are drawn with the same.
    std::array<Bits, 4> stamps;
    Bits plan;                    // Where a plan the player read hangs. Never a ring: players took it for themselves.
};

struct MapCell final {
    GridCoord at, room;
    std::array<EdgeKind, 4> edges{};   // East, north, west, south.
};

// What the phone holds of a floor. The cells stand in the order it learned them.
struct Floor final {
    std::vector<MapCell> cells;
    std::vector<GridCoord> walkedRooms, trail, route, exits, stairs;
    std::vector<std::pair<Mark, GridCoord>> marks;
    std::vector<std::pair<GridCoord, int>> stamps;   // A room and a bit for each stamp.
    std::optional<GridCoord> currentRoom, youAreHere;
    bool hasPlan = false, routeContinues = false;
};

struct Point final {
    double x = 0., y = 0.;
};

struct Look final {
    int cell = 8;
    bool here = true;              // The floor the player is on: the room they are in is lit, and the view follows it.
    std::optional<Point> centre;   // Where a pan took the view, in cells.
    int arrow = -1;                // The way they face: 0 north, then clockwise to 7.
    bool arrowOff = false;         // The arrow keeps its place and is not drawn.
    bool garbled = false;          // One still wrong picture.
};

// Where the map stands in its area: cell column x begins at dot originX + x * cell, cell row y ends at originY - y * cell.
struct View final {
    CellRect area;
    int cell = 8, originX = 0, originY = 0;
    Point centre;

    // A dot on a wall belongs to the cell right of it and to the one below it.
    GridCoord CellAt(int x, int y) const {
        return {static_cast<std::int32_t>(std::floor(double(x - originX) / cell)), static_cast<std::int32_t>(std::floor(double(originY - 1 - y) / cell))};
    }
};

// A stamp's tile as drawn, for the finger that takes it off again.
struct Tag final {
    CellRect box;
    GridCoord room;
    int stamp = 0;
};

struct Drawn final {
    std::optional<View> view;   // None while nothing of the floor is known.
    std::vector<Tag> tags;      // The topmost first.
};

class Dots final {
public:
    std::array<std::uint8_t, Width * Height> values{};

    void Clip(int x0, int y0, int x1, int y1) { left = std::max(0, x0); top = std::max(0, y0); right = std::min(Width, x1); bottom = std::min(Height, y1); }
    std::uint8_t At(int x, int y) const { return x < 0 || y < 0 || x >= Width || y >= Height ? Clear : values[y * Width + x]; }
    void Put(int x, int y, std::uint8_t value) {
        if (x >= left && x < right && y >= top && y < bottom) values[y * Width + x] = value;
    }
    void Box(int x, int y, int w, int h, std::uint8_t value) {
        for (int row = std::max(y, top); row < std::min(y + h, bottom); ++row)
            for (int column = std::max(x, left); column < std::min(x + w, right); ++column) values[row * Width + column] = value;
    }
    void Picture(const Bits& bits, int x, int y, std::uint8_t value) {
        for (int row = 0; row < bits.height; ++row)
            for (int column = 0; column < bits.width; ++column)
                if (bits.rows[row] >> column & 1) Put(x + column, y + row, value);
    }
    // In a clear ring one dot wide, or in an inked one where the picture itself is knocked out of ink.
    void Ringed(const Bits& bits, int x, int y, std::uint8_t value) {
        Box(x - 1, y - 1, bits.width + 2, bits.height + 2, value == Clear ? Ink : Clear);
        Picture(bits, x, y, value);
    }

private:
    int left = 0, top = 0, right = Width, bottom = Height;
};

namespace detail {

inline int Round(double value) { return static_cast<int>(std::nearbyint(value)); }   // Halves to even.
inline int Down(double value) { return static_cast<int>(std::floor(value)); }
inline int Wrap(int value, int span) { return (value % span + span) % span; }
inline int Sign(int value) { return (value > 0) - (value < 0); }

inline constexpr std::array<GridCoord, 4> Steps{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
inline GridCoord Beside(GridCoord at, int side) { return {at.x + Steps[side].x, at.y + Steps[side].y}; }
inline Point Middle(GridCoord at) { return {at.x + .5, at.y + .5}; }
inline bool SouthWestFirst(GridCoord a, GridCoord b) { return a.y != b.y ? a.y < b.y : a.x < b.x; }
inline bool Passable(EdgeKind kind) { return kind != EdgeKind::Wall && kind != EdgeKind::Window; }

struct Hash final {
    std::size_t operator()(GridCoord at) const noexcept {
        return static_cast<std::size_t>((std::uint64_t(std::uint32_t(at.x)) << 32 | std::uint32_t(at.y)) * 0x9E3779B97F4A7C15ull >> 32);
    }
};

class Known final {
public:
    using Room = std::vector<const MapCell*>;
    struct Edge final { EdgeKind kind; const MapCell* beyond; };

    explicit Known(const Floor& floor) {
        cells.reserve(floor.cells.size());
        for (const auto& cell : floor.cells) {
            auto& room = rooms[cell.room];
            cells.emplace(cell.at, std::pair{&cell, static_cast<int>(room.size())});
            room.push_back(&cell);
        }
    }

    const MapCell* Find(GridCoord at) const { const auto found = cells.find(at); return found == cells.end() ? nullptr : found->second.first; }
    bool Has(GridCoord room, GridCoord at) const { const auto* cell = Find(at); return cell && cell->room == room; }
    int PlaceInRoom(GridCoord at) const { return cells.at(at).second; }
    const Room& Cells(GridCoord room) const { static const Room none; const auto found = rooms.find(room); return found == rooms.end() ? none : found->second; }

    // A plan and a walk can disagree about an edge: the stronger word of its two sides holds.
    Edge Across(const MapCell& cell, int side) const {
        const auto rank = [](EdgeKind kind) { return kind == EdgeKind::Wall ? 4 : kind == EdgeKind::Window ? 3 : kind == EdgeKind::Door ? 2 : kind == EdgeKind::Arch ? 1 : 0; };
        const auto* beyond = Find(Beside(cell.at, side));
        const EdgeKind own = cell.edges[side], other = beyond ? beyond->edges[(side + 2) & 3] : own;
        return {rank(own) >= rank(other) ? own : other, beyond};
    }

    // The middle of its cells; where that lies outside the room (an L), the middle of its cell nearest to it.
    std::optional<Point> Centre(GridCoord room) const {
        const auto& own = Cells(room);
        if (own.empty()) return {};
        double x = 0., y = 0.;
        for (const auto* cell : own) { x += cell->at.x; y += cell->at.y; }
        const Point mean{x / own.size() + .5, y / own.size() + .5};
        if (Has(room, {Down(mean.x), Down(mean.y)})) return mean;
        const auto away = [mean](const MapCell* cell) { const double dx = cell->at.x + .5 - mean.x, dy = cell->at.y + .5 - mean.y; return dx * dx + dy * dy; };
        return Middle((*std::min_element(own.begin(), own.end(), [&](const auto* a, const auto* b) { return away(a) < away(b); }))->at);
    }

    bool OpensInto(GridCoord from, GridCoord into) const {
        if (from == into) return false;
        for (const auto* cell : Cells(from))
            for (int side = 0; side < 4; ++side)
                if (const auto edge = Across(*cell, side); edge.beyond && edge.beyond->room == into && Passable(edge.kind)) return true;
        return false;
    }

    // Its cells fill a rectangle with nothing standing between them.
    bool IsClearRectangle(GridCoord room) const {
        const auto& own = Cells(room);
        if (own.empty()) return false;
        const auto box = Box(own);
        if (std::int64_t(box.w) * box.h != std::int64_t(own.size())) return false;
        for (const auto* cell : own)
            for (int side = 0; side < 2; ++side)
                if (const auto edge = Across(*cell, side); edge.beyond && edge.beyond->room == room && edge.kind != EdgeKind::Open) return false;
        return true;
    }

    static CellRect Box(const Room& own) {
        GridCoord low = own.front()->at, high = low;
        for (const auto* cell : own) {
            low = {std::min(low.x, cell->at.x), std::min(low.y, cell->at.y)};
            high = {std::max(high.x, cell->at.x), std::max(high.y, cell->at.y)};
        }
        return {low.x, low.y, high.x - low.x + 1, high.y - low.y + 1};
    }

private:
    std::unordered_map<GridCoord, std::pair<const MapCell*, int>, Hash> cells;
    std::unordered_map<GridCoord, Room, Hash> rooms;
};

inline bool AtSpot(Mark mark) { return mark == Mark::LockedDoor || mark == Mark::Exit || mark == Mark::StairDoor; }

// A seen EXIT or stair door within a cell of the plan's own glyph is that glyph.
inline bool IsBeside(const std::vector<GridCoord>& cells, GridCoord at) {
    return std::any_of(cells.begin(), cells.end(), [at](GridCoord cell) { return std::abs(cell.x - at.x) <= 1 && std::abs(cell.y - at.y) <= 1; });
}

inline std::optional<View> Stand(const Floor& floor, const Known& known, CellRect area, const Look& look) {
    if (floor.cells.empty()) return {};
    GridCoord low = floor.cells.front().at, high = low;
    const auto add = [&](GridCoord at) {
        low = {std::min(low.x, at.x), std::min(low.y, at.y)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y)};
    };
    for (const auto& cell : floor.cells) add(cell.at);
    for (const auto& [mark, at] : floor.marks) if (AtSpot(mark)) add(at);
    Point centre{(low.x + high.x + 1) / 2., (low.y + high.y + 1) / 2.};
    if (look.centre) centre = *look.centre;
    else if (look.here && floor.currentRoom) centre = known.Centre(*floor.currentRoom).value_or(centre);
    // A floor that fits is centred; else the view stops at its edges, two dots short of the area's.
    const auto stop = [](double at, int from, int to, double span) { return to - from <= span ? (from + to) / 2. : std::min(std::max(at, from + span / 2), to - span / 2); };
    centre.x = stop(centre.x, low.x, high.x + 1, (area.w - 4) / double(look.cell));
    centre.y = stop(centre.y, low.y, high.y + 1, (area.h - 4) / double(look.cell));
    return View{area, look.cell, area.x + (area.w >> 1) - Round(centre.x * look.cell), area.y + (area.h >> 1) + Round(centre.y * look.cell), centre};
}

class Drawing final {
public:
    Drawing(Dots& target, const Floor& held, const Known& found, const View& where, const Look& asked, const Icons& pictures)
        : dots(target), floor(held), known(found), look(asked), icons(pictures), cell(where.cell), ox(where.originX), oy(where.originY),
          x0(std::max(0, where.area.x)), y0(std::max(0, where.area.y)), x1(std::min(Width, where.area.x + where.area.w)), y1(std::min(Height, where.area.y + where.area.h)) {}

    std::vector<Tag> Draw() {
        if (x0 >= x1 || y0 >= y1) return {};
        dots.Clip(x0, y0, x1, y1);
        const auto current = look.here && floor.currentRoom && known.Centre(*floor.currentRoom) ? floor.currentRoom : std::nullopt;
        // A room walked before: one dot in nine, on the glass's own grid, so that it stays put while the map pans.
        for (const auto room : floor.walkedRooms)
            if (room != current) Fill(room, 1, [this](int x, int y) { if (x % 3 == 1 && y % 3 == 1) dots.Put(x, y, Walked); });
        // The room the player is in is solid, one clear dot inside its walls. What is drawn on it is knocked out of it.
        if (current) Fill(*current, 2, [this](int x, int y) { lit[y * Width + x] = true; dots.Put(x, y, Ink); });
        Edges();
        Route();
        Trail();
        for (const auto at : floor.stairs) Glyph(icons.marks[int(Mark::StairDoor)], at);
        for (const auto at : floor.exits) Glyph(icons.marks[int(Mark::Exit)], at);
        if (floor.youAreHere) Glyph(icons.plan, *floor.youAreHere);
        auto tags = Rows(current);
        PinExits();
        if (look.garbled) Garble();
        dots.Clip(0, 0, Width, Height);
        return tags;
    }

private:
    struct Box final {
        int x, y, w, h;
        // Meets the other with a dot's ring round it.
        bool Touches(const Box& other) const { return x - 1 < other.x + other.w && other.x < x + w + 1 && y - 1 < other.y + other.h && other.y < y + h + 1; }
    };
    struct Item final {
        enum class Kind { Arrow, Mark, Stamp } kind;
        int which;
        const Bits* bits;
        Box box{};
    };
    struct Row final {
        GridCoord key;
        bool atCell;                     // On its cell; else its room's row.
        std::optional<GridCoord> room;   // Of a cell's row, when the cell is known.
        std::optional<Point> centre;     // None while no cell of its room is known.
        std::vector<Item> items;
        bool joined = false;             // A cell's row that its room's row took in.
    };
    struct Node final {
        const MapCell* cell;
        int room, ends = 0, toGo = -1;
        std::array<int, 4> to{-1, -1, -1, -1}, from{-1, -1, -1, -1}, turns{};
    };

    Dots& dots;
    const Floor& floor;
    const Known& known;
    const Look& look;
    const Icons& icons;
    const int cell, ox, oy, x0, y0, x1, y1;
    std::array<bool, Width * Height> lit{};
    std::vector<Box> glyphs;

    std::uint8_t InkAt(int x, int y) const { return x >= 0 && y >= 0 && x < Width && y < Height && lit[y * Width + x] ? Clear : Ink; }
    GridCoord DotOf(Point at) const { return {Down(ox + at.x * cell), Down(oy - at.y * cell)}; }

    // Every dot of the room at least so many dots inside its walls and the glass.
    template <class Visit> void Fill(GridCoord room, int inside, Visit&& visit) {
        std::array<bool, Width * Height> mask{};
        int fromX = Width, toX = -1, fromY = Height, toY = -1;
        for (const auto* own : known.Cells(room)) {
            const int left = std::max(ox + own->at.x * cell, std::max(0, x0 - 2)), right = std::min(ox + (own->at.x + 1) * cell, std::min(Width, x1 + 2) - 1);
            const int top = std::max(oy - (own->at.y + 1) * cell, std::max(0, y0 - 2)), bottom = std::min(oy - own->at.y * cell, std::min(Height, y1 + 2) - 1);
            if (left > right || top > bottom) continue;
            for (int y = top; y <= bottom; ++y) std::fill_n(mask.begin() + y * Width + left, right - left + 1, true);
            fromX = std::min(fromX, left); toX = std::max(toX, right); fromY = std::min(fromY, top); toY = std::max(toY, bottom);
        }
        const auto within = [&](int x, int y) {
            if (x < inside || y < inside || x + inside >= Width || y + inside >= Height) return false;
            for (int row = y - inside; row <= y + inside; ++row)
                for (int column = x - inside; column <= x + inside; ++column) if (!mask[row * Width + column]) return false;
            return true;
        };
        for (int y = std::max(fromY, y0); y <= std::min(toY, y1 - 1); ++y)
            for (int x = std::max(fromX, x0); x <= std::min(toX, x1 - 1); ++x) if (within(x, y)) visit(x, y);
    }

    // Doors keep a stub at each end, arches only their corners. Once a plan is held, what closes off the unknown is two dots thick. Glass
    // is a line, a clear dot and a line; all clear dots go down first, so no window cuts into another edge's line.
    void Edges() {
        const int stub = std::max(2, Round(cell / 4.));
        for (const bool clearing : {true, false})
            for (const auto& own : floor.cells) {
                const int left = ox + own.at.x * cell, right = left + cell, bottom = oy - own.at.y * cell, top = bottom - cell;
                if (right + 2 < x0 || left - 2 >= x1 || bottom + 2 < y0 || top - 2 >= y1) continue;
                for (int side = 0; side < 4; ++side) {
                    const auto [kind, beyond] = known.Across(own, side);
                    const bool door = kind == EdgeKind::Door, arch = kind == EdgeKind::Arch, glass = kind == EdgeKind::Window;
                    if (kind == EdgeKind::Open || (clearing && !glass)) continue;
                    const bool thick = floor.hasPlan && !beyond && (kind == EdgeKind::Wall || door);
                    const int outX = Steps[side].x, outY = -Steps[side].y, alongX = side % 2, alongY = 1 - side % 2;
                    for (int i = 0; i <= cell; ++i) {
                        const int x = (side == 0 ? right : left) + alongX * i, y = (side == 3 ? bottom : top) + alongY * i;
                        if (clearing) { dots.Put(x + outX, y + outY, Clear); continue; }
                        if ((door && i >= stub && i <= cell - stub) || (arch && i > 0 && i < cell)) continue;
                        dots.Put(x, y, Ink);
                        if (thick) dots.Put(x + outX, y + outY, Ink);
                        if (glass) dots.Put(x + 2 * outX, y + 2 * outY, Ink);
                    }
                }
            }
    }

    // The printed route: two dots wide, three on and two off, to an arrowhead short of the stairs; one that runs on past its paper ends at
    // its last cell's far edge and goes on in single dots for one cell more.
    void Route() {
        const auto count = floor.route.size();
        if (count < 2) return;
        std::vector<GridCoord> way;
        for (const auto at : floor.route) way.push_back(DotOf(Middle(at)));
        auto& end = way.back();
        const auto before = way[count - 2];
        const int back = floor.routeContinues ? cell / 2 - cell : cell / 2 + 1;
        end = {end.x - Sign(end.x - before.x) * back, end.y - Sign(end.y - before.y) * back};
        int phase = 0;
        for (std::size_t leg = 0; leg + 1 < count; ++leg) {
            const auto a = way[leg], b = way[leg + 1];
            const int steps = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
            for (int i = 0; i < steps; ++i) {
                const int x = Round(a.x + double(b.x - a.x) * i / steps), y = Round(a.y + double(b.y - a.y) * i / steps);
                if (phase++ % 5 >= 3) continue;
                for (int dx = -1; dx <= 0; ++dx)
                    for (int dy = -1; dy <= 0; ++dy) dots.Put(x + dx, y + dy, InkAt(x + dx, y + dy));
            }
        }
        const int dx = Sign(end.x - before.x), dy = Sign(end.y - before.y);
        for (int row = 0; row < 3; ++row)
            for (int across = row - 3; across < 3 - row; ++across) {
                const int x = dx != 0 ? end.x - dx * (3 - row) - (dx > 0 ? 0 : 1) : end.x + across;
                const int y = dx != 0 ? end.y + across : end.y - dy * (3 - row) - (dy > 0 ? 0 : 1);
                dots.Put(x, y, InkAt(x, y));
            }
        if (!floor.routeContinues) return;
        static constexpr Bits Block{2, 2, {3, 3}};
        for (int i = 2; i <= cell; i += 4) {
            const int x = end.x - 1 + dx * i - (dx < 0), y = end.y - 1 + (dx != 0 ? 0 : dy * i) - (dy < 0);
            dots.Ringed(Block, x, y, InkAt(x, y));
        }
    }

    // The last nine rooms walked, a line from door to door beside the printed route. It breaks where one room does not open into the next.
    void Trail() {
        const int count = static_cast<int>(floor.trail.size());
        for (int from = std::max(0, count - 9); from + 1 < count;) {
            int to = from;
            while (to + 1 < count && known.OpensInto(floor.trail[to], floor.trail[to + 1])) ++to;
            if (to > from) Walk(from, to - from);
            from = std::max(to, from + 1);
        }
    }

    // One unbroken run, from the middle of its first room to the door into its last: the fewest cells, then the fewest turns, then east,
    // north, west, south.
    void Walk(int first, int count) {
        const auto room = [&](int index) { return floor.trail[first + index]; };
        std::vector<Node> nodes;
        std::vector<int> base;
        for (int index = 0; index < count; ++index) {
            base.push_back(static_cast<int>(nodes.size()));
            for (const auto* own : known.Cells(room(index))) nodes.push_back({own, index});
        }
        const int total = static_cast<int>(nodes.size()), firstRoom = count > 1 ? base[1] : total;
        for (auto& node : nodes)
            for (int side = 0; side < 4; ++side) {
                const auto [kind, beyond] = known.Across(*node.cell, side);
                if (!beyond || !Passable(kind)) continue;
                if (node.room == count - 1 && beyond->room == room(count)) node.ends |= 1 << side;
                const int next = beyond->room == room(node.room) ? node.room : node.room + 1 < count && beyond->room == room(node.room + 1) ? node.room + 1 : -1;
                if (next >= 0) node.to[side] = base[next] + known.PlaceInRoom(beyond->at);
            }
        for (int from = 0; from < total; ++from)
            for (int side = 0; side < 4; ++side) if (const int to = nodes[from].to[side]; to >= 0) nodes[to].from[side] = from;
        // From the ends back: the cells still to go, then the turns still to go by the heading a cell is entered with.
        std::vector<int> order;
        for (int at = 0; at < total; ++at) if (nodes[at].ends) { nodes[at].toGo = 0; order.push_back(at); }
        for (std::size_t head = 0; head < order.size(); ++head)
            for (int side = 0; side < 4; ++side)
                if (const int from = nodes[order[head]].from[side]; from >= 0 && nodes[from].toGo < 0) { nodes[from].toGo = nodes[order[head]].toGo + 1; order.push_back(from); }
        const auto turnsFrom = [&](const Node& node, int heading) {
            int best = std::numeric_limits<int>::max();
            for (int side = 0; side < 4; ++side)
                if (const int to = node.to[side]; to >= 0 && nodes[to].toGo == node.toGo - 1) best = std::min(best, nodes[to].turns[side] + (heading >= 0 && side != heading));
            return best;
        };
        for (const int at : order)
            for (int heading = 0; heading < 4; ++heading) nodes[at].turns[heading] = nodes[at].toGo == 0 ? 1 - (nodes[at].ends >> heading & 1) : turnsFrom(nodes[at], heading);

        const Point middle = *known.Centre(room(0));
        int at = -1, turns = 0;
        const auto startTurns = [&](int node) { return nodes[node].toGo == 0 ? 0 : turnsFrom(nodes[node], -1); };
        if (const GridCoord under{Down(middle.x), Down(middle.y)}; known.Has(room(0), under) && nodes[known.PlaceInRoom(under)].toGo >= 0)
            turns = startTurns(at = known.PlaceInRoom(under));
        else
            for (int other = 0; other < firstRoom; ++other) {
                if (nodes[other].toGo < 0) continue;
                const int its = startTurns(other);
                if (at >= 0 && (nodes[other].toGo != nodes[at].toGo ? nodes[other].toGo > nodes[at].toGo : its != turns ? its > turns
                    : !SouthWestFirst(nodes[other].cell->at, nodes[at].cell->at))) continue;
                at = other;
                turns = its;
            }
        Point from = middle;
        if (at < 0) {
            // No way through the cells (a room the map cut in two): from door to door along the rooms' middles.
            for (int index = 0; index < count; ++index)
                if (const auto door = DoorBetween(room(index), room(index + 1))) { Leg(CentreLines(room(index), from, *door)); from = *door; }
            return;
        }
        std::vector<Point> leg{Middle(nodes[at].cell->at)};
        for (int heading = -1;;) {
            const Node& node = nodes[at];
            int side = -1, next = -1;
            if (node.toGo == 0) {
                if (heading >= 0 && (node.ends >> heading & 1)) side = heading;
                else for (side = 0; !(node.ends >> side & 1);) ++side;
            } else {
                for (int way = 0; way < 4 && side < 0; ++way)
                    if (const int to = node.to[way]; to >= 0 && nodes[to].toGo == node.toGo - 1 && nodes[to].turns[way] + (heading >= 0 && way != heading) == turns) { side = way; next = to; }
                if (side < 0) return;
            }
            if (next < 0 || nodes[next].room != node.room) {
                const Point own = Middle(node.cell->at), door{own.x + Steps[side].x * .5, own.y + Steps[side].y * .5};
                leg.push_back(door);
                Leg(known.IsClearRectangle(room(node.room)) ? CentreLines(room(node.room), from, door) : leg);
                if (next < 0) return;
                from = door;
                leg = {door};
            }
            leg.push_back(Middle(nodes[next].cell->at));
            turns = nodes[next].turns[side];
            heading = side;
            at = next;
        }
    }

    // From one wall of a room to another along its middle lines.
    std::vector<Point> CentreLines(GridCoord room, Point from, Point to) const {
        const Point centre = *known.Centre(room);
        const auto spine = [centre](Point at, bool& vertical) -> Point {
            const bool lineX = std::abs(at.x - std::nearbyint(at.x)) < 1e-6, lineY = std::abs(at.y - std::nearbyint(at.y)) < 1e-6;
            vertical = lineX && !lineY;
            return vertical ? Point{centre.x, at.y} : lineY && !lineX ? Point{at.x, centre.y} : at;
        };
        bool vertical = false, ignored = false;
        const Point a = spine(from, vertical), b = spine(to, ignored);
        std::vector<Point> line{from, a};
        if (std::abs(a.x - b.x) > 1e-6 && std::abs(a.y - b.y) > 1e-6) line.push_back(vertical ? Point{a.x, b.y} : Point{b.x, a.y});
        line.push_back(b);
        line.push_back(to);
        return line;
    }

    std::optional<Point> DoorBetween(GridCoord from, GridCoord into) const {
        const MapCell* best = nullptr;
        int bestSide = 0;
        bool passable = false;
        for (const auto* own : known.Cells(from))
            for (int side = 0; side < 4; ++side) {
                const auto [kind, beyond] = known.Across(*own, side);
                if (!beyond || beyond->room != into || (passable && !Passable(kind))) continue;
                if (best && passable == Passable(kind) && !SouthWestFirst(own->at, best->at)) continue;
                best = own;
                bestSide = side;
                passable = Passable(kind);
            }
        if (!best) return {};
        return Point{best->at.x + .5 + Steps[bestSide].x * .5, best->at.y + .5 + Steps[bestSide].y * .5};
    }

    void Leg(const std::vector<Point>& points) {
        for (std::size_t i = 1; i < points.size(); ++i) {
            const auto a = DotOf(points[i - 1]), b = DotOf(points[i]);
            const int steps = std::max({std::abs(b.x - a.x), std::abs(b.y - a.y), 1});
            for (int step = 0; step <= steps; ++step) {
                const int x = Round(a.x + 2 + double(b.x - a.x) * step / steps), y = Round(a.y + 2 + double(b.y - a.y) * step / steps);
                dots.Put(x, y, InkAt(x, y));
            }
        }
    }

    void Glyph(const Bits& bits, GridCoord at) {
        const auto dot = DotOf(Middle(at));
        glyphs.push_back({dot.x - bits.width / 2, dot.y - bits.height / 2, bits.width, bits.height});
        dots.Ringed(bits, glyphs.back().x, glyphs.back().y, InkAt(dot.x, dot.y));
    }

    std::vector<Tag> Rows(std::optional<GridCoord> current) {
        std::vector<Row> rows;
        const auto rowOf = [&](GridCoord key, bool atCell) -> Row& {
            for (auto& row : rows) if (row.atCell == atCell && row.key == key) return row;
            const auto* under = atCell ? known.Find(key) : nullptr;
            return rows.emplace_back(Row{key, atCell, under ? std::optional(under->room) : std::nullopt, atCell ? std::optional(Middle(key)) : known.Centre(key)});
        };
        for (const auto& [mark, at] : floor.marks) {
            if ((mark == Mark::Exit && IsBeside(floor.exits, at)) || (mark == Mark::StairDoor && IsBeside(floor.stairs, at))) continue;
            if (auto& row = rowOf(at, AtSpot(mark)); !HasMark(row, int(mark))) row.items.push_back({Item::Kind::Mark, int(mark), &icons.marks[int(mark)]});
        }
        std::vector<std::pair<GridCoord, std::pair<GridCoord, int>>> stamped;   // By the south-west cell the room holds now.
        for (const auto& stamps : floor.stamps) {
            const auto& own = known.Cells(stamps.first);
            if (stamps.second && !own.empty())
                stamped.push_back({(*std::min_element(own.begin(), own.end(), [](const auto* a, const auto* b) { return SouthWestFirst(a->at, b->at); }))->at, stamps});
        }
        std::sort(stamped.begin(), stamped.end(), [](const auto& a, const auto& b) { return SouthWestFirst(a.first, b.first); });
        for (const auto& [corner, stamps] : stamped)
            for (int stamp = 0; stamp < 4; ++stamp)
                if (stamps.second >> stamp & 1) rowOf(stamps.first, false).items.push_back({Item::Kind::Stamp, stamp, &icons.stamps[stamp]});
        if (current && look.arrow >= 0 && look.arrow < 8) {
            auto& row = rowOf(*current, false);
            row.items.insert(row.items.begin(), Item{Item::Kind::Arrow, look.arrow, &icons.arrows[look.arrow]});
        }
        for (auto& row : rows) if (row.atCell) LayOut(row, *row.centre);
        for (auto& row : rows) if (!row.atCell && row.centre) GiveWay(row, rows);
        std::vector<Tag> tags;
        for (const bool atCell : {true, false})
            for (const auto& row : rows) if (row.atCell == atCell && row.centre && !row.joined) DrawRow(row, tags);
        return tags;
    }

    static bool HasMark(const Row& row, int mark) {
        return std::any_of(row.items.begin(), row.items.end(), [mark](const Item& item) { return item.kind == Item::Kind::Mark && item.which == mark; });
    }

    // Side by side, three dots apart, round this point. A stamp is a tile two dots larger than its picture all round.
    void LayOut(Row& row, Point centre) const {
        int span = -3;
        for (auto& item : row.items) {
            const int edge = item.kind == Item::Kind::Stamp ? 4 : 0;
            item.box.w = item.bits->width + edge;
            item.box.h = item.bits->height + edge;
            span += item.box.w + 3;
        }
        int x = Down(ox + centre.x * cell - span / 2.);
        for (auto& item : row.items) {
            item.box.x = x;
            item.box.y = Down(oy - centre.y * cell - item.box.h / 2.);
            x += item.box.w + 3;
        }
    }

    // A room's row stands where, nearest its middle, it touches nothing that belongs to a spot; else nothing that belongs to a spot of
    // another room, and takes its own room's marks into itself; else in the middle.
    void GiveWay(Row& row, std::vector<Row>& rows) const {
        std::vector<Row*> own, others;
        for (auto& other : rows) if (other.atCell) (other.room == row.key ? own : others).push_back(&other);
        const auto meets = [&row](const Box& box) { return std::any_of(row.items.begin(), row.items.end(), [&box](const Item& item) { return item.box.Touches(box); }); };
        const auto meetsRow = [&meets](const Row* other) { return !other->joined && std::any_of(other->items.begin(), other->items.end(), [&meets](const Item& item) { return meets(item.box); }); };
        const auto meetsOthers = [&] { return std::any_of(glyphs.begin(), glyphs.end(), meets) || std::any_of(others.begin(), others.end(), meetsRow); };
        const Point middle = *row.centre;
        LayOut(row, middle);   // Nearly every row is clear there.
        if (Inside(row.key, middle) && !meetsOthers() && std::none_of(own.begin(), own.end(), meetsRow)) return;
        const auto moves = MovesIn(row.key, middle);
        for (;;) {
            std::optional<Point> clear, second;
            for (const Point move : moves) {
                LayOut(row, move);
                if (meetsOthers()) continue;
                if (!second) second = move;
                if (std::any_of(own.begin(), own.end(), meetsRow)) continue;
                clear = move;
                break;
            }
            LayOut(row, clear ? *clear : second.value_or(middle));
            if (clear) return;
            std::vector<Row*> joining;
            std::copy_if(own.begin(), own.end(), std::back_inserter(joining), meetsRow);
            if (joining.empty()) return;
            for (auto* other : joining) {
                for (const auto& item : other->items)
                    if (!HasMark(row, item.which))
                        row.items.insert(std::find_if(row.items.begin(), row.items.end(), [](const Item& its) { return its.kind == Item::Kind::Stamp; }), item);
                other->joined = true;
            }
        }
    }

    // Every half cell in the room, the nearest to its middle first, then the more upright move, up before down, left before right.
    std::vector<Point> MovesIn(GridCoord room, Point middle) const {
        const auto box = Known::Box(known.Cells(room));
        const int wide = std::min(2 * box.w, 512), high = std::min(2 * box.h, 512);
        std::vector<std::array<int, 4>> order;
        for (int j = -high; j <= high; ++j)
            for (int i = -wide; i <= wide; ++i)
                if (Inside(room, {middle.x + i * .5, middle.y + j * .5})) order.push_back({i * i + j * j, std::abs(i), -j, i});
        std::sort(order.begin(), order.end());
        std::vector<Point> moves;
        for (const auto& move : order) moves.push_back({middle.x + move[3] * .5, middle.y - move[2] * .5});
        return moves;
    }

    // All cells this point touches are the room's: both where it lies on a line between them.
    bool Inside(GridCoord room, Point at) const {
        const auto touched = [](double value) {
            const double line = std::nearbyint(value);
            return std::abs(value - line) < 1e-9 ? std::pair{static_cast<int>(line) - 1, static_cast<int>(line)} : std::pair{Down(value), Down(value)};
        };
        const auto [left, right] = touched(at.x);
        const auto [low, high] = touched(at.y);
        return known.Has(room, {left, low}) && known.Has(room, {right, low}) && known.Has(room, {left, high}) && known.Has(room, {right, high});
    }

    void DrawRow(const Row& row, std::vector<Tag>& tags) {
        for (const auto& item : row.items) {
            if (item.kind == Item::Kind::Arrow && look.arrowOff) continue;
            const auto [x, y, w, h] = item.box;
            const auto ink = InkAt(x + w / 2, y + h / 2);
            if (item.kind != Item::Kind::Stamp) { dots.Ringed(*item.bits, x, y, ink); continue; }
            const std::uint8_t field = ink == Ink ? Clear : Ink;
            dots.Box(x - 1, y - 1, w + 2, h + 2, field);
            dots.Box(x, y, w, h, ink);
            dots.Picture(*item.bits, x + 2, y + 2, field);
            const int left = std::max(x, x0), top = std::max(y, y0), right = std::min(x + w, x1), bottom = std::min(y + h, y1);
            if (left < right && top < bottom) tags.insert(tags.begin(), Tag{{left, top, right - left, bottom - top}, row.key, item.which});
        }
    }

    // A known EXIT outside the view stands at its edge, on the line from the view's middle to it, with an arrowhead that points the way.
    void PinExits() {
        static constexpr std::array<Bits, 8> Heads{{{3, 6, {1, 3, 7, 7, 3, 1}}, {4, 4, {15, 14, 12, 8}}, {6, 3, {12, 30, 63}}, {4, 4, {15, 7, 3, 1}},
            {3, 6, {4, 6, 7, 7, 6, 4}}, {4, 4, {1, 3, 7, 15}}, {6, 3, {63, 30, 12}}, {4, 4, {8, 12, 14, 15}}}};   // East, then against the clock.
        static constexpr std::array<GridCoord, 8> Ways{{{1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}}};
        const auto& bits = icons.marks[int(Mark::Exit)];
        const int halfW = bits.width / 2, halfH = bits.height / 2;
        const Point middle{(x0 + x1) / 2., (y0 + y1) / 2.}, room{(x1 - x0) / 2. - halfW - 6, (y1 - y0) / 2. - halfH - 6};
        if (room.x <= 0 || room.y <= 0) return;
        auto exits = floor.exits;
        for (const auto& [mark, at] : floor.marks) if (mark == Mark::Exit && !IsBeside(exits, at)) exits.push_back(at);
        for (const auto at : exits) {
            const auto dot = DotOf(Middle(at));
            if (dot.x - halfW >= x0 && dot.x - halfW + bits.width <= x1 && dot.y - halfH >= y0 && dot.y - halfH + bits.height <= y1) continue;
            const double dx = dot.x - middle.x, dy = dot.y - middle.y;
            const double share = std::min({1., std::abs(dx) > 1e-6 ? room.x / std::abs(dx) : 1e9, std::abs(dy) > 1e-6 ? room.y / std::abs(dy) : 1e9});
            const int px = Down(middle.x + dx * share), py = Down(middle.y + dy * share);
            const int way = Wrap(Round(std::atan2(-dy, dx) / (std::numbers::pi / 4)), 8);
            const auto& head = Heads[way];
            const int left = px - halfW, top = py - halfH, headX = px + Ways[way].x * 6 - head.width / 2, headY = py + Ways[way].y * 6 - head.height / 2;
            const int boxX = std::min(left, headX), boxY = std::min(top, headY);
            dots.Box(boxX - 1, boxY - 1, std::max(left + bits.width, headX + head.width) - boxX + 2, std::max(top + bits.height, headY + head.height) - boxY + 2, Clear);
            dots.Picture(bits, left, top, Ink);
            dots.Picture(head, headX, headY, Ink);
        }
    }

    // Bands a cell and a half high, each rolled sideways by whole cells; the fifth shows the one two above it.
    void Garble() {
        static constexpr std::array<int, 10> Shifts{0, 2, 0, -1, 1, 0, -2, 1, 0, -1};
        const auto before = dots.values;
        const int band = cell + cell / 2, wide = x1 - x0;
        for (int y = 0; y < y1 - y0; ++y) {
            const int index = y / band, from = index == 4 ? y - 2 * band : y;
            for (int x = 0; x < wide; ++x) dots.Put(x0 + x, y0 + y, before[(y0 + from) * Width + x0 + Wrap(x - Shifts[index % 10] * cell, wide)]);
        }
    }
};

}   // namespace detail

inline std::optional<View> Stand(const Floor& floor, CellRect area, const Look& look) { return detail::Stand(floor, detail::Known(floor), area, look); }

inline Drawn Draw(Dots& dots, const Floor& floor, CellRect area, const Look& look, const Icons& icons) {
    const detail::Known known(floor);
    Drawn drawn{detail::Stand(floor, known, area, look), {}};
    if (drawn.view) drawn.tags = detail::Drawing(dots, floor, known, *drawn.view, look, icons).Draw();
    return drawn;
}

}   // namespace frontrooms::migration::phone_map
