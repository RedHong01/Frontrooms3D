#include "FrontRoomsOfficeRecords.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

std::uint64_t Digest(const OfficeDressPlan& plan) {
    std::uint64_t hash = 14695981039346656037ull;
    const auto Byte = [&](auto value) { hash = (hash ^ static_cast<std::uint8_t>(value)) * 1099511628211ull; };
    const auto Int = [&](std::uint32_t value) {
        for (int i = 0; i < 4; ++i) Byte(value >> (i * 8));
    };
    const auto Name = [&](std::string_view name) {
        for (const auto c : name) Byte(c);
        Byte(0);
    };
    const auto Metric = [&](float value) { Int(static_cast<std::int32_t>(std::lrintf(value * 1000.f))); };
    for (const auto& node : plan.nodes) {
        Int(node.parent);
        Int(static_cast<std::uint8_t>(node.kind));
        Name(node.name);
        Name(node.label);
        Metric(node.position.x);
        Metric(node.position.y);
        Metric(node.position.z);
        Metric(node.yaw);
        Int(node.colliders ? 1u : 0u);
        Int(static_cast<std::uint8_t>(node.hook));
    }
    return hash;
}

void TestSourceAssembly() {
    struct Reference {
        std::int32_t seed, firstNode, runNode;
        OfficeRunShape shape;
        int kitMode;
        std::size_t count;
        std::uint64_t digest;
        float next;
    };
    // The original C# BuildRun and BuildStation routines, executed against
    // the real desk / PC / end panel sidecars, with alternate omitted assets.
    // The digest includes node kind/order, parent, placement, yaw and hooks.
    constexpr Reference References[] = {
        {2032190952, 7, 4, {2, 2, 1.524f, 2.55f, false, false}, 0, 45, 0xb6d7a263a3232a6full, .6931299f},
        {-355295360, 12, 11, {2, 1, 1.524f, 2.55f, true, false}, 1, 22, 0xa6ba2d32d5927e2cull, .9710737f},
        {-1148041137, 27, 26, {3, 2, 1.524f, 2.55f, false, true}, 0, 68, 0xc2142ac8f6ceeb94ull, .8677802f},
        {7, 3, 2, {1, 1, 1.524f, 2.55f, false, false}, 2, 9, 0xfa70a57a913170d8ull, .44148135f},
        {42, 2, 0, {1, 1, 1.524f, 2.55f, true, false}, 0, 14, 0xbd7d998537cd8d01ull, .67810935f},
        {20261001, 16, 15, {2, 2, 1.524f, 2.55f, false, false}, 0, 43, 0x0f6eeb86d0325162ull, .6275418f},
    };
    for (const auto& reference : References) {
        OfficeDressRandom rng(reference.seed);
        OfficeDressPlan plan{reference.firstNode, {}};
        OfficeKitProfile kits;
        if (reference.kitMode != 1) {
            kits.hasPC = kits.hasNavyChair = kits.hasArmedChair = kits.hasPoweredSpine = true;
            if (reference.kitMode != 2) kits.pcTop = .14f;
        }
        AppendOfficeRun(plan, reference.runNode, reference.shape, rng, MapHash::Mix(std::uint32_t(reference.seed)), kits);
        if (plan.nodes.size() != reference.count || Digest(plan) != reference.digest || rng.Next() != reference.next) {
            std::cerr << "Office run differs for seed " << reference.seed << ", nodes " << plan.nodes.size()
                      << ", digest " << std::hex << Digest(plan) << std::dec << '\n';
            throw std::runtime_error("Unity workstations, panels, attachment hooks or random progress differ");
        }
    }
    const auto feed = OfficePodFloorFeed(References[0].shape);
    if (std::abs(feed.x + 1.644f) > 1.e-5f || feed.y != 0.f || feed.z != 0.f)
        throw std::runtime_error("floor feed sits outside the powered end post");
}


RoomFurnishingRect Bounds(float x, float z, float width, float depth) {
    return {x, z, x + width, z + depth};
}

RoomFurnishingPlan Room(std::int32_t seed, RoomFurnishingRect floor, float ceiling,
                        std::initializer_list<RoomFurnishingRect> entrances,
                        std::initializer_list<RoomFurnishingRect> obstacles) {
    RoomFurnishingPlan room;
    room.eligible = true;
    room.kind = RoomFillKind::Office;
    room.seed = seed;
    room.ceiling = ceiling;
    room.floor = floor;
    room.keepClear = entrances;
    room.obstacles = obstacles;
    return room;
}

OfficeRoomKits RealRoomKits() {
    OfficeRoomKits kits;
    kits.deskWidth = 1.524f;
    kits.hasTallSpine = true;
    kits.stations.deskDepth = .762f;
    kits.stations.endPanelWidth = .762f;
    kits.stations.pcTop = .14f;
    kits.stations.hasPC = true;
    kits.stations.hasNavyChair = true;
    kits.stations.hasArmedChair = true;
    kits.stations.hasPoweredSpine = true;
    kits.wallUnits = {OfficeWallKit{1.22f, .120699994f, 1.22f, 2.44f},
        OfficeWallKit{.45f, .84f, 1.8299999f, .91f},
        OfficeWallKit{.163f, .326f, 1.3385f, .408f},
        OfficeWallKit{.60520697f, .596f, 1.141f, .92266804f},
        OfficeWallKit{.19f, .66f, 1.3199999f, .38f}};
    return kits;
}

OfficeRecordsKits RealRecordsKits() {
    const OfficeRecordBounds source[] = {
        {0.457f, 0.457f, 0.724f, 0.234f, 0.918f, 0.f, 0.f, std::nullopt},
        {0.457f, 0.457f, 1.334f, 0.234f, 0.918f, 0.f, 0.f, std::nullopt},
        {0.457f, 0.837f, 1.334f, 0.6075f, 0.918f, 0.f, 0.19f, std::nullopt},
        {0.457f, 0.457f, 1.6700001f, 0.234f, 0.918f, 0.f, 0.f, std::nullopt},
        {0.457f, 0.305f, 2.134f, 0.1525f, 0.914f, 0.f, 0.f, 2.134f},
        {0.457f, 0.305f, 2.134f, 0.1565f, 0.914f, 0.f, 0.f, 2.134f},
        {0.1565f, 0.389f, 0.258f, 0.1945f, 0.313f, 0.f, 0.f, std::nullopt},
        {0.53303707f, 0.4376228f, 0.254f, 0.24712278f, 0.6855371f, 0.19026853f, 0.028311387f, std::nullopt},
        {0.1625f, 0.401f, 0.774f, 0.20736434f, 0.33472082f, 0.f, 0.f, std::nullopt},
        {0.3245f, 0.401f, 0.774f, 0.20140933f, 0.63964874f, 0.f, 0.f, std::nullopt},
        {0.18949999f, 0.411f, 1.02f, 0.20584328f, 0.34408492f, 0.012f, 0.004f, std::nullopt},
        {0.265f, 0.7f, 1.2264493f, 0.2485f, 0.4942f, 0.f, -0.075f, std::nullopt},
        {0.265f, 0.7f, 1.2264493f, 0.2485f, 0.4942f, 0.f, -0.075f, std::nullopt},
        {0.265f, 0.7f, 1.2264493f, 0.2485f, 0.4942f, 0.f, -0.075f, std::nullopt},
        {0.762f, 0.064f, 1.3462f, 0.235f, 1.545f, 0.f, 0.f, std::nullopt},
        {0.762f, 0.064f, 1.651f, 0.235f, 1.545f, 0.f, 0.f, std::nullopt}
    };
    OfficeRecordsKits kits;
    static_assert(std::size(source) == OfficeRecordKitNames.size());
    for (std::size_t i = 0; i < OfficeRecordKitNames.size(); ++i) kits.kits[i] = {true, source[i]};
    return kits;
}

void TestRecords(const RoomFurnishingPlan& room, const OfficeRoomKits& kits, const OfficeRoomLayout& base,
                 std::string_view label, std::size_t count, std::uint64_t digest, int recordsSeed = 0, bool gaps = false) {
    auto assets = RealRecordsKits();
    if (gaps)
        for (auto asset : {OfficeRecordAsset::Lateral4Open, OfficeRecordAsset::Lateral2, OfficeRecordAsset::OpenShelfGappy,
             OfficeRecordAsset::ScreenMid, OfficeRecordAsset::ChairsTeal, OfficeRecordAsset::CartonLidOff})
            assets.kits[static_cast<std::size_t>(asset)].available = false;
    const auto withRecords = PlanOfficeRoomWithRecords(room, kits, assets, recordsSeed);
    const auto actualDigest = Digest(withRecords.dressing);
    if (withRecords.dressing.nodes.size() != count || actualDigest != digest) {
        std::cerr << label << ": " << withRecords.dressing.nodes.size() << " nodes, records digest "
                  << std::hex << actualDigest << std::dec << '\n';
        for (std::size_t i = base.dressing.nodes.size(); i < withRecords.dressing.nodes.size(); ++i) {
            const auto& node = withRecords.dressing.nodes[i];
            std::cerr << "  " << node.name << " @ " << node.position.x << ',' << node.position.y << ',' << node.position.z
                      << " yaw " << node.yaw << '\n';
        }
        throw std::runtime_error("Unity Office records/screens differ");
    }
    auto prefix = withRecords.dressing;
    prefix.nodes.resize(base.dressing.nodes.size());
    if (Digest(prefix) != Digest(base.dressing) || withRecords.nextRandomState != base.nextRandomState)
        throw std::runtime_error("Office records changed the base scene or its random stream");
}

void TestRoomLayout() {
    struct Reference {
        std::string_view label;
        RoomFurnishingPlan room;
        int kitMode;
        std::size_t count;
        std::uint64_t digest;
        std::size_t separated;
        int pods, rows, wallUnits;
        std::uint32_t state;
        std::size_t recordCount;
        std::uint64_t recordDigest;
    };
    // Original Unity Solve and Occupancy on the runtime path, with exact
    // sidecar bounds and no late records/screens. The last hex word is its
    // live random state when the room layout enumeration finishes.
    // The long-axis and filing cases were remeasured in the complete Solve
    // graph on Unity 6000.6.3f1 at 25746aff, including both records modes.
    // The earlier long-axis archive used 239/261 nodes, digests
    // 2997aea9d630f48a/e64f9ce8ba68965c and RNG 3abcfbbe. The earlier
    // filing records digest was 1938d34725b2f6f6.
    const Reference cases[] = {
        {"bullpen", Room(2032190952, Bounds(.08f, .08f, 11.84f, 11.84f), 2.9f,
            {Bounds(4.5f, .08f, 1.2f, 1.f), Bounds(.08f, 7.5f, 1.f, 1.2f)},
            {Bounds(5.55f, 5.55f, .9f, .9f)}), 0, 70, 0x6872e28f0c6bebbdull, 0, 3, 0, 3, 0x6462a6f4u, 101, 0xc8cd0b91b804c47dull},
        {"narrow", Room(-355295360, Bounds(3.08f, 6.08f, 5.84f, 11.84f), 2.4f,
            {Bounds(3.f, 8.5f, 1.28f, 3.f), Bounds(7.92f, 13.f, 1.08f, 3.f)},
            {Bounds(5.25f, 11.8f, .9f, .9f)}), 0, 19, 0xf1cbd62f73060ad1ull, 0, 0, 1, 3, 0xa7cd35e2u, 24, 0x776cc3c74d3534b6ull},
        {"long axis", Room(-1148041137, Bounds(.08f, .08f, 14.84f, 20.84f), 2.9f,
            {Bounds(4.5f, 20.f, 3.f, 1.3f), Bounds(.08f, 10.f, 1.f, 3.f)},
            {Bounds(5.55f, 8.55f, .9f, .9f), Bounds(8.55f, 8.55f, .9f, .9f)}), 0, 207, 0x3debc217c7cf3e44ull, 0, 6, 0, 3, 0x7b7c78f0u, 231, 0xb82efb841fb60058ull},
        {"separated", Room(7, Bounds(3.08f, 6.08f, 11.84f, 8.84f), 2.9f,
            {Bounds(3.f, 7.f, 1.2f, 1.f), Bounds(4.f, 6.f, 1.f, 1.1f), Bounds(13.8f, 12.f, 1.5f, 1.f)},
            {Bounds(9.f, 6.f, 1.f, 10.f)}), 0, 43, 0x941abd670c8a8243ull, 1, 1, 1, 4, 0x8efb235au, 61, 0x1535a2b8cc548071ull},
        {"kit gaps", Room(42, Bounds(.19f, -.12f, 9.1f, 8.8f), 2.9f,
            {Bounds(.1f, 2.f, 1.2f, 2.f), Bounds(4.f, 7.8f, 3.f, 1.f)},
            {Bounds(5.f, 3.f, 1.f, 1.f)}), 3, 34, 0x001d8884168382b1ull, 0, 1, 1, 1, 0x768b189au, 44, 0x0a1d440f96b1ccdfull},
        {"no desk", Room(20261001, Bounds(.08f, .08f, 11.84f, 11.84f), 2.9f,
            {Bounds(4.5f, .08f, 1.2f, 1.f), Bounds(.08f, 7.5f, 1.f, 1.2f)}, {}),
            1, 4, 0xb522cd1766747c5dull, 0, 0, 0, 4, 0x3ffbd832u, 26, 0x4837f6c6842ab07aull},
        {"filing run", Room(7, Bounds(.08f, .08f, 14.84f, 14.84f), 2.9f, {}, {}),
            0, 172, 0xbba9d98e54dedd5aull, 0, 4, 0, 5, 0xfd8121f1u, 205, 0x8609cb20a1b8d7b5ull},
        {"scattered", Room(35, Bounds(.08f, .08f, 11.84f, 11.84f), 2.9f, {},
            {Bounds(5.55f, 2.73f, .9f, .9f), Bounds(5.55f, 8.37f, .9f, .9f),
                Bounds(2.32f, 6.02f, .9f, .9f), Bounds(9.01f, 6.03f, .9f, .9f)}),
            0, 40, 0x84b199b9fb6a5d58ull, 0, 1, 1, 2, 0x1e7df693u, 62, 0x237cb861c2b045a0ull},
    };
    for (const auto& reference : cases) {
        auto kits = RealRoomKits();
        if (reference.kitMode == 1) kits.deskWidth.reset();
        if (reference.kitMode == 3) {
            for (auto unit : {OfficeWallUnit::InteriorWindow, OfficeWallUnit::Vending, OfficeWallUnit::Filing})
                kits.wallUnits[static_cast<std::size_t>(unit)].reset();
        }
        const auto layout = PlanOfficeRoom(reference.room, kits);
        TestRecords(reference.room, kits, layout, reference.label, reference.recordCount, reference.recordDigest);
        if (reference.label == "scattered")
            TestRecords(reference.room, kits, layout, "records seed override", 67, 0x840e1aec74f84ab1ull, 38041);
        if (reference.label == "filing")
            TestRecords(reference.room, kits, layout, "optional late kit gaps", 203, 0xbf52bda208e4232eull, 0, true);
        const auto digest = Digest(layout.dressing);
        const auto rows = std::count_if(layout.runs.begin(), layout.runs.end(), [](const auto& run) { return run.shape.wallRow; });
        const auto wallUnits = std::count_if(layout.dressing.nodes.begin(), layout.dressing.nodes.end(),
            [](const auto& node) { return node.hook == OfficeArtHook::OccludeWallOutlets; });
        if (layout.dressing.nodes.size() == reference.count && digest == reference.digest &&
            layout.separatedEntrances == reference.separated && layout.runs.size() == std::size_t(reference.pods + reference.rows) &&
            rows == reference.rows && wallUnits == reference.wallUnits && layout.nextRandomState == reference.state) continue;
        std::cerr << reference.label << ": " << layout.dressing.nodes.size() << " nodes, digest " << std::hex << digest
                  << ", RNG " << layout.nextRandomState << std::dec << ", " << layout.separatedEntrances
                  << " separated, " << layout.runs.size() - rows << " pods, " << rows << " rows, " << wallUnits << " wall units\n";
        for (const auto& node : layout.dressing.nodes)
            if (node.parent < 0)
                std::cerr << "  " << node.name << " @ (" << node.position.x << ", " << node.position.z << ") yaw " << node.yaw << '\n';
        throw std::runtime_error("Unity room layout mismatch");
    }
}

void TestCampaignPodLane() {
    // Original Level 0 seed 2554, chunk (20, -5), room 1.
    const auto room = Room(-249115026, Bounds(6.08f, 6.08f, 11.84f, 11.84f), 2.9f,
        {Bounds(6.f, 6.f, 1.08f, 3.f), Bounds(6.f, 6.f, 3.f, 1.08f), Bounds(12.f, 6.f, 3.f, 1.08f),
         Bounds(16.92f, 6.f, 1.08f, 3.f), Bounds(16.92f, 9.f, 1.08f, 3.f), Bounds(16.92f, 12.f, 1.08f, 3.f),
         Bounds(6.f, 15.f, 1.08f, 3.f), Bounds(6.f, 16.92f, 3.f, 1.08f), Bounds(9.f, 16.92f, 3.f, 1.08f)}, {});
    const auto layout = PlanOfficeRoom(room, RealRoomKits());
    constexpr float expectedFeedX[] = {7.872f, 12.712f};
    std::size_t feeds = 0;
    for (const auto& run : layout.runs) {
        if (run.shape.wallRow) continue;
        const auto& pose = layout.dressing.nodes[run.node].position;
        const auto feed = OfficePodFloorFeed(run.shape);
        if (feeds >= std::size(expectedFeedX) || std::abs(pose.x + feed.x - expectedFeedX[feeds]) > .0001f
            || std::abs(pose.z + feed.z - 9.463f) > .0001f)
            throw std::runtime_error("Unity campaign chase lane admits the wrong pod floor feed");
        ++feeds;
    }
    if (feeds != std::size(expectedFeedX)) throw std::runtime_error("Unity campaign pod floor feeds are missing");
}

}  // namespace

int main() {
    try {
        TestSourceAssembly();
        TestRoomLayout();
        TestCampaignPodLane();
        std::cout << "Unity Office room occupancy, desks, records and screens match\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return EXIT_FAILURE;
    }
}
