#include "FrontRoomsFloorStation.hpp"

#include <iostream>

namespace {

using namespace frontrooms::migration;

int failures = 0;
void expect(bool valid, const char* note) {
    if (!valid) {
        std::cerr << "FAIL: " << note << '\n';
        ++failures;
    }
}

RoomModuleData StationAsset(bool desk) {
    RoomModuleData module;
    module.width = 3;
    module.depth = desk ? 3 : 2;
    module.theme = desk ? ZoneTheme::Office : ZoneTheme::Level0;
    module.height = ZoneHeight::Standard;
    module.columns = ModuleColumns::None;
    module.fill = ModuleFill::None;
    module.weight = 0;
    module.allowRotate = false;
    module.Normalize();
    module.south[2] = ModuleEdge::Arch;
    if (desk) module.east[1] = ModuleEdge::Arch;
    else module.west[1] = ModuleEdge::Arch;
    module.edgeRecords = {{desk ? ModuleSide::South : ModuleSide::West, desk ? 2 : 1, 1.7f},
                          {desk ? ModuleSide::East : ModuleSide::South, desk ? 1 : 2, 1.2f}};
    module.markers = {{ModuleMarkerKind::KeySpot, 7.13f, 5.852f, 1.4215f, 180, {}, "Kit_KeySwitchPlate"},
                      {ModuleMarkerKind::StationBeacon, 8.316f, 4.8f, 2.461f, 270, {}, {}},
                      {ModuleMarkerKind::Placard, 5, 5.92f, 1.56f, 180, {}, {}},
                      {ModuleMarkerKind::StationArch, desk ? 7.8f : 0.0f, desk ? 0.0f : 4.8f, 0, 0, {}, {}}};
    module.lamps = desk ? std::vector<ModuleLamp>{
        ModuleLamp::Dim, ModuleLamp::Steady, ModuleLamp::Steady, ModuleLamp::Dim, ModuleLamp::Dim,
        ModuleLamp::Dim, ModuleLamp::Dim, ModuleLamp::Dim, ModuleLamp::Off,
    } : std::vector<ModuleLamp>{
        ModuleLamp::Steady, ModuleLamp::Dim, ModuleLamp::Dim, ModuleLamp::Steady, ModuleLamp::Dim, ModuleLamp::Off,
    };
    return module;
}

void check_layout() {
    const auto waiting = MakeFloorStationTemplate(StationAsset(false));
    const auto desk = MakeFloorStationTemplate(StationAsset(true));
    expect(waiting && desk, "both authored floor-station shapes are valid");
    if (!waiting || !desk) return;

    MapGenerator floor2(-1444133316);
    const CellRect incoming{149, 74, 1, 2};
    const GridCoord door{149, 73};
    const auto exit = ChooseStairExit(floor2, incoming, door);
    expect(exit.has_value(), "the floor-station branch begins with the floor's EXIT");
    if (!exit) return;
    const auto result = PlanFloorStation(floor2, &*waiting, &*desk, incoming, door, *exit);
    expect(result.plan && result.report.candidates == 456 && result.report.passed == 24 && result.report.tries == 1,
           "matches compiled Unity's production Floor 2 candidate order with an empty random library");
    if (!result.plan) return;
    const auto& fit = *result.plan;
    expect(fit.theme == ZoneTheme::Level0 && fit.layout.station.Contains(157, 70)
               && fit.layout.e1Out == GridCoord{156, 71} && fit.layout.e2Out == GridCoord{159, 69}
               && fit.hash == UINT64_C(0x49eceb1ba970da21),
           "floor two's authored Waiting footprint and exact overlay");
    expect(fit.walkCells == 20 && fit.exitCells == 22 && fit.bands && fit.bands->route == 21
               && fit.bands->fork == door && fit.bands->calmCells == 23
               && fit.bands->pressureCells == 48 && fit.bands->approachCells == 25,
           "the station retains the EXIT route and derives Unity's band cells and fork");
    const StairFloorReservation reservation{incoming, door, exit->stair};
    expect(fit.BandLampAt(floor2.Seed(), door, reservation) == ModuleLamp::Steady
               && fit.BandLampAt(floor2.Seed(), {157, 70}, reservation) == ModuleLamp::Auto
               && fit.BandLampAt(floor2.Seed(), {149, 74}, reservation) == ModuleLamp::Auto,
           "band lamps light the fork and preserve station and stair lighting");
    auto glass = *exit;
    glass.throughGlass = true;
    expect(PlanFloorStation(floor2, &*waiting, &*desk, incoming, door, glass).report.miss == FloorStationMiss::NoExit,
           "the station does not lock an EXIT that requires glass");
    expect(PlanFloorStation(floor2, nullptr, nullptr, incoming, door, *exit).report.miss == FloorStationMiss::NoModule,
           "a floor may have no authored station templates");

    MapGenerator office(-2019486121);
    const auto officeExit = ChooseStairExit(office, {213, 18, 1, 2}, {213, 17}, 3);
    expect(officeExit.has_value(), "the tier-three comparison starts with a valid EXIT");
    if (!officeExit) return;
    const auto deskFit = PlanFloorStation(office, &*waiting, &*desk, {213, 18, 1, 2}, {213, 17}, *officeExit, 3);
    expect(deskFit.plan && deskFit.plan->theme == ZoneTheme::Office
               && deskFit.plan->layout.e1In == GridCoord{205, 16} && deskFit.plan->hash == UINT64_C(0x259e2cee05ce7eca),
           "matches compiled Unity's Desk template orientation and carved topology");
}

}  // namespace

int main() {
    check_layout();
    if (failures) return 1;
    std::cout << "FrontRooms floor station: all checks passed\n";
    return 0;
}
