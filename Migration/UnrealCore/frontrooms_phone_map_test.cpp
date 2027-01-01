#include "FrontRoomsPhoneMapDots.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace frontrooms::migration;
using namespace frontrooms::migration::phone_map;

// The phone's map against Unity's pictures of it, every dot (Goldens/phone-map.txt): what the phone held, then how it was looked at and a
// digest of the map's rows. The words above and under the map, and the records that lead there, are the engine's test's.
namespace {

using int32 = std::int32_t;
using uint8 = std::uint8_t;
#include "../Unreal/Source/FrontRooms/FrontRoomsPhoneRaster.inl"

Bits Of(const FPhoneIcon& icon) {
    Bits bits{icon.Width, icon.Height};
    std::copy_n(icon.Row, bits.rows.size(), bits.rows.begin());
    return bits;
}

const Icons Pictures{{Of(Icon_arrow_n), Of(Icon_arrow_ne), Of(Icon_arrow_e), Of(Icon_arrow_se), Of(Icon_arrow_s), Of(Icon_arrow_sw), Of(Icon_arrow_w), Of(Icon_arrow_nw)},
    {Of(Icon_m_locked), Of(Icon_m_exit), Of(Icon_m_stair), Of(Icon_m_station), Of(Icon_m_doc)}, {Of(Icon_s_door), Of(Icon_s_key), Of(Icon_s_note), Of(Icon_s_q)}, Of(Icon_k_map)};

GridCoord Cell(std::istream& line) { GridCoord at; line >> at.x >> at.y; return at; }
std::vector<GridCoord> Cells(std::istream& line) { int count = 0; line >> count; std::vector<GridCoord> cells; while (count-- > 0) cells.push_back(Cell(line)); return cells; }

Floor Held(std::istream& line) {
    Floor floor;
    bool current = false, here = false, stored = false;
    line >> floor.hasPlan >> floor.routeContinues >> current;
    const auto room = Cell(line);
    line >> here;
    const auto reader = Cell(line);
    int count = 0;
    line >> stored >> count;
    if (current) floor.currentRoom = room;
    if (here) floor.youAreHere = reader;
    while (count-- > 0) {
        MapCell cell{Cell(line), Cell(line)};
        int edges = 0, walked = 0;
        line >> edges >> walked;
        for (int side = 3; side >= 0; --side, edges /= 10) cell.edges[side] = static_cast<EdgeKind>(edges % 10);
        floor.cells.push_back(cell);
    }
    floor.walkedRooms = Cells(line);
    floor.trail = Cells(line);
    floor.route = Cells(line);
    floor.exits = Cells(line);
    floor.stairs = Cells(line);
    for (line >> count; count > 0; --count) { int mark = 0; line >> mark; floor.marks.push_back({static_cast<Mark>(mark), Cell(line)}); }
    for (line >> count; count > 0; --count) { const auto at = Cell(line); int mask = 0; line >> mask; floor.stamps.push_back({at, mask}); }
    return floor;
}

std::uint64_t Digest(const Dots& dots, int from, int to, int density) {
    std::uint64_t hash = 14695981039346656037ull;
    for (int y = from; y < to; ++y)
        for (int row = 0; row < density; ++row)
            for (int x = 0; x < Width; ++x)
                for (int column = 0; column < density; ++column) hash = (hash ^ dots.values[y * Width + x]) * 1099511628211ull;
    return hash;
}

void Show(const Dots& dots, int from, int to) {
    for (int y = from; y < to; ++y, std::cerr << '\n')
        for (int x = 0; x < Width; ++x) std::cerr << " #."[dots.values[y * Width + x]];
}

}   // namespace

int main(int count, char** words) {
    std::ifstream file(count > 1 ? words[1] : "Goldens/c6fbf18f/phone-map.txt");
    Floor floor;
    int pictures = 0, tags = 0, wrong = 0, line = 0;
    std::chrono::steady_clock::duration spent{}, longest{};
    for (std::string text; std::getline(file, text);) {
        ++line;
        std::istringstream read(text.substr(std::min<std::size_t>(2, text.size())));
        if (text.starts_with("F ")) floor = Held(read);
        if (!text.starts_with("D ")) continue;
        std::string language, colon, digests[4];
        int type = 0, legend = 0, zoom = 0, x8 = 0, y8 = 0, armed = 0, warn = 0, under = 0, top = 0, name = 0, x = 0, y = 0, tagCount = 0;
        bool follow = false, setting = false, touch = false;
        Look look;
        View want;
        read >> type >> language >> legend >> zoom >> follow >> x8 >> y8 >> look.here >> look.garbled >> look.arrow >> look.arrowOff >> setting >> touch >> armed >> warn >> colon
            >> under >> top >> name >> want.originX >> want.originY >> x >> y >> tagCount;
        look.cell = std::array{5, 8, 12}[zoom];
        if (!follow) look.centre = Point{x8 / 8., y8 / 8.};
        std::vector<Tag> wantTags;
        for (int i = 0; i < tagCount; ++i) { Tag tag; read >> tag.box.x >> tag.box.y >> tag.box.w >> tag.box.h; tag.room = Cell(read); read >> tag.stamp; wantTags.push_back(tag); }
        for (auto& digest : digests) read >> digest;
        Dots dots;
        const auto began = std::chrono::steady_clock::now();
        const auto drawn = Draw(dots, floor, {0, top, Width, name - top - 1}, look, Pictures);
        const auto took = std::chrono::steady_clock::now() - began;
        spent += took;
        longest = std::max(longest, took);
        ++pictures;
        if (floor.cells.empty()) { if (drawn.view) ++wrong; continue; }
        const int density = language == "ja" || language == "ko" || language.starts_with("zh") ? 2 : 1;
        std::uint64_t digest = 0;
        std::from_chars(digests[2].data(), digests[2].data() + digests[2].size(), digest, 16);
        bool same = drawn.view && drawn.view->originX == want.originX && drawn.view->originY == want.originY && std::abs(drawn.view->centre.x * 1000. - x) <= 1. &&
            std::abs(drawn.view->centre.y * 1000. - y) <= 1. && drawn.tags.size() == wantTags.size();
        for (std::size_t i = 0; same && i < wantTags.size(); ++i) {
            const auto &a = drawn.tags[i], &b = wantTags[i];
            same = a.box.x == b.box.x && a.box.y == b.box.y && a.box.w == b.box.w && a.box.h == b.box.h && a.room == b.room && a.stamp == b.stamp;
        }
        tags += tagCount;
        if (same && Digest(dots, top, name - 1, density) == digest) continue;
        if (++wrong > 3) continue;
        std::cerr << "Line " << line << ", picture " << pictures << (same ? "" : " (view or tags)") << ": " << text.substr(0, 200) << '\n';
        Show(dots, top, name - 1);
    }
    const auto micro = [](auto time) { return std::chrono::duration_cast<std::chrono::microseconds>(time).count(); };
    std::cout << pictures << " pictures of the phone's map with " << tags << " stamps, " << wrong << " differ; " << (pictures ? micro(spent) / pictures : 0) << " us each, "
        << micro(longest) << " at most\n";
    return pictures > 500 && wrong == 0 ? 0 : 1;
}
