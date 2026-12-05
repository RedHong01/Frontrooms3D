#include "FrontRoomsVestibuleSeed.hpp"
#include <iostream>

using namespace frontrooms::migration;
using namespace frontrooms::migration::vestibule_seed_detail;

namespace {
struct NorthCorridor {
    int height;
    EdgeKind first = EdgeKind::Door;
    EdgeKind Edge(GridCoord a, GridCoord b) const {
        if (a.x != 0 || b.x != 0 || a.y < 0 || b.y < 0 || a.y > height || b.y > height) return EdgeKind::Wall;
        return std::min(a.y, b.y) == 0 ? first : EdgeKind::Open;
    }
};
}

int main() {
    int count = 0, failures = 0;
    const auto check = [&](bool test, const char* text) {
        ++count;
        if (test) return;
        ++failures;
        std::cerr << text << '\n';
    };

    constexpr std::int32_t Run = 2554, Floor = 4;
    int reads = 0;
    auto choose = [&](int matchingWest, int matchingStandard) {
        reads = 0;
        return Choose(Run, Floor, [&](std::int32_t seed, bool acceptNonstandard) -> Candidate {
            const int k = reads++;
            check(seed == StairFloorSeed(Run, Floor, k), "Preserve Unity hashed seed order.");
            if (k == matchingWest) return {true, true, true};
            if (k == matchingStandard || (matchingStandard >= 0 && k == matchingStandard + 2)) return {true, true, false};
            if (k == 1 || k == 8) return {false, acceptNonstandard, false};
            return {};
        });
    };

    const auto best = choose(11, 4);
    check(reads == 12 && best.tries == 12 && best.seed == StairFloorSeed(Run, Floor, 11) && best.placardWest,
        "The first fully suitable candidate wins over all earlier fallbacks.");
    const auto standard = choose(-1, 4);
    check(reads == MaxSeedTries && standard.tries == 5 && standard.standard && standard.leadsOn && !standard.placardWest,
        "Keep the earliest Standard leads-on fallback after searching all 256.");
    const auto leads = choose(-1, -1);
    check(reads == MaxSeedTries && leads.tries == 2 && !leads.standard && leads.leadsOn && !leads.placardWest,
        "Keep the earliest any-height leads-on fallback.");
    const auto noPass = Choose(Run, Floor, [](std::int32_t, bool) { return Candidate{}; });
    check(noPass.seed == StairFloorSeed(Run, Floor, 0) && noPass.tries == MaxSeedTries && !noPass.leadsOn,
        "When all 256 candidates fail, use attempt zero without claiming success.");

    NorthCorridor longEnough{149}, tooShort{148}, blocked{250, EdgeKind::Window};
    check(LeadsPastNorthDoor(longEnough, {0, 0}, {0, -1}), "The 150th seen cell completes the north-side walk.");
    check(!LeadsPastNorthDoor(tooShort, {0, 0}, {0, -1}), "A shorter pocket does not lead into the maze.");
    check(!LeadsPastNorthDoor(blocked, {0, 0}, {0, -1}), "A north window cannot count as onward.");

    const auto generated = PlanVestibuleFloorSeed(MapSettings{}, {}, Run, Floor, {15, -7}, 2);
    check(generated.tries > 0 && generated.tries <= MaxSeedTries, "The real map generator produces a bounded plan.");
    if (generated.leadsOn)
        check(generated.seed == StairFloorSeed(Run, Floor, generated.tries - 1), "Generated plan preserves accepted attempt.");
    std::cout << count << " vestibule seed checks, " << failures << " differences." << '\n';
    std::cout << "Seed " << generated.seed << ", try " << generated.tries << ", standard " << generated.standard
              << ", leads " << generated.leadsOn << ", west " << generated.placardWest << '\n';
    return failures ? 1 : 0;
}
