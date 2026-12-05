#include "FrontRoomsRoomMarkerKeepoff.hpp"
#include <array>
#include <iostream>

using namespace frontrooms::migration;
using namespace frontrooms::migration::roomMarkers;

int main() {
    const GridCoord origin{0, 0}, id{0, 0};
    const std::array facts{CellFacts{.cell = id, .ceiling = 2.9f}};
    const int seed = 2554;
    const Choice initial = Plan(SpaceKind::Room, facts, origin, seed, id);
    int failures = 0;
    const auto check = [&](bool result, const char* message) {
        if (result) return;
        std::cerr << message << '\n';
        ++failures;
    };
    const auto next = [&](const Choice& from, std::span<const Disc> discs) {
        return RelocateForPile(SpaceKind::Room, facts, origin, seed, id, from, {}, discs, {});
    };

    check(initial.found && initial.tile == 12 && initial.relax == 0, "Initial marker should be on the middle tile");
    const std::array far{Disc{8.5f, 8.5f, .1f}};
    check(!next(initial, far), "A nonintersecting incoming disc should leave the marker in place");

    const std::array pile{Disc{1.5f, 1.5f, .1f}};
    const auto moved = next(initial, pile);
    check(moved && moved->tile == 7 && moved->relax == 0, "The first pile should move the marker south within the same cell");
    if (!moved) return 1;

    const std::array later{pile[0], Disc{moved->local.x, moved->local.z, .1f}};
    const auto movedAgain = next(*moved, later);
    check(movedAgain && movedAgain->tile == 11 && movedAgain->relax == 0, "The next pile should re-plan against both discs");
    const std::array fresh{later.back()};
    const auto movedWithoutFirst = next(*moved, fresh);
    check(movedWithoutFirst && movedWithoutFirst->tile == 12, "Without the first disc, the middle tile would be usable again");

    const std::array full{Disc{1.5f, 1.5f, 5.f}};
    check(!next(initial, full), "Relaxing the disc with the same selected tile should not move the marker");
    const auto fallback = next(*moved, full);
    check(fallback && fallback->tile == 12 && fallback->relax == 2, "The original fallback supplies a changed tile after earlier move");

    const std::array closeToXEdge{Disc{initial.local.x + .448f, initial.local.z, .1f}};
    check(!next(initial, closeToXEdge), "A long-Z marker clears an incoming pile just beyond its short side");
    Choice alongX = initial;
    alongX.yaw = 180.f;
    check(next(alongX, closeToXEdge).has_value(), "A long-X marker reaches that same incoming pile");

    Choice notPlaced;
    check(!next(notPlaced, pile), "A marker missed at initial build is never added by KeepOff");
    if (!failures) std::cout << "10 furniture pile marker checks passed.\n";
    return failures ? 1 : 0;
}
