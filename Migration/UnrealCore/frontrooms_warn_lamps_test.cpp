#include "FrontRoomsWarnLamps.hpp"
#include "FrontRoomsWarningLampHold.hpp"

#include <fstream>
#include <iostream>
#include <string_view>
#include <unordered_map>

using namespace frontrooms::migration;
using namespace frontrooms::migration::lamps;
using Point = relay::Point;

namespace {

constexpr float Dt = 1.f / 60.f;
constexpr GridCoord Steps[]{{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

struct Checks {
    int row = -1, frame = -1, count = 0, failures = 0;
    float maxFloatDelta = 0.f;

    template<class A, class B> void Equal(std::string_view key, A a, B b) {
        ++count;
        if (a != b && failures++ < 24) std::cerr << row << ' ' << frame << ' ' << key << ": " << a << " != " << b << '\n';
    }

    void Near(std::string_view key, float a, float b, float tolerance = 1e-6f) {
        ++count;
        if (a == b) return;
        const float delta = std::abs(a - b);
        maxFloatDelta = std::max(maxFloatDelta, delta);
        if (!(delta <= tolerance) && failures++ < 24) std::cerr << row << ' ' << frame << ' ' << key << ": " << a << " != " << b << '\n';
    }

    void Cell(std::string_view key, GridCoord a, GridCoord b) {
        Equal(key, a.x, b.x);
        Equal(key, a.y, b.y);
    }

    void Cells(std::string_view key, const std::vector<GridCoord>& a, const std::vector<GridCoord>& b) {
        Equal(key, a.size(), b.size());
        for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) Cell(key, a[i], b[i]);
    }
};

template<class T> T Read(std::istream& stream) {
    T result{};
    stream.read(reinterpret_cast<char*>(&result), sizeof(result));
    return result;
}
GridCoord Cell(std::istream& in) { return {Read<std::int32_t>(in), Read<std::int32_t>(in)}; }
Point Vector(std::istream& in) { return {Read<float>(in), Read<float>(in), Read<float>(in)}; }
bool Bool(std::istream& in) { return Read<std::uint8_t>(in) != 0; }

std::vector<GridCoord> ReadCells(std::istream& in) {
    const int n = Read<std::int32_t>(in);
    if (n < 0 || n > 128) { in.setstate(std::ios::failbit); return {}; }
    std::vector<GridCoord> cells;
    for (int i = 0; i < n; ++i) cells.push_back(Cell(in));
    return cells;
}

std::uint64_t Key(GridCoord c) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.x)) << 32) | static_cast<std::uint32_t>(c.y);
}

void Boundary(Checks& test) {
    test.Near("origin jitter", WarnLamps::CellJitter({0, 0}), 0.f);
    test.Equal("signed jitter stays in the permitted budget", WarnLamps::CellJitter({-1502, 430}) < .08f, true);
    const auto built = [](GridCoord c) { return c.y == 0 && c.x >= 0 && c.x <= 3; };
    const auto zone = [](GridCoord) { return GridCoord{}; };
    const auto room = [](GridCoord) { return std::optional<CellRect>{}; };
    const auto center = [](GridCoord c) { return Point{static_cast<float>(c.x) * 3.f, 0.f, 0.f}; };
    const auto mode = [](GridCoord) { return std::optional{ModuleLamp::Steady}; };
    const auto edge = [](GridCoord, GridCoord) { return EdgeKind::Open; };
    WarningLampMap map{built, edge, zone, room, center, mode, {}, {}, {}, {}};
    WarnLamps warning(2554);
    for (int frame = 0; frame < 120; ++frame) warning.Tick(Dt, 1, true, false, {0, 0}, {0, 0}, map);
    test.Equal("locked warning starts no bursts", warning.BurstCount(), 0);
    const auto& allowed = warning.Tick(Dt, 1, false, false, {0, 0}, {0, 0}, map);
    test.Equal("unlocked scheduled warning emits", allowed.burst.has_value(), true);
    test.Equal("Relay proximity excludes player room", allowed.burst && allowed.burst->lampCount == 1, true);
    warning.Reset(map);
    warning.AdvanceOverrides(.7f);
    test.Equal("reset removes the room hold", warning.AmbientHeld().size(), 0u);
    test.Equal("reset clears timing/envelope state", warning.Bursting(), false);
    test.Near("release restores baseline", warning.Multiplier({3, 0}), 1.f);
}

bool Replay(const char* path, Checks& test) {
    std::ifstream in(path, std::ios::binary);
    if (Read<std::uint32_t>(in) != 0x46525731u) return false;
    const auto seed = Read<std::int32_t>(in);
    const auto radius = Read<float>(in);
    struct MapCell {
        Point center;
        GridCoord zone;
        std::optional<ModuleLamp> mode;
        std::optional<CellRect> room;
        std::array<EdgeKind, 4> edge;
    };
    std::unordered_map<std::uint64_t, MapCell> cells;
    const int count = Read<std::int32_t>(in);
    if (count <= 0 || count > 6000) return false;
    for (int i = 0; i < count; ++i) {
        const auto grid = Cell(in);
        auto& c = cells[Key(grid)];
        c.center = Vector(in);
        c.zone = Cell(in);
        const int mode = Read<std::int32_t>(in);
        if (mode >= 0) c.mode = static_cast<ModuleLamp>(mode);
        const CellRect room{Read<int>(in), Read<int>(in), Read<int>(in), Read<int>(in)};
        if (room.w > 0 && room.h > 0) c.room = room;
        for (auto& edge : c.edge) edge = static_cast<EdgeKind>(Read<std::int32_t>(in));
    }
    const int rows = Read<std::int32_t>(in), frames = Read<std::int32_t>(in);
    if (rows != 4 || frames != 1200) return false;

    std::unordered_map<std::uint64_t, float> heldWeights;
    WarningLampMap map;
    map.built = [&](GridCoord c) { return cells.contains(Key(c)); };
    map.edge = [&](GridCoord a, GridCoord b) {
        const auto& edges = cells.at(Key(a)).edge;
        for (std::size_t i = 0; i < std::size(Steps); ++i) {
            const auto d = Steps[i];
            if (GridCoord{a.x + d.x, a.y + d.y} == b) return edges[i];
        }
        return EdgeKind::Wall;
    };
    map.zone = [&](GridCoord c) { return cells.at(Key(c)).zone; };
    map.room = [&](GridCoord c) -> std::optional<CellRect> {
        const auto it = cells.find(Key(c));
        return it != cells.end() ? it->second.room : std::nullopt;
    };
    map.center = [&](GridCoord c) -> Point {
        const auto it = cells.find(Key(c));
        return it != cells.end() ? it->second.center : Point{};
    };
    map.lamp = [&](GridCoord c) { return cells.at(Key(c)).mode; };
    map.holdWeight = [&](GridCoord c) { const auto it = heldWeights.find(Key(c)); return it != heldWeights.end() ? it->second : 0.f; };

    int bursts = 0, audioOnly = 0, normalDips = 0, reducedDips = 0, samples = 0;
    for (test.row = 0; test.row < rows; ++test.row) {
        WarnLamps warning(seed);
        for (test.frame = 0; test.frame < frames; ++test.frame) {
            const int stage = Read<std::int32_t>(in);
            const bool locked = Bool(in), reduced = Bool(in);
            const auto player = Cell(in), relayCell = Cell(in);
            const int weightCount = Read<std::int32_t>(in);
            if (weightCount < 0 || weightCount > 128) return false;
            heldWeights.clear();
            for (int i = 0; i < weightCount; ++i) {
                const auto c = Cell(in);
                heldWeights[Key(c)] = Read<float>(in);
            }
            const bool sourceBurst = Bool(in);
            Point burstCenter{};
            int burstLamps = 0;
            if (sourceBurst) {
                burstCenter = Vector(in);
                burstLamps = Read<std::int32_t>(in);
            }
            const bool bursting = Bool(in);
            const int burstCount = Read<std::int32_t>(in);
            const auto room = ReadCells(in), live = ReadCells(in), ambient = ReadCells(in), flickering = ReadCells(in);
            const int dueCount = Read<std::int32_t>(in);
            if (!in || dueCount < 0 || dueCount > 128) return false;
            std::vector<WarningDip> due;
            for (int i = 0; i < dueCount; ++i)
                due.push_back({Cell(in), 0.f, Read<float>(in), Read<float>(in), Read<float>(in), Read<float>(in), Read<float>(in)});
            const auto overrideCount = Read<std::int32_t>(in);
            const auto applied = Read<std::int32_t>(in);
            if (overrideCount < 0 || applied < 0 || applied > 128) return false;

            const auto& events = warning.Tick(Dt, stage, locked, reduced, player, relayCell, map, radius);
            test.Equal("burst event", events.burst.has_value(), sourceBurst);
            if (events.burst && sourceBurst) {
                ++bursts;
                audioOnly += burstLamps == 0;
                test.Equal("burst lamp count", events.burst->lampCount, burstLamps);
                test.Near("audio center X", events.burst->center.x, burstCenter.x, .005f);
                test.Near("audio center Y", events.burst->center.y, burstCenter.y, .005f);
                test.Near("audio center Z", events.burst->center.z, burstCenter.z, .005f);
            }
            test.Equal("bursting", warning.Bursting(), bursting);
            test.Equal("burst count", static_cast<int>(warning.BurstCount()), burstCount);
            test.Cells("room", warning.Room(), room);
            test.Cells("live", warning.Live(), live);
            test.Cells("ambient held cells", warning.AmbientHeld(), ambient);
            test.Equal("flicker held cells", warning.FlickerHolds(), flickering.size());
            test.Equal("due count", events.due.size(), due.size());
            for (std::size_t i = 0; i < std::min(events.due.size(), due.size()); ++i) {
                const auto& a = events.due[i];
                const auto& b = due[i];
                test.Cell("due cell", a.cell, b.cell);
                test.Near("dip multiplier", a.multiplier, b.multiplier);
                test.Near("dip attack", a.attack, b.attack);
                test.Near("dip hold", a.hold, b.hold);
                test.Near("dip release", a.release, b.release);
                test.Near("dip tail", a.tail, b.tail);
                if (a.attack >= .5f) ++reducedDips; else ++normalDips;
            }
            warning.AdvanceOverrides(Dt);
            test.Equal("active overrides", warning.OverrideCount(), static_cast<std::size_t>(overrideCount));
            for (int i = 0; i < applied; ++i) {
                const auto c = Cell(in);
                test.Near("applied multiplier", warning.Multiplier(c), Read<float>(in), 1e-6f);
                ++samples;
            }
            if (!in) return false;
        }
    }
    std::cout << rows * frames << " Unity frames across " << count << " cells, " << bursts << " bursts (" << audioOnly
              << " audio only), " << normalDips << " normal dips, " << reducedDips << " reduced dips, " << samples
              << " rendered multiplier samples\n";
    return in.peek() == EOF && bursts && audioOnly && normalDips && reducedDips && samples;
}

bool ReplayHolds(const char* path, Checks& test) {
    std::ifstream in(path, std::ios::binary);
    if (Read<std::uint32_t>(in) != 0x46524831u) return false;
    const int rows = Read<std::int32_t>(in), frames = Read<std::int32_t>(in);
    if (rows != 4 || frames != 600) return false;
    int activeFrames = 0, releaseFrames = 0, hiddenDips = 0;
    for (test.row = 0; test.row < rows; ++test.row) {
        const bool reduced = Bool(in);
        State lamp;
        lamp.mode = static_cast<ModuleLamp>(Read<std::int32_t>(in));
        const auto look = static_cast<ModuleLamp>(Read<std::int32_t>(in));
        lamp.phase = Read<float>(in);
        lamp.rng = Read<std::uint32_t>(in);
        lamp.level = Read<float>(in);
        lamp.nextEvent = .75f;
        WarningLampHold hold;
        for (test.frame = 0; test.frame < frames; ++test.frame) {
            const auto action = Read<std::int32_t>(in);
            const auto sourceFrom = Read<float>(in), wait = Read<float>(in), seconds = Read<float>(in);
            const bool sourceActive = Bool(in);
            const auto sourceWeight = Read<float>(in), sourceFade = Read<float>(in);
            const bool sourceReleasing = Bool(in);
            const auto sourceDelay = Read<float>(in), sourceLevel = Read<float>(in);
            const auto sourceRng = Read<std::uint32_t>(in);
            const auto sourceGain = Read<float>(in);
            if (!in) return false;

            if (action == 1) {
                test.Near("hold begins from actual base", lamp.level, sourceFrom, 1e-5f);
                hold.Start(look, seconds, reduced, lamp.level);
            }
            if (action == 2) hold.Release(wait, seconds);
            hold.Advance(Dt, &lamp);
            const float value = AdvanceWithWarningHold(lamp, Dt, reduced, &hold);
            test.Equal("hold active", hold.active, sourceActive);
            if (sourceActive && hold.active) {
                ++activeFrames;
                releaseFrames += hold.releasing;
                hiddenDips += hold.weight >= 1.f && lamp.gain < .9f;
                test.Near("hold weight", hold.weight, sourceWeight);
                test.Near("hold from-fade", hold.source, sourceFade);
                test.Equal("hold releasing", hold.releasing, sourceReleasing);
                test.Near("hold release delay", hold.delay, sourceDelay);
            }
            test.Near("original held lamp level", value, sourceLevel, 1e-5f);
            test.Equal("uninterrupted ambient RNG", lamp.rng, sourceRng);
            test.Near("uninterrupted ambient gain", lamp.gain, sourceGain, 1e-5f);
        }
    }
    std::cout << rows * frames << " Unity held fixture frames, " << activeFrames << " with hold, "
              << releaseFrames << " during release, " << hiddenDips << " with masked ambient dips\n";
    return in.peek() == EOF && activeFrames && releaseFrames && hiddenDips;
}

} // namespace

int main(int argc, char** argv) {
    Checks test;
    Boundary(test);
    if (argc > 3 || (argc >= 2 && !Replay(argv[1], test)) || (argc == 3 && !ReplayHolds(argv[2], test))) {
        std::cerr << "Incomplete Unity lighting fixture or warning scenario coverage.\n";
        return 2;
    }
    std::cout << test.count << " comparisons, max float delta " << test.maxFloatDelta
              << ", " << test.failures << " mismatches\n";
    return test.failures == 0 ? 0 : 1;
}
