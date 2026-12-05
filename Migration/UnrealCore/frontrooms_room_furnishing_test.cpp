#include "FrontRoomsRoomFurnishing.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

void Check(bool condition, const char* what) {
    if (!condition) throw std::runtime_error(what);
}

void Near(float actual, float expected, const char* what) {
    Check(std::abs(actual - expected) <= 1.e-5f, what);
}

void MatchPile(CellRect room, std::span<const RoomFurnishingRect> columns, std::span<const RoomFurnishingRect> clear,
              RoomPileSite expected) {
    const auto pile = PlaceRoomPile(room, columns, clear);
    Check(pile.has_value(), "Unity's reference pile fit");
    Near(pile->x, expected.x, "Unity pile centre X");
    Near(pile->z, expected.z, "Unity pile centre Z");
    Near(pile->radius, expected.radius, "Unity pile radius");
}

void SourcePileSites() {
    // Reference values from the original Unity PileSpot and BandPileChance,
    // executed offline with only their data and small vector libraries.
    MatchPile({1, 1, 4, 4}, {}, {}, {9.f, 9.f, 2.6399999f});
    const RoomFurnishingRect column[] = {{5.55f, 5.55f, 6.45f, 6.45f}};
    MatchPile({0, 0, 5, 4}, column, {}, {9.f, 9.f, 2.3200002f});
    const RoomFurnishingRect entry[] = {{10.5f, 8.f, 11.5f, 11.f}};
    MatchPile({1, 1, 4, 4}, {}, entry, {9.f, 9.f, 1.5f});
    const RoomFurnishingRect blocked[] = {{8.f, 8.f, 10.f, 10.f}};
    Check(!PlaceRoomPile({1, 1, 4, 4}, {}, blocked), "Unity rejects a blocked centre");
    MatchPile({0, 0, 3, 2}, {}, {}, {4.5f, 3.f, 1.3199999f});

    constexpr GridCoord origin{-48, 32};
    constexpr CellRect room{1, 1, 4, 4};
    FloorBands bands;
    bands.front = {100, -100};
    Near(BandedRoomPileChance(nullptr, origin, room, .35f), .35f, "unbanded room");
    Near(BandedRoomPileChance(&bands, origin, room, .35f), .35f, "unmarked room");
    bands.cells[{-45, 35}] = FloorBand::Pressure;
    Near(BandedRoomPileChance(&bands, origin, room, .35f), .6f, "pressure at the centre");
    bands.cells[{-47, 33}] = FloorBand::Calm;
    Near(BandedRoomPileChance(&bands, origin, room, .35f), 0.f, "any calm cell suppresses a pile");
    bands.cells.clear();
    bands.front = {-49, 31};
    Near(BandedRoomPileChance(&bands, origin, room, .35f), 0.f, "approach includes the outer edge");
}

ChunkSnapshot EmptyRoom() {
    ChunkSnapshot chunk;
    chunk.coord = {-8, 0};
    chunk.rooms.push_back({1, 1, 4, 4});
    chunk.east.fill(EdgeKind::Wall);
    chunk.north.fill(EdgeKind::Wall);
    chunk.west.fill(EdgeKind::Wall);
    chunk.south.fill(EdgeKind::Wall);
    return chunk;
}

MapSettings StandardSettings() {
    MapSettings settings(20656951);
    settings.lowShare = 0.f;
    settings.standardShare = 1.f;
    settings.tallShare = 0.f;
    settings.officeShare = 0.f;
    return settings;
}

void FurnishingEntry() {
    auto chunk = EmptyRoom();
    chunk.east[LocalIndex(4, 2)] = EdgeKind::Door;
    chunk.north[LocalIndex(2, 4)] = EdgeKind::Window;
    MapGenerator generator(StandardSettings());
    const auto normal = PlanRoomFurnishing(generator, chunk, 0);
    Check(normal.eligible && normal.seed == 2032190952, "runtime uses Unity's signed room seed for a negative chunk");
    Check(normal.kind == RoomFillKind::None && normal.keepClear.size() == 2, "default roll misses, door and window each clear a strip");
    Near(normal.keepClear[0].minX, 15.f - 1.28f, "door swing depth");
    Near(normal.keepClear[1].minZ, 15.f - 1.08f, "window landing depth");
    Near(normal.floor.minX, 3.08f, "wooden room's clear floor begins inside the wall");

    RoomFurnishingInputs forced;
    forced.pileChance = 1.f;
    auto plan = PlanRoomFurnishing(generator, chunk, 0, forced);
    Check(plan.kind == RoomFillKind::Pile && plan.pile, "an eligible hall requests the source pile with a valid site");
    const RoomFurnishingRect desk[] = {{8.f, 8.f, 10.f, 10.f}};
    forced.placedFloorProps = desk;
    Check(PlanRoomFurnishing(generator, chunk, 0, forced).kind == RoomFillKind::None, "the source pile keeps off a placed prop");

    chunk.rooms.push_back({2, 2, 2, 2});
    Check(!PlanRoomFurnishing(generator, chunk, 0).eligible, "an overlapping later room prevents dressing");
    chunk.rooms.pop_back();
    forced.hasPoolCells = true;
    Check(!PlanRoomFurnishing(generator, chunk, 0, forced).eligible, "pool rooms have their own art");
    forced.hasPoolCells = false;
    const StairFloorReservation reservation{{-63, 1, 1, 2}, {-63, 0}, {}, false};
    forced.reservation = &reservation;
    Check(!PlanRoomFurnishing(generator, chunk, 0, forced).eligible, "the incoming stair excludes the room");
    auto office = StandardSettings();
    office.officeShare = 1.f;
    MapGenerator officeGenerator(office);
    Check(PlanRoomFurnishing(officeGenerator, chunk, 0).kind == RoomFillKind::Office, "Uniform Office Auto dispatches to Office");
    RoomFurnishingInputs officeOff;
    officeOff.dressOffices = false;
    Check(PlanRoomFurnishing(officeGenerator, chunk, 0, officeOff).kind == RoomFillKind::None, "office switch suppresses its kit");

    RoomModuleData module;
    module.fill = ModuleFill::Pile;
    module.width = 3;
    module.depth = 2;
    module.innerEast = {ModuleEdge::Arch, ModuleEdge::Open, ModuleEdge::Open, ModuleEdge::Open};
    MapGenerator authored(StandardSettings(), {module});
    chunk = EmptyRoom();
    chunk.rooms = {{0, 0, 3, 2}};
    chunk.roomModules = {{0, 0}};
    const auto modulePlan = PlanRoomFurnishing(authored, chunk, 0);
    Check(modulePlan.keepClear.size() == 1, "authored inner arch carries both sides of its keep-clear band");
    Near(modulePlan.keepClear.front().minX, 1.92f, "module arch's left clearance");
    Near(modulePlan.keepClear.front().maxX, 4.08f, "module arch's right clearance");
    Check(modulePlan.kind == RoomFillKind::None, "the inner arch can veto an explicitly authored pile site");
    MapSettings second(-1444133316);
    second.lowShare = 0.f;
    second.standardShare = 1.f;
    second.tallShare = 0.f;
    second.officeShare = 0.f;
    MapGenerator secondGenerator(second);
    chunk = EmptyRoom();
    chunk.coord = {18, 9};
    chunk.revision = 3;
    chunk.rooms = {{0, 0, 1, 1}, {7, 7, 1, 1}, {1, 1, 4, 4}};
    Check(PlanRoomFurnishing(secondGenerator, chunk, 2).seed == -355295360,
        "runtime uses Unity's signed second-floor revision-3 room seed");
}

}  // namespace

int main() {
    try {
        SourcePileSites();
        FurnishingEntry();
        std::cout << "Unity furnishing dispatch, pile seats, bands and clearance match\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return EXIT_FAILURE;
    }
}
