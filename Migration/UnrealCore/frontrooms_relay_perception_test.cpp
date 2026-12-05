#include "FrontRoomsRelayPerception.hpp"

#include <fstream>
#include <iostream>
#include <string_view>
#include <unordered_map>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

namespace {

constexpr GridCoord Steps[]{{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

struct Checks {
    int row = -1, frame = -1, count = 0, failures = 0;
    float maxFloatDelta = 0.f;

    template<class A, class B>
    void Exact(std::string_view label, A a, B b) {
        ++count;
        if (a != b && failures++ < 32) std::cerr << "row " << row << " frame " << frame << ' ' << label << ": " << a << " != " << b << '\n';
    }

    void Near(std::string_view label, float a, float b) {
        ++count;
        if (a == b) return;
        const float delta = std::abs(a - b);
        maxFloatDelta = std::max(maxFloatDelta, delta);
        if (!(delta <= 1e-5f) && failures++ < 32) std::cerr << "row " << row << " frame " << frame << ' ' << label << ": " << a << " != " << b << '\n';
    }

    void Position(std::string_view label, Point a, Point b) {
        Near(label, a.x, b.x);
        Near(label, a.y, b.y);
        Near(label, a.z, b.z);
    }

    void Cell(std::string_view label, GridCoord a, GridCoord b) {
        Exact(label, a.x, b.x);
        Exact(label, a.y, b.y);
    }
};

template<class T> T Read(std::istream& stream) {
    T result{};
    stream.read(reinterpret_cast<char*>(&result), sizeof(result));
    return result;
}
GridCoord ReadCell(std::istream& input) { return {Read<std::int32_t>(input), Read<std::int32_t>(input)}; }
Point ReadPoint(std::istream& input) { return {Read<float>(input), Read<float>(input), Read<float>(input)}; }

std::uint64_t Index(GridCoord c) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.x)) << 32) | static_cast<std::uint32_t>(c.y);
}

std::uint32_t XorShift(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void Boundary(Checks& test) {
    Perception sense;
    std::uint32_t rng = 31u;
    const auto built = [](GridCoord c) { return c.y == 0 && c.x >= 0 && c.x <= 5; };
    const auto passage = [](GridCoord a, GridCoord b) {
        if ((a.x == 1 && b.x == 2) || (a.x == 2 && b.x == 1)) return AcousticPassage{EdgeKind::Door, 9.f};
        return AcousticPassage{EdgeKind::Open, 0.f};
    };
    const auto center = [](GridCoord c) { return Point{static_cast<float>(c.x) * 3.f + 1.5f, 0.f, 1.5f}; };
    const PerceptionMap map{built, built, passage, center, [&] { return XorShift(rng); }};
    PerceptionFrame frame;
    frame.released = true;
    frame.motion = PursuitMotion::Hunt;
    HearingResult heard;
    heard.result = Hearing::Heard;
    heard.sourceCell = {1, 0};
    heard.otherSideOfOpening = GridCoord{2, 0};
    heard.margin = 4.f;
    const auto source = Point{6.f, 0.f, 1.5f};
    sense.Hear(frame, heard, source, map);
    test.Cell("k0 on door goes to the far side", sense.Link(0.f)->estimate.cell, {2, 0});
    test.Position("k0 keeps actual listen point", *sense.Read().events.listenPoint, source);
    frame.motion = PursuitMotion::Search;
    frame.clock = .2f;
    sense.Hear(frame, heard, source, map);
    test.Exact("repeat upgrades full search while still cooldown limited", sense.Read().events.restartFullSearch, true);
    test.Exact("cooldown repeat does not retarget", sense.Read().retargets, 0);
    frame.motion = PursuitMotion::Chase;
    frame.clock = 2.f;
    heard.sourceCell = {5, 0};
    heard.otherSideOfOpening.reset();
    heard.margin = 9.f;
    sense.Hear(frame, heard, center(heard.sourceCell), map);
    test.Exact("chase hears only into last known", sense.Read().events.investigate.has_value(), false);
    test.Exact("last known came from hearing", sense.Read().lastKnownWasHeard, true);
    sense.NoteHeardDoor({1, 0}, {2, 0}, frame.clock, true, false);
    test.Exact("heard door evidence outside sight", sense.HeardDoorSinceSight().has_value(), true);
    sense.SightReplacesHearing();
    test.Exact("sight clears the heard door", sense.HeardDoorSinceSight().has_value(), false);
    test.Exact("sight clears link", sense.Link(frame.clock).has_value(), false);
    sense.BeginDispatch(true);
    test.Exact("handoff keeps visit's counters", sense.Read().retargets, 1);
    sense.BeginDispatch(false);
    test.Exact("normally dispatched retry resets visit counters", sense.Read().retargets, 0);
    test.Exact("run still keeps its retargets", sense.Read().totalRetargets, 1);
}

bool Replay(const char* path, Checks& test) {
    std::ifstream input(path, std::ios::binary);
    if (Read<std::uint32_t>(input) != 0x46525331u) return false;
    struct CellData { bool allowed; Point center; std::array<AcousticPassage, 4> edges; };
    std::unordered_map<std::uint64_t, CellData> cells;
    const int cellCount = Read<std::int32_t>(input);
    if (cellCount <= 0 || cellCount > 6000) return false;
    for (int i = 0; i < cellCount; ++i) {
        const auto c = ReadCell(input);
        auto& record = cells[Index(c)];
        record.allowed = Read<std::uint8_t>(input) != 0;
        record.center = ReadPoint(input);
        for (auto& edge : record.edges) {
            const auto kind = Read<std::int32_t>(input);
            edge.kind = kind == 1 ? EdgeKind::Open : kind == 2 ? EdgeKind::Door : kind == 3 ? EdgeKind::Window : EdgeKind::Wall;
            edge.cost = Read<float>(input);
        }
    }
    const int rows = Read<std::int32_t>(input), frames = Read<std::int32_t>(input);
    if (rows != 7 || frames != 12) return false;
    std::uint32_t rng = 1u;
    const PerceptionMap map{
        [&](GridCoord c) { return cells.contains(Index(c)); },
        [&](GridCoord c) { const auto it = cells.find(Index(c)); return it != cells.end() && it->second.allowed; },
        [&](GridCoord a, GridCoord b) {
            const auto c = cells.find(Index(a));
            if (c == cells.end()) return AcousticPassage{};
            for (std::size_t side = 0; side < std::size(Steps); ++side) {
                if (GridCoord{a.x + Steps[side].x, a.y + Steps[side].y} == b) return c->second.edges[side];
            }
            return AcousticPassage{};
        },
        [&](GridCoord c) { return cells.at(Index(c)).center; },
        [&] { return XorShift(rng); }
    };
    std::array<int, 10> responses{};
    int queuedAdoptions = 0, nonzeroEstimates = 0, changedLastKnown = 0;
    for (test.row = 0; test.row < rows; ++test.row) {
        Perception sense;
        for (test.frame = 0; test.frame < frames; ++test.frame) {
            const int action = Read<std::int32_t>(input);
            PerceptionFrame frame;
            frame.clock = Read<float>(input);
            frame.motion = static_cast<PursuitMotion>(Read<std::int32_t>(input));
            const int flags = Read<std::int32_t>(input);
            frame.released = (flags & 1) != 0;
            frame.lockingOn = (flags & 2) != 0;
            frame.seesNow = (flags & 4) != 0;
            frame.fading = (flags & 8) != 0;
            frame.cautiousSpent = (flags & 16) != 0;
            frame.routeCell = ReadCell(input);
            rng = Read<std::uint32_t>(input);
            const Point source = ReadPoint(input);
            HearingResult heard;
            heard.result = static_cast<Hearing>(Read<std::int32_t>(input));
            heard.sourceCell = ReadCell(input);
            const bool dual = Read<std::uint8_t>(input) != 0;
            const auto opposite = ReadCell(input);
            if (dual) heard.otherSideOfOpening = opposite;
            heard.route.metres = Read<float>(input);
            heard.range = Read<float>(input);
            heard.margin = Read<float>(input);
            heard.errorCells = Read<std::int32_t>(input);
            const int sourceResponse = Read<std::int32_t>(input);
            const bool active = Read<std::uint8_t>(input) != 0;
            const bool queued = Read<std::uint8_t>(input) != 0;
            const auto estimateCell = ReadCell(input);
            const auto estimatePoint = ReadPoint(input);
            const int error = Read<std::int32_t>(input);
            const float margin = Read<float>(input), current = Read<float>(input), age = Read<float>(input);
            const int repeats = Read<std::int32_t>(input);
            const bool cautious = Read<std::uint8_t>(input) != 0;
            const int links = Read<std::int32_t>(input), retargets = Read<std::int32_t>(input), total = Read<std::int32_t>(input);
            const bool lastKnownHeard = Read<std::uint8_t>(input) != 0;
            const auto lastKnown = ReadPoint(input);
            if (!input || sourceResponse < 0 || sourceResponse >= static_cast<int>(responses.size())) return false;
            if (action == 0) sense.Hear(frame, heard, source, map);
            else if (action == 1) sense.Flush(frame, map);
            else sense.SightReplacesHearing();
            const auto& state = sense.Read();
            const auto link = sense.Link(frame.clock);
            ++responses[sourceResponse];
            queuedAdoptions += action == 1 && state.events.investigate.has_value();
            changedLastKnown += state.events.lastKnown.has_value();
            test.Exact("response", static_cast<int>(state.lastHeard), sourceResponse);
            test.Exact("queued", sense.IsQueued(), queued);
            test.Exact("active", link.has_value(), active);
            test.Exact("links", state.links, links);
            test.Exact("retargets", state.retargets, retargets);
            test.Exact("run retargets", state.totalRetargets, total);
            test.Exact("chase last-known flag", state.lastKnownWasHeard, lastKnownHeard);
            if (state.events.lastKnown) test.Position("last known", *state.events.lastKnown, lastKnown);
            if (!active || !link) continue;
            nonzeroEstimates += link->errorCells > 0;
            test.Cell("estimate cell", link->estimate.cell, estimateCell);
            test.Position("estimate point", link->estimate.point, estimatePoint);
            test.Exact("error cells", link->errorCells, error);
            test.Near("margin", link->margin, margin);
            test.Near("margin now", link->marginNow, current);
            test.Near("age", link->age, age);
            test.Exact("repeats", link->repeats, repeats);
            test.Exact("cautious", link->cautious, cautious);
        }
    }
    std::cout << cellCount << " Unity cells, " << rows * frames << " noise operations, "
              << queuedAdoptions << " queued investigations, " << nonzeroEstimates << " nonzero-error snapshots, "
              << changedLastKnown << " chase reports\nresponse counts:";
    for (const int count : responses) std::cout << ' ' << count;
    std::cout << '\n';
    return input.peek() == EOF && queuedAdoptions && changedLastKnown && nonzeroEstimates;
}

} // namespace

int main(int argc, char** argv) {
    Checks test;
    Boundary(test);
    if (argc > 2 || (argc == 2 && !Replay(argv[1], test))) {
        std::cerr << "Incomplete Unity V4a fixture or response coverage.\n";
        return 2;
    }
    std::cout << test.count << " comparisons, max float delta " << test.maxFloatDelta << ", " << test.failures << " mismatches\n";
    return test.failures == 0 ? 0 : 1;
}
