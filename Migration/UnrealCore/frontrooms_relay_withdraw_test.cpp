#include "FrontRoomsRelayWithdraw.hpp"

#include <cassert>
#include <cstdio>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

namespace {

Point Centre(GridCoord cell)
{
    return {3.f * cell.x, 0.f, 3.f * cell.y};
}

struct Fixture {
    std::vector<WithdrawDoor> shut;
    bool legal = true;
    PlacementQueries map;

    Fixture() {
        map.built = [](GridCoord c) { return c.x >= -8 && c.x <= 16 && c.y >= -6 && c.y <= 6; };
        map.sanctuary = [](GridCoord) { return false; };
        map.center = Centre;
        map.passage = [this](GridCoord from, GridCoord to) {
            if (from.y != 0 || to.y != 0 || from.x < 0 || to.x < 0 || from.x > 8 || to.x > 8)
                return AcousticPassage{};
            const auto closed = [&](const WithdrawDoor& edge) {
                return (from == edge.from && to == edge.to) || (to == edge.from && from == edge.to);
            };
            if (std::any_of(shut.begin(), shut.end(), closed)) return AcousticPassage{EdgeKind::Door, ShutOpening};
            return AcousticPassage{EdgeKind::Open, 0.f};
        };
    }

    std::optional<WithdrawRoute> Plan(std::optional<Entry> arrived = std::nullopt, bool usedOpen = false,
        WithdrawSelection selection = WithdrawSelection::Exit, bool unseen = false, Point player = {-30.f, 0.f, 0.f}) {
        const WithdrawQueries query{map,
            [&](GridCoord, GridCoord) { return legal; }, [](GridCoord) { return false; },
            [](GridCoord) { return false; }, [=](Point) { return unseen; }};
        PathField field(PlayerFieldCap);
        placement_detail::BuildField(field, map, {-8, 0});
        return PlanWithdraw(query, field, {0, 0}, Centre({0, 0}), player, arrived, usedOpen, selection);
    }
};

}

int main()
{
    Fixture f;
    const Entry previous{{4, 0}, Centre({4, 0})};
    f.map.entries = {{ {1, 0}, Centre({1, 0}) }, { {8, 0}, Centre({8, 0}) }};

    const auto prev = f.Plan(previous);
    assert(prev && prev->cells.back() == previous.cell && !prev->open);
    const auto far = f.Plan();
    assert(far && far->cells.back().x == 8 && !far->open);

    f.shut = {{{1, 0}, {2, 0}}};
    const auto easy = f.Plan(previous);
    assert(easy && easy->cells.back().x == 1 && !easy->open);
    f.map.entries.erase(f.map.entries.begin());
    const auto one = f.Plan(previous);
    assert(one && one->cells.back() == previous.cell && one->open &&
        one->open->from.x == 1 && one->open->to.x == 2 && one->reason == AwayReason::ExitReached);
    assert(!f.Plan(previous, true));
    f.legal = false;
    assert(!f.Plan(previous));
    f.legal = true;

    f.shut.push_back({{2, 0}, {3, 0}});
    assert(!f.Plan(previous));
    f.shut.clear();

    const auto repick = f.Plan(previous, true, WithdrawSelection::Seen, true);
    assert(repick && repick->cells.size() == 2 && !repick->open);
    const auto terminal = f.Plan({}, true, WithdrawSelection::Terminal, true);
    assert(terminal && terminal->cells.back().x == 8 && terminal->reason == AwayReason::Timeout && !terminal->open);

    f.map.entries.clear();
    f.map.built = [](GridCoord c) { return c.x >= -8 && c.x <= 8 && c.y >= -6 && c.y <= 6; };
    const auto edge = f.Plan();
    assert(edge && edge->cells.back().x == 8 && edge->reason == AwayReason::BuildEdge && !edge->open);
    f.map.entries = {{ {8, 0}, Centre({8, 0}) }};
    const auto unsafeEntry = f.Plan({}, false, WithdrawSelection::Exit, false, {-2.f, 0.f, 0.f});
    assert(unsafeEntry && unsafeEntry->reason == AwayReason::BuildEdge);

    std::puts("Relay Withdraw: previous/farthest/open-first, legal single edge, spent and locked denial, seen/terminal/build-edge fits.");
}
