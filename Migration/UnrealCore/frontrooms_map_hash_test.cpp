#include "FrontRoomsMapHash.hpp"
#include "FrontRoomsStartGroup.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>

using frontrooms::migration::MapHash;

namespace {

int failures = 0;

void expect(bool condition, const char* label) {
    if (!condition) {
        std::cerr << "FAIL: " << label << '\n';
        ++failures;
    }
}

void expect_u32(std::uint32_t actual, std::uint32_t expected, const char* label) {
    expect(actual == expected, label);
}

using frontrooms::migration::GridCoord;
using frontrooms::migration::MapGenerator;

struct TopologyDigest {
    std::uint64_t value = UINT64_C(14695981039346656037);

    void add(std::uint32_t item) {
        for (int byte = 0; byte < 4; ++byte) {
            value = (value ^ (item & 0xffu)) * UINT64_C(1099511628211);
            item >>= 8;
        }
    }

    void add(GridCoord coord) {
        add(static_cast<std::uint32_t>(coord.x));
        add(static_cast<std::uint32_t>(coord.y));
    }

    template <typename T, std::size_t N>
    void add(const std::array<T, N>& items) {
        for (const auto item : items) add(static_cast<std::uint32_t>(item));
    }
};

std::uint64_t topology_digest(std::int32_t seed, std::int32_t revision) {
    MapGenerator generator(seed);
    TopologyDigest digest;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const auto chunk = generator.Generate({x, y}, revision);
            digest.add(chunk.coord);
            digest.add(static_cast<std::uint32_t>(chunk.revision));
            digest.add(static_cast<std::uint32_t>(chunk.tier));
            digest.add(chunk.ownZone.id);
            digest.add(static_cast<std::uint32_t>(chunk.ownZone.height));
            digest.add(static_cast<std::uint32_t>(chunk.ownZone.theme));
            for (const auto zone : chunk.zone) digest.add(zone);
            digest.add(chunk.height);
            digest.add(chunk.east);
            digest.add(chunk.north);
            digest.add(chunk.west);
            digest.add(chunk.south);
            digest.add(chunk.pillar);
            digest.add(chunk.pillarStyle);
            digest.add(chunk.hasKey);
            digest.add(chunk.keyCell);
            digest.add(chunk.keySiteCell);
            digest.add(static_cast<std::uint32_t>(chunk.rooms.size()));
            for (const auto room : chunk.rooms) {
                digest.add(GridCoord{room.x, room.y});
                digest.add(static_cast<std::uint32_t>(room.w));
                digest.add(static_cast<std::uint32_t>(room.h));
            }
        }
    }
    return digest.value;
}

void check_generator() {
    // Unity 6000.6.3f1, f91d5bb7, Level 0 profile, no module library.
    // FrontRoomsUnrealChunkExporter: radius 1, tier 1, revisions 0 and 3.
    expect(topology_digest(2554, 0) == UINT64_C(0xa1491b76ff0be3f0), "Unity topology seed 2554");
    expect(topology_digest(20388, 0) == UINT64_C(0xfe61d91bd1081171), "Unity topology seed 20388");
    expect(topology_digest(20261001, 0) == UINT64_C(0xb66b89ed1fab2426), "Unity topology seed 20261001");
    expect(topology_digest(2554, 3) == UINT64_C(0x54e2668db2913221), "Unity topology seed 2554 revision 3");

    expect(MapGenerator::ChunkOf({-1, -9}) == GridCoord{-1, -2}, "floor division for negative cells");
    MapGenerator generator(2554);
    const auto ownZone = generator.Zone({-1, -1});
    expect(std::abs(ownZone.siteX - -5.9224467f) < 1e-5f && std::abs(ownZone.siteZ - -13.9079933f) < 1e-5f,
           "Unity zone site at a negative coordinate");

    const auto west = generator.Generate({-1, 0}, 3);
    const auto east = generator.Generate({0, 0});
    const auto south = generator.Generate({0, -1}, 3);
    for (int i = 0; i < frontrooms::migration::MapConstants::ChunkCells; ++i) {
        expect(east.west[i] == west.east[frontrooms::migration::LocalIndex(7, i)], "east/west seam across revisions");
        expect(east.south[i] == south.north[frontrooms::migration::LocalIndex(i, 7)], "north/south seam across revisions");
    }
}

void check_authored_modules() {
    using namespace frontrooms::migration;

    // Authored Low_Storage_2x3 data from the f91d5bb7 Level 0 module library.
    RoomModuleData storage;
    storage.name = "Low_Storage_2x3";
    storage.width = 2;
    storage.depth = 3;
    storage.height = ZoneHeight::Low;
    storage.columns = ModuleColumns::None;
    storage.fill = ModuleFill::None;
    storage.backOfHouse = true;
    storage.south = {ModuleEdge::Arch, ModuleEdge::Wall};
    storage.lamps = {ModuleLamp::Dim, ModuleLamp::Auto, ModuleLamp::Auto,
                     ModuleLamp::Off, ModuleLamp::Failing, ModuleLamp::Auto};
    storage.props.push_back({"Kit_Bookcase", 5.74f, 7.4f, 0.0f, 270.0f, false});
    storage.markers.push_back({ModuleMarkerKind::KeySpot, 1.4f, 7.25f, .7504f, 12.0f, {}, {}});
    storage.Normalize();

    const auto turned = storage.Rotated(1);
    expect(turned.width == 3 && turned.depth == 2 && turned.west[1] == ModuleEdge::Arch,
           "clockwise room turn preserves the perimeter opening");
    expect(turned.lamps == std::vector<ModuleLamp>{ModuleLamp::Auto, ModuleLamp::Off, ModuleLamp::Auto,
                                                  ModuleLamp::Dim, ModuleLamp::Auto, ModuleLamp::Failing},
           "clockwise room turn rotates lamp cells");
    expect(turned.props[0].x == 7.4f && std::abs(turned.props[0].z - .26f) < 1e-5f
           && turned.props[0].yaw == 0.0f, "clockwise room turn rotates prop placement");

    MapSettings settings;
    settings.seed = 2554;
    MapGenerator base(settings);
    const auto unstamped = base.Generate({-1, 1});
    MapGenerator generator(settings, {storage});
    const auto stamped = generator.Generate({-1, 1});
    expect(stamped.rooms.size() == 3 && stamped.roomModules.size() == 3
           && stamped.roomModules.back().quarterTurns == 1 && stamped.rooms.back().x == 3
           && stamped.rooms.back().y == 6, "Unity seed 2554 selects the same storage placement");
    expect(stamped.north[LocalIndex(3, 7)] == unstamped.north[LocalIndex(3, 7)]
           && stamped.north[LocalIndex(4, 7)] == unstamped.north[LocalIndex(4, 7)]
           && stamped.north[LocalIndex(5, 7)] == unstamped.north[LocalIndex(5, 7)],
           "room stamp preserves the shared border");
    expect(stamped.lamp[LocalIndex(4, 6)] == ModuleLamp::Off && stamped.lamp[LocalIndex(5, 7)] == ModuleLamp::Failing,
           "room stamp preserves authored lamp states");

    settings.seed = 20261001;
    MapGenerator withKey(settings, {storage});
    const auto key = withKey.Generate({-3, -1}, 3);
    expect(key.hasKey && key.keySpot && key.keySiteCell == GridCoord{-18, -3} && key.keyCell == GridCoord{-18, -5}
           && std::abs(key.keyX - 19.6f) < 1e-5f && std::abs(key.keyY - .7504f) < 1e-5f
           && key.keyZ == 10.75f && key.keyYaw == 192.0f, "Unity revision 3 uses the rotated authored key anchor");
}

void check_carve_borders() {
    using namespace frontrooms::migration;
    constexpr GridCoord corner{-1, -1}, east{0, -1}, north{-1, 0};
    constexpr GridCoord owner{-1, -1}, eastChunk{0, -1}, northChunk{-1, 0};
    MapCarve carve;
    expect(carve.ForceEdge(east, corner, EdgeKind::Arch, true), "carve accepts reversed east/west endpoints");
    expect(carve.ForceEdge(corner, north, EdgeKind::Open), "carve stores a north/south edge");
    expect(!carve.ForceEdge(east, north, EdgeKind::Wall), "carve rejects diagonal endpoints");
    expect(carve.SetArch(corner, east, {1.7f, 1.5f}) && carve.SetForcedKind(east, corner, EdgeKind::Door),
           "carve changes reception edge kind without replacing its arch");
    expect(!carve.SetForcedKind({4, 4}, {4, 5}, EdgeKind::Door), "reception update requires an existing forced edge");
    EdgeKind kind = EdgeKind::Wall;
    MapCarveArch span;
    expect(carve.TryForced(corner, east, kind) && kind == EdgeKind::Door && carve.IsProtected(east, corner)
           && carve.TryArch(east, corner, span) && span.width == 1.7f && span.center == 1.5f,
           "carve preserves edge protection and span on mode change");
    expect(carve.Touched().size() == 3 && carve.Pins().empty(), "seam changes touch both chunks without pinning them");

    MapGenerator raw(2554), generator(2554);
    const auto rawOwner = raw.Generate(owner, 4);
    auto rawCopy = rawOwner;
    auto rawEast = raw.Generate(eastChunk, 7);
    auto rawNorth = raw.Generate(northChunk, 2);
    carve.Apply(raw, rawEast);
    carve.Apply(raw, rawNorth);
    carve.Apply(raw, rawCopy);
    const auto cornerIndex = LocalIndex(7, 7);
    expect(rawCopy.east[cornerIndex] == rawEast.west[7] && rawEast.west[7] == EdgeKind::Door,
           "carve applies east/west owner and copy across negative coordinates");
    expect(rawCopy.north[cornerIndex] == rawNorth.south[7] && rawNorth.south[7] == EdgeKind::Open,
           "carve applies north/south owner and copy across negative coordinates");

    carve.InstallBorders(generator);
    expect(generator.BorderEdge(corner, true) == EdgeKind::Door && generator.BorderEdge(corner, false) == EdgeKind::Open,
           "carve takes precedence in direct border lookup");
    const auto generatedOwner = generator.Generate(owner, 4);
    const auto generatedEast = generator.Generate(eastChunk, 7);
    const auto generatedNorth = generator.Generate(northChunk, 2);
    expect(generatedOwner.east == rawCopy.east && generatedOwner.north == rawCopy.north
           && generatedEast.west == rawEast.west && generatedNorth.south == rawNorth.south,
           "generator consumes both border copies before post-generation writes");
    generator.SetBorderOverrides({});
    const auto resetOwner = generator.Generate(owner, 4);
    expect(resetOwner.east == rawOwner.east && resetOwner.north == rawOwner.north,
           "clearing the overlay restores deterministic native borders");
}

void check_carve_rooms() {
    using namespace frontrooms::migration;
    constexpr GridCoord coord{1, -2};
    MapSettings settings;
    settings.lowShare = settings.tallShare = settings.officeShare = settings.moduleChance = 0.0f;
    settings.standardShare = 1.0f;
    settings.standardRooms = 0;

    RoomModuleData kept;
    kept.name = "kept";
    kept.columns = ModuleColumns::Custom;
    kept.customColumns.push_back({1, 1, false});
    kept.lamps.resize(9, ModuleLamp::Dim);
    kept.props.push_back({"Kit_Bookcase", 1.0f, 2.0f, 0.0f, 0.0f, false});

    RoomModuleData removed = kept;
    removed.name = "removed";
    removed.customColumns[0].large = true;
    removed.lamps.assign(9, ModuleLamp::Off);

    MapGenerator generator(settings, {kept, removed});
    auto chunk = generator.Generate(coord, 7, 3);
    expect(generator.StampModule(chunk, {0, 0}, 0, 0) && generator.StampModule(chunk, {1, 0}, 1, 1),
           "inline carve fixture stamps overlapping authored rooms");
    const auto cell = [&](auto x, auto y) { return MapGenerator::Cell(coord, x, y); };
    chunk.hasKey = true;
    chunk.keySpot = true;
    chunk.keyHost = "RemovedHost";
    chunk.keyCell = cell(3, 3);
    chunk.keySiteCell = cell(1, 1);
    const auto before = chunk;
    MapCarve carve;
    carve.Pin(coord);
    carve.Pin(coord);
    carve.Protect(cell(3, 3));
    carve.AddLamp(cell(3, 3), ModuleLamp::Steady);
    carve.MoveKey({coord, chunk.keyCell, chunk.keySiteCell, cell(6, 7)});
    carve.Apply(generator, chunk);

    expect(carve.IsPinned(coord) && carve.Pins().size() == 1 && carve.Touched().size() == 1,
           "pinning is idempotent");
    expect(chunk.rooms.size() == 1 && chunk.roomModules.size() == 1 && generator.ModuleOf(chunk, 0)
           && generator.ModuleOf(chunk, 0)->props[0].kit == "Kit_Bookcase",
           "carve drops the protected room and preserves the surviving module's props");
    expect(chunk.east == before.east && chunk.north == before.north,
           "dropping a room retains edges already carved by it");
    constexpr auto cornerStride = MapConstants::ChunkCells + 1;
    const auto earlierColumn = 1 + cornerStride;
    const auto laterColumn = 2 + 2 * cornerStride;
    expect(!before.pillar[earlierColumn] && before.pillar[laterColumn]
           && chunk.pillar[earlierColumn] && !chunk.pillar[laterColumn],
           "carve re-evaluates columns of an earlier room uncovered by the drop");
    expect(before.lamp[LocalIndex(2, 2)] == ModuleLamp::Off
           && chunk.lamp[LocalIndex(2, 2)] == ModuleLamp::Dim
           && chunk.lamp[LocalIndex(3, 2)] == ModuleLamp::Auto
           && chunk.lamp[LocalIndex(3, 3)] == ModuleLamp::Steady,
           "carve restores surviving-module lamps or Auto before explicit overrides");
    expect(chunk.keyCell == cell(6, 7) && chunk.keySiteCell == cell(6, 7)
           && !chunk.keySpot && chunk.keyHost.empty() && chunk.revision == 7 && chunk.tier == 3,
           "carve moves the existing key on its home chunk without reseeding tier or revision");

    auto unpinned = before;
    MapCarve onlyLamp;
    onlyLamp.Protect(cell(3, 3));
    onlyLamp.AddLamp(cell(3, 3), ModuleLamp::Failing);
    onlyLamp.Apply(generator, unpinned);
    expect(unpinned.rooms.size() == before.rooms.size() && unpinned.keyHost == "RemovedHost"
           && unpinned.lamp[LocalIndex(3, 3)] == ModuleLamp::Failing,
           "a touched unpinned chunk receives writes without dropping rooms");
}



void check_start_group() {
    using namespace frontrooms::migration;

    RoomModuleData stationAsset;
    stationAsset.width = stationAsset.depth = 4;
    stationAsset.weight = 0.0f;
    stationAsset.allowRotate = false;
    stationAsset.columns = ModuleColumns::None;
    stationAsset.fill = ModuleFill::None;
    stationAsset.Normalize();
    stationAsset.north[2] = ModuleEdge::Arch;
    stationAsset.west[1] = ModuleEdge::Arch;
    stationAsset.lamps.assign(16, ModuleLamp::Dim);
    stationAsset.lamps[1] = stationAsset.lamps[3] = stationAsset.lamps[13] = ModuleLamp::Steady;
    stationAsset.lamps[14] = stationAsset.lamps[15] = ModuleLamp::Off;
    stationAsset.markers.push_back({ModuleMarkerKind::StationEntrance, 7.5f, 0.0f, 0.0f, 0.0f, {}, {}});

    const auto station = MakeStartGroupTemplate(stationAsset);
    expect(station.has_value(), "the four-cell-deep station module forms a start template");
    stationAsset.lamps[2] = ModuleLamp::Auto;
    expect(!MakeStartGroupTemplate(stationAsset), "a station lamp must be authored explicitly");
    if (!station) return;

    MapGenerator generator(20656951);
    auto plan = PlanStartGroup(generator, *station, {85, 2});
    expect(plan.has_value(), "the native planner finds the production opening seed");
    if (!plan) return;
    const auto& layout = plan->layout;
    expect(plan->root == GridCoord{-64, -64} && plan->rootIndex == 1 && plan->distance == 8
               && layout.door == GridCoord{149, 66} && layout.exit == GridCoord{149, 74},
           "the opening uses Unity's period, root order, station and exit");
    expect(plan->carve.Pins() == std::vector<GridCoord>{{18, 8}, {18, 9}},
           "the start station and exit pin the two carved chunks");
    const auto lower = MapGenerator::ChunkOf(layout.e1Out);
    const auto upper = MapGenerator::ChunkOf(layout.Corridor(3));
    const auto raw = generator.Generate(lower);
    plan->carve.InstallBorders(generator);
    auto a = generator.Generate(lower);
    auto b = generator.Generate(upper);
    plan->carve.Apply(generator, a);
    plan->carve.Apply(generator, b);
    expect(a.north[LocalIndex(5, 7)] == EdgeKind::Open && b.south[5] == EdgeKind::Open,
           "the opening corridor agrees across the generated seam");
    expect(a.lamp[LocalIndex(5, 6)] == ModuleLamp::Steady && raw.lamp[LocalIndex(5, 6)] == ModuleLamp::Auto,
           "the chosen carve applies the first corridor lamp to the raw map");

    const auto hash = plan->hash;
    MapCarveArch arch;
    EdgeKind e1, e2;
    expect(plan->SetReceptionDoors(true) && plan->carve.TryForced(layout.e1In, layout.e1Out, e1) && e1 == EdgeKind::Door
               && plan->carve.TryForced(layout.e2In, layout.e2Out, e2) && e2 == EdgeKind::Door,
           "the reception gate closes both station arches as doors");
    expect(plan->carve.TryArch(layout.e1In, layout.e1Out, arch) && arch.width == 1.7f && arch.center == 1.5f,
           "the reception gate retains the authored arch span");
    expect(plan->SetReceptionDoors(false) && plan->carve.TryForced(layout.e1In, layout.e1Out, e1) && e1 == EdgeKind::Arch
               && plan->carve.TryForced(layout.e2In, layout.e2Out, e2) && e2 == EdgeKind::Arch && plan->hash == hash,
           "the reception gate restores both arches and retains the original plan identity");

    MapGenerator retry(20261086);
    const auto retried = PlanStartGroup(retry, StartGroupTemplate{}, {85, 2});
    expect(retried && retried->leadsOnRetries > 0 && retried->windowJoins == 0 && retried->repairFailures == 0,
           "the root search retries a window join");

    MapGenerator repair(20261029);
    const auto repaired = PlanStartGroup(repair, StartGroupTemplate{}, {85, 2});
    expect(repaired && repaired->repairB > 0 && repaired->repairC > 0 && repaired->repairFailures == 0,
           "the planner repairs paths with and without the start strip reserved");
}

}  // namespace

int main() {
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::LocalIndex;
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::ZoneHeight;
    expect(MapConstants::ChunkCells == 8, "chunk cell count");
    expect(MapConstants::CellsPerChunk == 64, "chunk cell total");
    expect(MapConstants::CeilingMeters(ZoneHeight::Low) == 2.4f, "low ceiling");
    expect(MapConstants::CeilingMeters(ZoneHeight::Standard) == 2.9f, "standard ceiling");
    expect(MapConstants::CeilingMeters(ZoneHeight::Tall) == 5.4f, "tall ceiling");
    expect(LocalIndex(7, 7) == 63, "local cell indexing");
    expect(static_cast<std::uint8_t>(EdgeKind::Window) == 4, "edge enum contract");

    expect_u32(MapHash::Mix(0x00000000u), 0x00000000u, "Mix(0)");
    expect_u32(MapHash::Mix(0x00000001u), 0x688990c0u, "Mix(1)");
    expect_u32(MapHash::Mix(0x12345678u), 0xf5e71c96u, "Mix(0x12345678)");
    expect_u32(MapHash::Mix(0xffffffffu), 0x6768824au, "Mix(UINT32_MAX)");
    expect_u32(MapHash::Mix(0x80000000u), 0xcc4b4124u, "Mix(high bit)");

    expect_u32(MapHash::Hash(2554, 0, 0, MapHash::SiteX, 0), 0xcd2545a4u,
               "Hash(seed 2554)");
    expect_u32(MapHash::Hash(20261001, -3, 7, MapHash::EdgeEast, 0), 0x529c7d25u,
               "Hash(negative coordinate)");
    expect_u32(MapHash::Hash(-1, INT32_MIN, INT32_MAX, MapHash::ModuleSpot, 3), 0x9f18a844u,
               "Hash(signed limits)");
    expect_u32(MapHash::Hash(20388, 16, 10, MapHash::Rooms, 2), 0x4c534946u,
               "Hash(revision)");

    expect(MapHash::Unit(0u) == 0.0f, "Unit(0)");
    expect(MapHash::Unit(0xffu) == 0.0f, "Unit(low byte discarded)");
    expect(MapHash::Unit(0xffffffffu) < 1.0f, "Unit(max) below one");

    std::uint32_t state = 1u;
    const std::uint32_t expected[] = {270369u, 67634689u, 2647435461u, 307599695u, 2398689233u};
    for (std::uint32_t value : expected) {
        expect_u32(MapHash::Next(state), value, "Next(xorshift sequence)");
    }

    check_generator();
    check_authored_modules();
    check_carve_borders();
    check_carve_rooms();
    check_start_group();

    if (failures != 0) {
        std::cerr << failures << " assertion(s) failed\n";
        return 1;
    }
    std::cout << "FrontRooms map hash and generation: all checks passed\n";
    return 0;
}
