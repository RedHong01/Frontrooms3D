#include "FrontRoomsFoil.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void CheckBudget() {
    TriggerDeviceBudget budget(2554);
    Check(budget.ChanceAt(0) == 1.f / 3.f && budget.ChanceAt(15) == 1.f / 1.5f, "tier table clamps");
    Check(budget.Roll({-7, 4}) == MapHash::Unit(MapHash::Hash(2554, -7, 4, 0x52554e31)), "shared Run! roll");
    Check(!budget.Take({3, 4}, TriggerDeviceKind::None), "empty holder cannot take the slot");
    Check(budget.Take({3, 4}, TriggerDeviceKind::Run), "run room takes the slot");
    Check(!budget.Take({3, 4}, TriggerDeviceKind::Foil), "foil cannot retake a run room's slot");
    Check(budget.Take({3, 5}, TriggerDeviceKind::Foil), "another zone is independent");
    Check(budget.Devices() == 2 && budget.Count(TriggerDeviceKind::Run) == 1 &&
        budget.Count(TriggerDeviceKind::Foil) == 1, "one ledger for every trigger class");
    Check(FoilAllocator::DeviceId({-1, -2}, {-2, -2}) == "foil:(-2, -2)-(-1, -2)", "device id canonical order");
}

void DumpCases(std::ostream& out) {
    for (const int seed : {20656951, 2554, -1444133316}) {
        for (int mode = 0; mode < 3; ++mode) {
            MapGenerator generator(seed);
            TriggerDeviceBudget budget(seed);
            FoilRules rules;
            rules.force = mode != 0;
            FoilQueries query;
            query.zoneTier = [mode](GridCoord) { return mode == 0 ? 1 : mode == 1 ? 3 : 5; };
            bool laterCalm = false;
            if (mode == 1) {
                query.walled = [](GridCoord p) { return p.x >= -7 && p.x < -3 && p.y >= 4 && p.y <= 10; };
                query.blocked = [](GridCoord p) { return p.x == -9 || (p.x + p.y) % 11 == 0; };
                query.calmTouches = [&laterCalm](GridCoord a, GridCoord b) {
                    return laterCalm || a.y % 13 == 0 || b.y % 13 == 0;
                };
            }
            FoilAllocator foil(generator, budget, rules, query);
            Check(foil.Plan({0, 0}) == nullptr, "no foil decision before the floor is ready");
            if (mode == 1) foil.SetStart({0, 0});
            foil.SetReady(true);

            out << "seed " << seed << " mode " << mode << '\n';
            for (int y = -7; y <= 7; ++y) {
                for (int x = -8; x <= 8; ++x) {
                    const GridCoord zone{x, y};
                    if (mode == 2 && (x + y) % 4 == 0) budget.Take(zone, TriggerDeviceKind::Run);
                    const FoilZonePlan* plan = foil.Plan(zone);
                    if (!plan) continue;
                    out << x << ' ' << y << ' ' << plan->tier << ' ' << int(plan->miss)
                        << ' ' << plan->plain << ' ' << plan->foiled << ' ' << plan->windows.size() << '\n';
                    for (const auto& cell : plan->windows) {
                        out << cell.tall.x << ' ' << cell.tall.y << ' ' << cell.other.x << ' ' << cell.other.y
                            << ' ' << cell.neighbour.x << ' ' << cell.neighbour.y << ' ' << std::bit_cast<std::int64_t>(cell.edge)
                            << ' ' << cell.rank << ' ' << cell.plain << ' ' << cell.excluded << '\n';
                    }
                    Check(foil.Plan(zone) == plan, "floor memoizes every decision");
                    if (const FoilCandidate* edge = plan->Chosen()) {
                        Check(foil.IsFoiled(edge->other, edge->tall), "reversed edge query agrees");
                        Check(foil.IsActiveFoil(edge->other, edge->tall), "plan excludes existing calm cells");
                        Check(foil.FoiledZone(edge->edge) == zone && foil.Touches(zone) && foil.Touches(edge->neighbour),
                            "records both border zones and the owner");
                        if (mode == 1) {
                            laterCalm = true;
                            Check(!foil.IsActiveFoil(edge->tall, edge->other) && foil.IsFoiled(edge->tall, edge->other),
                                "fresh calm cells suppress the device without changing its stored roll");
                            laterCalm = false;
                        }
                    }
                }
            }
            Check(budget.Count(TriggerDeviceKind::Foil) == foil.FoiledCount(), "foil entries equal occupied budget slots");
            out << "totals " << foil.Decided().size() << ' ' << foil.FoiledCount() << ' ' << budget.Devices() << '\n';
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        CheckBudget();
        if (argc > 1 && std::string(argv[1]) == "--dump") {
            DumpCases(std::cout);
            return EXIT_SUCCESS;
        }
        std::ostringstream native;
        DumpCases(native);
        if (argc > 1) {
            std::ifstream oracle(argv[1]);
            Check(oracle.is_open(), "cannot open the Unity foil oracle");
            std::istringstream actual(native.str());
            std::string lineActual, lineUnity;
            int matched = 0;
            while (std::getline(oracle, lineUnity)) {
                if (!lineUnity.empty() && lineUnity.back() == '\r') lineUnity.pop_back();
                if (!std::getline(actual, lineActual) || lineActual != lineUnity) {
                    std::cerr << "Unity foil difference on oracle line " << matched + 1 << ": "
                        << lineActual << " vs " << lineUnity << '\n';
                    return EXIT_FAILURE;
                }
                ++matched;
            }
            Check(!std::getline(actual, lineActual), "Unity foil oracle ended early");
            std::cout << "Unity foil allocation parity matched " << matched << " lines\n";
        } else {
            std::cout << "Native foil budget and connected-zone checks passed\n";
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
