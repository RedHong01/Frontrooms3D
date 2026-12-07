#pragma once

#include "FrontRoomsStartGroup.hpp"
#include "FrontRoomsReplanAsk.hpp"

namespace frontrooms::migration {

// Shell-local Unity metres: +x is the upper door's latch side, +y is up,
// and +z points from the maze into the stair. The two ports share a cell line.
struct StairPoint final {
    float x = 0, y = 0, z = 0;

    constexpr StairPoint operator+(StairPoint p) const { return {x + p.x, y + p.y, z + p.z}; }
    constexpr StairPoint operator-(StairPoint p) const { return {x - p.x, y - p.y, z - p.z}; }
    constexpr StairPoint operator*(float s) const { return {x * s, y * s, z * s}; }

    constexpr float Dot(StairPoint p) const { return x * p.x + y * p.y + z * p.z; }
    float Length() const { return std::sqrt(Dot(*this)); }
};

enum class StairColliderKind : std::uint8_t {
    Wall, DoorJamb, Slab, Landing, Ramp, Guard, Headroom, HoseStation, Riser, DoorLeaf,
};

// Complete sizes, not extents. Forward and up describe the orientation of
// the box's size.z and size.y axes. Size.x runs along the remaining axis.
struct StairBox final {
    StairColliderKind kind;
    StairPoint center, size;
    StairPoint forward{0, 0, 1}, up{0, 1, 0};
};

struct StairFlight final {
    StairPoint top;
    float direction;
};

struct WalkableStairGeometry final {
    static constexpr float WallHalf = .08f, TrimProud = .02f, TrimFace = .07f;
    static constexpr float Inset = WallHalf + TrimProud + .01f, ShellThickness = .06f;
    static constexpr float Half = MapConstants::CellSizeMeters * .5f;
    static constexpr float InnerX = Half - Inset - ShellThickness, DoorWallZ = Inset + ShellThickness;
    static constexpr float FarWallZ = MapConstants::CellSizeMeters * 2.0f - DoorWallZ;
    static constexpr float CorridorFaceZ = -WallHalf;
    static constexpr float FloorToFloor = 3.5f, TurnY = -1.75f, FarY = -3.5f, SlabY = 3.3f, SlabThickness = .2f;
    static constexpr float Rise = .175f, Going = .28f;
    static constexpr std::int32_t Treads = 9;
    static constexpr float Run = Going * (Treads + 1), Drop = Rise * (Treads + 1);
    static constexpr float ExitEdgeZ = 1.74f, TurnEdgeZ = 4.26f;
    static constexpr float FlightX = .77f, FlightHalf = .56f, WellHalf = .21f;
    static constexpr float SealDepth = 1.4f;
    static constexpr float DoorWidth = 1.0f, ExitOpeningWidth = 1.12f, FarOpeningWidth = DoorWidth, OpeningHeight = 2.1f;
    static constexpr StairPoint ExitDoorPoint{0, 0, 0}, FarDoorPoint{0, FarY, 0};
    static constexpr StairPoint ExitDoorForward{0, 0, 1}, FarDoorForward{0, 0, -1};
    static constexpr StairPoint SealPoint{0, 0, SealDepth};
    static constexpr StairPoint RebaseDelta{0, FloorToFloor, 0};

    // Shell leaves use an inset hinge on each landing, while the two portal
    // points above stay on the shared map cell line.
    static constexpr float DoorAxisZ = (Inset + DoorWallZ) * .5f;
    static constexpr StairPoint ExitHinge{-ExitOpeningWidth * .5f, 0, DoorAxisZ};
    static constexpr StairPoint FarHinge{FarOpeningWidth * .5f, FarY, DoorAxisZ};
    static constexpr float FarOpenDegrees = 95.0f;

    static constexpr StairBox SealedExitLeaf() {
        return {StairColliderKind::DoorLeaf, ExitHinge + StairPoint{ExitOpeningWidth * .5f, 1.04f, 0},
                {.05f, 2.08f, ExitOpeningWidth - .02f}, {1, 0, 0}};
    }

    static StairBox FarLeaf(float angleDegrees = 0.0f) {
        constexpr float degreesToRadians = .017453292519943296f;
        const auto angle = angleDegrees * degreesToRadians;
        const StairPoint across{-std::cos(angle), 0, std::sin(angle)};
        return {StairColliderKind::DoorLeaf, FarHinge + StairPoint{0, 1.04f, 0} + across * (FarOpeningWidth * .5f),
                {.05f, 2.08f, FarOpeningWidth - .02f}, across};
    }

    static constexpr std::array<StairFlight, 2> Flights{{
        {{FlightX, 0, ExitEdgeZ}, 1}, {{-FlightX, TurnY, TurnEdgeZ}, -1},
    }};

    static constexpr std::array<StairPoint, 6> Waypoints{{
        {.70f, 0, 1.50f}, {.77f, TurnY, 4.62f}, {0, TurnY, 5.15f},
        {-.77f, TurnY, 4.62f}, {-.77f, FarY, 1.40f}, {-.85f, FarY, .62f},
    }};

    // This version of the path includes the door lines, which define 0 and 1.
    static constexpr std::array<StairPoint, 7> ProgressPath{{
        ExitDoorPoint, Waypoints[0], Waypoints[1], Waypoints[2], Waypoints[3], Waypoints[4], FarDoorPoint,
    }};

    static float PathProgress(StairPoint feet) {
        float total = 0, best = std::numeric_limits<float>::max(), at = 0;
        for (std::size_t i = 0; i + 1 < ProgressPath.size(); ++i) {
            const auto a = ProgressPath[i];
            const auto ab = ProgressPath[i + 1] - a;
            const auto length = ab.Length();
            const auto t = std::clamp((feet - a).Dot(ab) / (length * length), 0.0f, 1.0f);
            auto d = feet - (a + ab * t);
            d.y *= 2.0f;
            const auto dist = d.Dot(d);
            if (dist < best) {
                best = dist;
                at = total + length * t;
            }
            total += length;
        }
        return std::clamp(at / total, 0.0f, 1.0f);
    }

    static bool OnFarLanding(StairPoint feet) {
        return std::abs(feet.x) <= InnerX && feet.z >= DoorWallZ - .05f && feet.z <= ExitEdgeZ + .05f
            && feet.y <= FarY + .12f && feet.y >= FarY - .30f;
    }

    static StairBox Ramp(StairFlight flight) {
        const auto len = StairPoint{0, Drop, Run}.Length();
        constexpr float thickness = .2f;
        const StairPoint forward{0, -Drop / len, flight.direction * Run / len};
        const StairPoint up{0, Run / len, flight.direction * Drop / len};
        return {StairColliderKind::Ramp, flight.top + forward * (len * .5f) - up * (thickness * .5f),
                {2.0f * FlightHalf, thickness, len}, forward, up};
    }

    // Optional uncolliding visual treads, from BuildStandIns. Walking uses Ramp.
    static StairBox VisualTread(StairFlight flight, std::int32_t tread) {
        return {StairColliderKind::Ramp,
                flight.top + StairPoint{0, -Rise * tread - .02f, flight.direction * Going * (tread - .5f)},
                {2.0f * FlightHalf - .06f, .04f, Going}};
    }

    static float FarWallTopFor(float ceiling) {
        return std::max(ceiling + .16f, OpeningHeight + TrimFace + .05f);
    }

    // Unity BuildShell, BuildFarWall and BuildColliders. Driven door leaves
    // are separate from the fixed shell. The ceiling parameter follows N'.
    static std::vector<StairBox> Colliders(float farCeiling = MapConstants::CeilingMeters(ZoneHeight::Standard)) {
        using Kind = StairColliderKind;
        std::vector<StairBox> boxes;
        const auto add = [&](Kind kind, StairPoint center, StairPoint size) { boxes.push_back({kind, center, size}); };
        constexpr float yLo = FarY - SlabThickness, h = SlabY - yLo, yc = (SlabY + yLo) * .5f;
        constexpr float length = 2.0f * MapConstants::CellSizeMeters - 2.0f * Inset;
        constexpr float span = InnerX * 2.0f;
        for (const auto side : {-1.0f, 1.0f}) {
            add(Kind::Wall, {side * (InnerX + ShellThickness * .5f), yc, MapConstants::CellSizeMeters},
                {ShellThickness, h, length});
        }
        add(Kind::Wall, {0, yc, FarWallZ + ShellThickness * .5f}, {span, h, ShellThickness});

        constexpr float head = OpeningHeight + TrimFace;
        constexpr float zc = (Inset + DoorWallZ) * .5f;
        constexpr float exitHalf = ExitOpeningWidth * .5f + TrimFace, farHalf = FarOpeningWidth * .5f + TrimFace;
        const auto jambs = [&](float low, float high, float depth, float z, float halfHole, float halfWidth) {
            const auto width = halfWidth - halfHole;
            for (const auto side : {-1.0f, 1.0f}) {
                add(Kind::DoorJamb, {side * (halfHole + width * .5f), (low + high) * .5f, z},
                    {width, high - low, depth});
            }
        };
        jambs(FarY, FarY + head, ShellThickness, zc, farHalf, InnerX);
        jambs(0, head, ShellThickness, zc, exitHalf, InnerX);
        add(Kind::Wall, {0, (FarY + head) * .5f, zc}, {span, -FarY - head, ShellThickness});
        add(Kind::Wall, {0, (head + SlabY) * .5f, zc}, {span, SlabY - head, ShellThickness});

        const auto farTop = FarY + FarWallTopFor(farCeiling);
        constexpr float farMidZ = (Inset + CorridorFaceZ) * .5f, farDepth = Inset - CorridorFaceZ;
        jambs(FarY, farTop, farDepth, farMidZ, farHalf, Half - WallHalf);
        add(Kind::DoorJamb, {0, (FarY + head + farTop) * .5f, farMidZ}, {2.0f * farHalf, farTop - FarY - head, farDepth});

        constexpr float shaftEndZ = 2.0f * MapConstants::CellSizeMeters;
        add(Kind::Slab, {0, SlabY + SlabThickness * .5f, MapConstants::CellSizeMeters}, {span, SlabThickness, length});
        add(Kind::Landing, {0, FarY - SlabThickness * .5f, (CorridorFaceZ + shaftEndZ) * .5f},
            {2.0f * Half, SlabThickness, shaftEndZ - CorridorFaceZ});
        add(Kind::Landing, {0, -.125f, (CorridorFaceZ + ExitEdgeZ) * .5f}, {span, .25f, ExitEdgeZ - CorridorFaceZ});
        add(Kind::Landing, {0, TurnY - .125f, (TurnEdgeZ + FarWallZ) * .5f}, {span, .25f, FarWallZ - TurnEdgeZ});

        for (const auto flight : Flights) {
            const auto ramp = Ramp(flight);
            boxes.push_back(ramp);
            const auto guardLength = StairPoint{0, 2.62f * Rise / Going, 2.62f}.Length();
            boxes.push_back({Kind::Guard,
                flight.top + StairPoint{-flight.direction * FlightHalf, -1.25f * Rise / Going + .55f, flight.direction * 1.25f},
                {.05f, 1.1f, guardLength}, ramp.forward, ramp.up});
        }
        constexpr float landingGuard = InnerX - (FlightX - FlightHalf);
        add(Kind::Guard, {-InnerX + landingGuard * .5f, .55f, ExitEdgeZ - .035f}, {landingGuard, 1.1f, .05f});
        add(Kind::Guard, {0, TurnY + .55f, TurnEdgeZ + .035f}, {2.0f * WellHalf, 1.1f, .05f});
        add(Kind::Headroom, {0, FarY + .475f, 3.72f}, {span, .95f, .06f});

        constexpr float riserX = InnerX - .09f, riserZ = .80f;
        for (const auto floorY : {0.0f, FarY}) {
            add(Kind::HoseStation, {riserX - .13f, floorY + 1.2f, riserZ}, {.46f, 1.24f, .19f});
        }
        add(Kind::Riser, {riserX, (FarY + SlabY) * .5f, riserZ}, {.13f, SlabY - FarY, .13f});
        return boxes;
    }

    // The temporary blocker begins when the old EXIT is asked to seal.
    static constexpr StairBox ReentryBlocker() {
        return {StairColliderKind::DoorJamb, {0, 1.1f, .125f}, {DoorWidth + .2f, 2.2f, .05f}};
    }
};

struct WalkableStairExit final {
    GridCoord front, exit, turn;
    CellRect area;
    bool deadEnd = false;

    constexpr StairPoint EntranceAnchor() const {
        constexpr auto cellSize = MapConstants::CellSizeMeters;
        return {(exit.x + .5f) * cellSize, 0, exit.y * cellSize};
    }

    // This area remains reserved while the shell serves the next floor.
    constexpr GridCoord NextDoor() const { return area.h == 2 ? front : turn; }
    constexpr GridCoord NextOnwardCell() const { return area.h == 2 ? GridCoord{front.x, front.y - 1} : GridCoord{turn.x, turn.y + 1}; }
};

enum class StairExitFailure : std::uint8_t { None, Layout, CellsFit, ChunkConnectivity };

namespace stair_floor_detail {

inline constexpr auto N = MapConstants::ChunkCells;
inline constexpr auto LeadsOnCells = 150;
inline constexpr std::array<GridCoord, 4> Steps{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

struct CoordLess final {
    bool operator()(GridCoord a, GridCoord b) const { return a.y < b.y || (a.y == b.y && a.x < b.x); }
};

inline GridCoord Add(GridCoord a, GridCoord b) { return {a.x + b.x, a.y + b.y}; }
inline bool Walkable(EdgeKind kind) { return kind != EdgeKind::Wall && kind != EdgeKind::Window; }

struct Chunks final {
    MapGenerator& generator;
    const MapCarve* carve;
    std::int32_t tier;
    std::map<GridCoord, ChunkSnapshot, CoordLess> chunks;
    const PlanningChunkRecords* records = nullptr;
    PlanningZoneVisits* visits = nullptr;

    ZoneInfo ZoneOf(GridCoord cell) { return PlanningZoneOf(generator, cell, tier, visits); }

    const ChunkSnapshot& Get(GridCoord coord) {
        const auto found = chunks.find(coord);
        if (found != chunks.end()) return found->second;
        std::int32_t revision = 0, generationTier = tier;
        if (records) {
            const auto previous = records->find(coord);
            if (previous != records->end()) {
                revision = previous->second.revision;
                if (previous->second.tier > 0) generationTier = previous->second.tier;
            }
        }
        if (visits) visits->ReadChunk(generator, coord, generationTier);
        auto chunk = generator.Generate(coord, revision, generationTier);
        if (carve) carve->Apply(generator, chunk);
        return chunks.emplace(coord, std::move(chunk)).first->second;
    }

    EdgeKind Edge(GridCoord a, GridCoord b) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto coord = MapGenerator::ChunkOf(a);
        const auto origin = MapGenerator::Cell(coord, 0, 0);
        const auto i = LocalIndex(a.x - origin.x, a.y - origin.y);
        const auto& chunk = Get(coord);
        return a.x < b.x ? chunk.east[i] : chunk.north[i];
    }

    bool KeyCell(GridCoord cell) {
        const auto& home = Get(ZoneOf(cell).id);
        return home.hasKey && (home.keyCell == cell || home.keySiteCell == cell);
    }
};

inline bool ExitCellsFit(Chunks& chunks, CellRect reserved, GridCoord exit, std::int32_t height) {
    const auto turn = Add(exit, {0, height - 1});
    const CellRect ring{reserved.x - 1, reserved.y - 1, reserved.w + 2, reserved.h + 2};
    if (reserved.w > 0 && reserved.h > 0 && (ring.Contains(exit.x, exit.y) || ring.Contains(turn.x, turn.y))) return false;
    const auto coord = MapGenerator::ChunkOf(exit);
    const auto origin = MapGenerator::Cell(coord, 0, 0);
    const auto i = exit.x - origin.x, j = exit.y - origin.y;
    if (i < 1 || i > N - 2 || j < 1 || j > N - height - 1) return false;
    const auto& chunk = chunks.Get(coord);
    for (const auto room : chunk.rooms) {
        if (room.Contains(i, j) || room.Contains(i, j + height - 1)) return false;
    }
    for (auto dj = 0; dj <= height; ++dj) {
        const auto k = i + (j + dj) * (N + 1);
        if (chunk.pillar[k] || chunk.pillar[k + 1]) return false;
    }
    return !chunks.KeyCell(exit) && !chunks.KeyCell(turn);
}

inline bool KeepsChunkWhole(Chunks& chunks, CellRect reserved, const WalkableStairExit& exit) {
    const auto coord = MapGenerator::ChunkOf(exit.exit);
    const auto pair = exit.area.h == 2;
    if (MapGenerator::ChunkOf(exit.front) != coord || (pair && MapGenerator::ChunkOf(exit.turn) != coord)) return false;
    const auto origin = MapGenerator::Cell(coord, 0, 0);
    const auto index = [&](GridCoord c) { return LocalIndex(c.x - origin.x, c.y - origin.y); };
    const auto reach = [&](bool avoid) {
        std::array<bool, MapConstants::CellsPerChunk> seen{};
        std::vector<GridCoord> stack{exit.front};
        seen[index(exit.front)] = true;
        while (!stack.empty()) {
            const auto cell = stack.back();
            stack.pop_back();
            for (const auto step : Steps) {
                const auto next = Add(cell, step);
                if (MapGenerator::ChunkOf(next) != coord || seen[index(next)]
                    || reserved.Contains(next.x, next.y) || (avoid && (next == exit.exit || (pair && next == exit.turn)))
                    || chunks.Edge(cell, next) == EdgeKind::Wall) continue;
                seen[index(next)] = true;
                stack.push_back(next);
            }
        }
        return seen;
    };
    const auto withPair = reach(false);
    if (!withPair[index(exit.exit)]) return false;
    const auto withoutPair = reach(true);
    for (std::size_t i = 0; i < withPair.size(); ++i) {
        if (i == static_cast<std::size_t>(index(exit.exit)) || (pair && i == static_cast<std::size_t>(index(exit.turn)))) continue;
        if (withPair[i] && !withoutPair[i]) return false;
    }
    return true;
}

inline bool ExitDeadEnd(Chunks& chunks, const WalkableStairExit& exit) {
    const auto pair = exit.area.h == 2;
    for (const auto side : {-1, 1}) {
        if (chunks.Edge(exit.exit, Add(exit.exit, {side, 0})) != EdgeKind::Wall
            || (pair && chunks.Edge(exit.turn, Add(exit.turn, {side, 0})) != EdgeKind::Wall)) return false;
    }
    const auto last = pair ? exit.turn : exit.exit;
    return chunks.Edge(last, Add(last, {0, 1})) == EdgeKind::Wall;
}

inline bool LeadsIntoMaze(Chunks& chunks, GridCoord door, CellRect area) {
    const auto ahead = Add(door, {0, -1});
    if (!Walkable(chunks.Edge(door, ahead))) return false;
    std::set<GridCoord, CoordLess> seen{ahead, door};
    std::queue<GridCoord> queue;
    queue.push(ahead);
    while (!queue.empty()) {
        const auto cell = queue.front();
        queue.pop();
        for (const auto step : Steps) {
            const auto next = Add(cell, step);
            if (seen.count(next) || area.Contains(next.x, next.y) || !Walkable(chunks.Edge(cell, next))) continue;
            seen.insert(next);
            if (seen.size() >= LeadsOnCells) return true;
            queue.push(next);
        }
    }
    return false;
}

}  // namespace stair_floor_detail

// FrontRoomsExitPlanner.StairFromStartGroup evaluates the actual carved map.
// An unusable pair keeps the authored single-cell vestibule at the same EXIT.
inline std::optional<WalkableStairExit> PlanWalkableStairExit(const MapGenerator& generator, const StartGroupPlan& plan,
                                                            StairExitFailure* failure = nullptr,
                                                            PlanningZoneVisits* visits = nullptr) {
    using namespace stair_floor_detail;
    if (failure) *failure = StairExitFailure::None;
    const auto x = plan.layout.exit;
    if (plan.layout.front != Add(x, {0, -1})) {
        if (failure) *failure = StairExitFailure::Layout;
        return {};
    }
    WalkableStairExit result{plan.layout.front, x, Add(x, {0, 1}), {x.x, x.y, 1, 2}, false};
    auto probe = generator;
    plan.carve.InstallBorders(probe);
    Chunks chunks{probe, &plan.carve, 1, {}, nullptr, visits};
    if (!ExitCellsFit(chunks, plan.layout.strip, result.exit, result.area.h)) {
        if (failure) *failure = StairExitFailure::CellsFit;
        return {};
    }
    if (!KeepsChunkWhole(chunks, plan.layout.strip, result)) {
        if (failure) *failure = StairExitFailure::ChunkConnectivity;
        return {};
    }
    result.deadEnd = ExitDeadEnd(chunks, result);
    return result;
}

struct StairFloorSeedPlan final {
    std::int32_t seed = 0, tries = 0;
    bool standard = false, leadsOn = false, placardEast = false;
};

constexpr std::int32_t StairFloorSeed(std::int32_t runSeed, std::int32_t floor, std::int32_t attempt) {
    // C# unchecked conversion reinterprets all 32 bits, even when the seed is negative.
    const auto value = MapHash::Hash(runSeed, floor, attempt, 79);
    const auto signedValue = static_cast<std::int64_t>(value) - (value > INT32_MAX ? INT64_C(4294967296) : 0);
    return static_cast<std::int32_t>(signedValue);
}

inline StairFloorSeedPlan PlanStairFloorSeed(MapSettings settings, const std::vector<RoomModuleData>& modules,
                                            std::int32_t runSeed, std::int32_t floor, GridCoord exit, std::int32_t tier) {
    using namespace stair_floor_detail;
    constexpr auto SeedTries = 256;
    const auto door = Add(exit, {0, -1});
    const CellRect area{exit.x, exit.y, 1, 2};
    std::optional<StairFloorSeedPlan> standardOnly, nonStandard;
    for (auto k = 0; k < SeedTries; ++k) {
        const auto seed = StairFloorSeed(runSeed, floor, k);
        settings.seed = seed;
        MapGenerator probe(settings, modules);
        const auto zone = probe.ZoneOf(door);
        const auto standard = zone.height == ZoneHeight::Standard && zone.theme == ZoneTheme::Level0;
        if (!standard && (nonStandard || standardOnly)) continue;
        Chunks chunks{probe, nullptr, std::max(tier, 1), {}};
        if (!LeadsIntoMaze(chunks, door, area) || chunks.KeyCell(exit) || chunks.KeyCell(Add(exit, {0, 1}))) continue;
        const auto east = Add(door, {1, 0});
        const auto placard = standard && chunks.Edge(door, east) == EdgeKind::Open
            && chunks.Edge(east, Add(east, {0, 1})) == EdgeKind::Wall;
        const StairFloorSeedPlan result{seed, k + 1, standard, true, placard};
        if (placard) return result;
        if (!standard) nonStandard = result;
        else if (!standardOnly) standardOnly = result;
    }
    if (standardOnly) return *standardOnly;
    if (nonStandard) return *nonStandard;
    return {StairFloorSeed(runSeed, floor, 0), SeedTries, false, false, false};
}

// Door actions, streaming readiness and game-state eligibility come from the
// engine. The phase clock and spatial gates mirror the Unity walkable route.
enum class StairPhase : std::uint8_t {
    Approaching, Sealing, Walking, ChangingFloor, AwaitingFarDoor, FarDoorOpen,
    ClosingFarDoor, FarDoorShut, Complete, SealRefused,
};
enum class StairEvent : std::uint8_t {
    None, ChangeFloor, HoldFarDoor, OpenFarDoor, CloseFarDoor, FarDoorShut, ReleaseStartArea,
};

class WalkableStairTransition final {
public:
    static constexpr float LatchToChange = .3f, ReadyHoldLimit = 3.0f, FarArrivalProgress = .9f;
    static constexpr float ShutDistance = 4.0f, LatchTimeout = 4.0f;

    StairPhase Phase() const { return phase_; }
    bool LeftStartArea() const { return leftStart_; }
    bool FarDoorOpenedLate() const { return openedLate_; }

    // The caller's gameplayAllowsSeal covers play phase, sessions that forbid
    // the EXIT, close-ups, motion captures and the Relay's safe-door beat.
    bool CanSeal(bool gameplayAllowsSeal, bool inExitArea, float exitDepth, float catchDistance) const {
        return phase_ == StairPhase::Approaching && gameplayAllowsSeal && inExitArea
            && exitDepth >= std::max(WalkableStairGeometry::SealDepth, catchDistance + .1f);
    }

    void OnSealRequested(bool accepted) {
        if (phase_ != StairPhase::Approaching) return;
        phase_ = accepted ? StairPhase::Sealing : StairPhase::SealRefused;
    }

    void OnExitLatched() {
        if (phase_ != StairPhase::Sealing) return;
        phase_ = StairPhase::Walking;
        elapsed_ = 0.0f;
    }

    StairEvent TickExit(float dt, bool inExitArea) {
        if (phase_ != StairPhase::Walking) return StairEvent::None;
        elapsed_ += std::max(dt, 0.0f);
        if (elapsed_ < LatchToChange || !inExitArea) return StairEvent::None;
        phase_ = StairPhase::ChangingFloor;
        return StairEvent::ChangeFloor;
    }

    void OnFloorStarted() {
        if (phase_ != StairPhase::ChangingFloor) return;
        phase_ = StairPhase::AwaitingFarDoor;
        elapsed_ = 0.0f;
    }

    void OnFarDoorLatched() {
        if (phase_ == StairPhase::ClosingFarDoor) farLatched_ = true;
    }

    StairEvent TickStart(float dt, StairPoint feetInShell, bool inStartArea, bool mapReady, bool startAreaBuilt) {
        using Geometry = WalkableStairGeometry;
        if (phase_ < StairPhase::AwaitingFarDoor || phase_ >= StairPhase::Complete) return StairEvent::None;
        elapsed_ += std::max(dt, 0.0f);
        leftStart_ |= !inStartArea;

        if (phase_ == StairPhase::AwaitingFarDoor) {
            if (!arrived_) {
                if (!Geometry::OnFarLanding(feetInShell) && Geometry::PathProgress(feetInShell) < FarArrivalProgress) return StairEvent::None;
                arrived_ = true;
                elapsed_ = 0.0f;
            }
            if (!mapReady && elapsed_ <= ReadyHoldLimit) {
                if (held_) return StairEvent::None;
                held_ = true;
                return StairEvent::HoldFarDoor;
            }
            phase_ = StairPhase::FarDoorOpen;
            openedLate_ = !mapReady;
            return StairEvent::OpenFarDoor;
        }
        if (phase_ == StairPhase::FarDoorOpen) {
            const auto flatDistanceSquared = feetInShell.x * feetInShell.x + feetInShell.z * feetInShell.z;
            if (inStartArea || flatDistanceSquared < ShutDistance * ShutDistance) return StairEvent::None;
            phase_ = StairPhase::ClosingFarDoor;
            elapsed_ = 0.0f;
            return StairEvent::CloseFarDoor;
        }
        if (phase_ == StairPhase::ClosingFarDoor) {
            if (!farLatched_ && elapsed_ <= LatchTimeout) return StairEvent::None;
            phase_ = StairPhase::FarDoorShut;
            return StairEvent::FarDoorShut;
        }
        if (startAreaBuilt) return StairEvent::None;
        phase_ = StairPhase::Complete;
        return StairEvent::ReleaseStartArea;
    }

private:
    StairPhase phase_ = StairPhase::Approaching;
    float elapsed_ = 0.0f;
    bool arrived_ = false, held_ = false, farLatched_ = false, leftStart_ = false, openedLate_ = false;
};

}  // namespace frontrooms::migration
