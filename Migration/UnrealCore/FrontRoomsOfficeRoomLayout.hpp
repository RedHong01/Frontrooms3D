#pragma once

#include "FrontRoomsOfficeDressing.hpp"
#include "FrontRoomsOfficeOccupancy.hpp"

#include <array>
#include <optional>

namespace frontrooms::migration {

enum class OfficeWallUnit : std::uint8_t { InteriorWindow, Vending, Cooler, Copier, Filing, Count };
enum class OfficeWall : std::uint8_t { South, North, West, East };

struct OfficeWallKit final {
    float halfWidth = 0.f, depth = 0.f, height = 0.f, meshWidth = 0.f;
};

struct OfficeRoomKits final {
    OfficeKitProfile stations;
    std::optional<float> deskWidth;
    std::array<std::optional<OfficeWallKit>, static_cast<std::size_t>(OfficeWallUnit::Count)> wallUnits;
    bool hasTallSpine = false;
};

struct OfficePlacedRun final {
    std::int32_t node = -1;
    OfficeRunShape shape;
    RoomFurnishingRect footprint{};
    std::optional<OfficeWall> wall;
    float wallStart = 0.f, wallEnd = 0.f;
    bool alongX = false;
};

struct OfficeRoomLayout final {
    OfficeDressPlan dressing;
    std::vector<OfficePlacedRun> runs;
    std::size_t separatedEntrances = 0;
    std::uint32_t nextRandomState = 0;
};

namespace office_layout_detail {

inline constexpr float PostWidth = .064f, MapWall = .16f, MapCell = MapConstants::CellSizeMeters;
inline constexpr std::string_view WallAssets[] = {
    "Kit_InteriorWindow", "Kit_VendingMachine", "Kit_WaterCooler", "Kit_Copier", "Kit_FilingCabinet"
};

struct Point {
    float x = 0.f, z = 0.f;
    Point operator+(Point p) const { return {x + p.x, z + p.z}; }
    Point operator-(Point p) const { return {x - p.x, z - p.z}; }
    Point operator*(float k) const { return {x * k, z * k}; }
};

inline Rect Footprint(Point centre, Point along, Point in, float halfAlong, float halfIn) {
    const auto x = std::abs(along.x) * halfAlong + std::abs(in.x) * halfIn;
    const auto z = std::abs(along.z) * halfAlong + std::abs(in.z) * halfIn;
    return {centre.x - x, centre.z - z, x * 2.f, z * 2.f};
}

struct Side {
    Point a, b, inward;
    float yaw = 0.f;
    OfficeWall wall;
    float Length() const {
        const auto d = b - a;
        return std::sqrt(d.x * d.x + d.z * d.z);
    }
    Point Along() const {
        const auto length = std::max(Length(), .0001f);
        const auto delta = b - a;
        return {delta.x / length, delta.z / length};
    }
};

inline std::array<Side, 4> Sides(Rect f) {
    return {{{{f.x, f.z}, {f.MaxX(), f.z}, {0.f, 1.f}, 0.f, OfficeWall::South},
        {{f.MaxX(), f.MaxZ()}, {f.x, f.MaxZ()}, {0.f, -1.f}, 180.f, OfficeWall::North},
        {{f.x, f.MaxZ()}, {f.x, f.z}, {1.f, 0.f}, 90.f, OfficeWall::West},
        {{f.MaxX(), f.z}, {f.MaxX(), f.MaxZ()}, {-1.f, 0.f}, -90.f, OfficeWall::East}}};
}

template <class List>
void Shuffle(OfficeDressRandom& rng, List& list) {
    for (auto i = static_cast<std::int32_t>(list.size()) - 1; i > 0; --i)
        std::swap(list[i], list[rng.Range(0, i + 1)]);
}

inline std::vector<Rect> Clip(std::span<const RoomFurnishingRect> clear, Rect floor) {
    std::vector<Rect> clipped;
    for (auto r : clear) {
        const auto source = Rect::From(r);
        auto overlap = Rect::FromBounds(std::max(source.x, floor.x), std::max(source.z, floor.z),
            std::min(source.MaxX(), floor.MaxX()), std::min(source.MaxZ(), floor.MaxZ()));
        if (overlap.w > .05f && overlap.d > .05f) clipped.push_back(overlap);
    }
    return clipped;
}

inline bool Commit(Occupancy& occupied, std::span<const Rect> clear, Rect footprint, Rect service, bool hard = false) {
    if (!occupied.TryTake(footprint, clear)) return false;
    if (hard) occupied.ReserveHard(service);
    else occupied.Reserve(service);
    return true;
}

struct WallSpot { Side side; Point base; };

inline bool WallAt(OfficeDressPlan& out, OfficeWallUnit unit, const OfficeWallKit& kit, const Side& side,
                   Point base, float ceiling, Occupancy& occupied, std::span<const Rect> clear) {
    const auto width = kit.halfWidth, depth = kit.depth;
    const bool window = unit == OfficeWallUnit::InteriorWindow;
    const Point centre = base + side.inward * (window ? depth * .5f - .02f : depth * .5f + .03f);
    const auto along = side.Along();
    const auto foot = Footprint(centre, along, side.inward, width, std::max(depth * .5f, .06f));
    const auto service = window ? foot : Footprint(centre + side.inward * (depth * .5f + .25f),
        along, side.inward, width, .25f);
    if (!occupied.Inside(foot) || !occupied.Free(window ? foot : Union(foot, service)) ||
        Touches(clear, Expand(foot, window ? .5f : .1f))) return false;
    if (window) occupied.ReserveHard(foot);
    else if (!Commit(occupied, clear, foot, service, true)) return false;
    const float y = window ? std::min(.90f, ceiling - kit.height - .25f) : 0.f;
    out.Add({-1, OfficeNodeKind::Kit, WallAssets[static_cast<std::size_t>(unit)], {},
        {centre.x, y, centre.z}, side.yaw, !window, OfficeArtHook::OccludeWallOutlets});
    return true;
}

inline std::optional<WallSpot> PlaceOnWall(OfficeDressPlan& out, OfficeWallUnit unit,
    const OfficeRoomKits& kits, OfficeDressRandom& rng, Occupancy& occupied, std::span<const Rect> clear,
    const std::array<Side, 4>& sides, int start, Rect floor, float ceiling) {
    const auto& kit = kits.wallUnits[static_cast<std::size_t>(unit)];
    if (!kit) return {};
    const float width = kit->halfWidth;
    const auto nx = std::nearbyint((floor.w + MapWall) / MapCell);
    const auto nz = std::nearbyint((floor.d + MapWall) / MapCell);
    const bool lattice = nx >= 1.f && nz >= 1.f &&
        std::abs(nx * MapCell - MapWall - floor.w) < .06f && std::abs(nz * MapCell - MapWall - floor.d) < .06f;

    for (int s = 0; s < static_cast<int>(sides.size()); ++s) {
        const auto& side = sides[(start + s) % sides.size()];
        const auto length = side.Length();
        if (length < width * 2.f + .4f) continue;
        std::vector<float> positions;
        if (unit == OfficeWallUnit::InteriorWindow && lattice) {
            const auto delta = side.a - Point{floor.x - MapWall * .5f, floor.z - MapWall * .5f};
            const auto along = side.Along();
            const auto shift = delta.x * along.x + delta.z * along.z;
            for (int i = 0; i < 8; ++i) {
                const auto t = MapCell * (i + .5f) - shift;
                if (t > width + .1f && t < length - width - .1f) positions.push_back(t);
            }
        } else {
            for (int i = 0; i < 8; ++i) positions.push_back(rng.Range(width + .2f, length - width - .2f));
        }
        Shuffle(rng, positions);
        for (const auto t : positions) {
            const auto base = side.a + side.Along() * t;
            if (WallAt(out, unit, *kit, side, base, ceiling, occupied, clear)) return WallSpot{side, base};
        }
    }
    return {};
}

inline void WallUnits(OfficeDressPlan& out, Rect floor, float ceiling, const OfficeRoomKits& kits,
                      OfficeDressRandom& rng, Occupancy& occupied, std::span<const Rect> clear,
                      const std::array<Side, 4>& sides) {
    const auto area = floor.w * floor.d;
    std::vector<OfficeWallUnit> wishes;
    if (ceiling >= 2.6f && rng.Chance(.5f)) wishes.push_back(OfficeWallUnit::InteriorWindow);
    if (rng.Chance(area > 60.f ? .7f : .3f)) wishes.push_back(OfficeWallUnit::Vending);
    if (rng.Chance(.65f)) wishes.push_back(OfficeWallUnit::Cooler);
    if (rng.Chance(area > 50.f ? .6f : .25f)) wishes.push_back(OfficeWallUnit::Copier);
    const auto filingRun = area > 40.f ? rng.Range(2, 5) : rng.Range(0, 3);
    int side = 0;
    for (const auto unit : wishes) {
        const auto placed = PlaceOnWall(out, unit, kits, rng, occupied, clear, sides, side, floor, ceiling);
        side += placed ? rng.Range(0, 2) : 1;
    }
    const auto& filing = kits.wallUnits[static_cast<std::size_t>(OfficeWallUnit::Filing)];
    if (filingRun <= 0 || !filing) return;
    const auto first = PlaceOnWall(out, OfficeWallUnit::Filing, kits, rng, occupied, clear, sides, side + 1, floor, ceiling);
    if (!first) return;
    const auto width = filing->meshWidth + .01f;
    for (int i = 1; i < filingRun; ++i) {
        const auto base = first->base + first->side.Along() * width * static_cast<float>(i);
        if (!WallAt(out, OfficeWallUnit::Filing, *filing, first->side, base, ceiling, occupied, clear)) break;
    }
}

inline bool LaneClear(std::span<const Rect> runs, Rect candidate) {
    return std::none_of(runs.begin(), runs.end(), [candidate](auto run) {
        const auto lane = Expand(run, Aisle);
        // Unity Rect stores float origins and sizes. Its Mono overlap comparison
        // retains the endpoint sum past a float rounding boundary.
        return static_cast<double>(lane.x) < static_cast<double>(candidate.x) + candidate.w
            && static_cast<double>(lane.x) + lane.w > candidate.x
            && static_cast<double>(lane.z) < static_cast<double>(candidate.z) + candidate.d
            && static_cast<double>(lane.z) + lane.d > candidate.z;
    });
}

inline void WallRows(OfficeRoomLayout& out, const OfficeRoomKits& kits, OfficeDressRandom& rng,
                      Occupancy& occupied, std::span<const Rect> clear, const std::array<Side, 4>& sides,
                      std::vector<Rect>& runs, int maximum, float width, float depth, std::uint32_t chairs) {
    int made = 0;
    for (const auto& side : sides) {
        if (made >= maximum) break;
        const auto length = side.Length();
        const int fit = int(std::floor((length - 1.2f) / width));
        if (fit < 1) continue;
        const int count = std::min(fit, rng.Range(1, 4));
        const auto span = count * width;
        const auto along = side.Along();
        for (int attempt = 0; attempt < 6; ++attempt) {
            const auto t = rng.Range(.6f + span * .5f, length - .6f - span * .5f);
            const auto mid = side.a + along * t;
            const auto centre = mid + side.inward * (depth * .5f);
            const auto footprint = Footprint(centre, along, side.inward, span * .5f + .05f, depth * .5f);
            const auto aisle = Footprint(centre + side.inward * (depth * .5f + .5f), along, side.inward, span * .5f, .5f);
            if (!occupied.Free(Union(footprint, aisle)) || Touches(clear, footprint) || !LaneClear(runs, footprint)) continue;
            if (!Commit(occupied, clear, footprint, aisle)) continue;
            const auto origin = mid + side.inward * .045f;
            const auto node = out.dressing.Add({-1, OfficeNodeKind::Group, "cubicle row", {},
                {origin.x, 0.f, origin.z}, side.yaw, false});
            const OfficeRunShape shape{count, 1, width, depth, true, false};
            runs.push_back(footprint);
            out.runs.push_back({node, shape, footprint.Bounds(), side.wall, t - span * .5f, t + span * .5f, along.x != 0.f});
            AppendOfficeRun(out.dressing, node, shape, rng, chairs, kits.stations);
            ++made;
            break;
        }
    }
}

inline bool TryPod(OfficeRoomLayout& out, const OfficeRoomKits& kits, OfficeDressRandom& rng, Occupancy& occupied,
                   std::span<const Rect> clear, std::vector<Rect>& runs, Rect footprint, bool alongX,
                   OfficeRunShape shape, std::uint32_t chairs) {
    const auto halo = Expand(footprint, Aisle * .5f);
    if (!occupied.Free(footprint) || !occupied.FreeOfProps(halo) || !LaneClear(runs, footprint)) return false;
    if (!Commit(occupied, clear, footprint, halo)) return false;
    const auto node = out.dressing.Add({-1, OfficeNodeKind::Group, "cubicle pod", {},
        {footprint.x + footprint.w * .5f, 0.f, footprint.z + footprint.d * .5f}, alongX ? 0.f : 90.f, false});
    shape.tallSpine = rng.Chance(.15f) && kits.hasTallSpine;
    runs.push_back(footprint);
    out.runs.push_back({node, shape, footprint.Bounds(), {}, 0.f, 0.f, alongX});
    AppendOfficeRun(out.dressing, node, shape, rng, chairs, kits.stations);
    return true;
}

inline void Pods(OfficeRoomLayout& out, Rect floor, const OfficeRoomKits& kits, OfficeDressRandom& rng,
                 Occupancy& occupied, std::span<const Rect> clear, std::vector<Rect>& runs,
                 float width, float depth, std::uint32_t chairs) {
    const bool alongX = floor.w >= floor.d;
    const auto longLen = alongX ? floor.w : floor.d, shortLen = alongX ? floor.d : floor.w;
    const int rows = shortLen >= 2.f * depth + 2.1f + Aisle ? 2 : 1;
    const int cols = longLen >= 2.f * width + 2.1f ? 2 : 1;
    const auto podLong = cols * width + PostWidth, podShort = rows * depth + .07f;
    const int longBays = std::max(0, int(std::floor((longLen - 2.1f + Aisle) / (podLong + Aisle))));
    const int shortBays = std::max(0, int(std::floor((shortLen - 2.1f + Aisle) / (podShort + Aisle))));
    int made = 0;
    if (longBays > 0 && shortBays > 0) {
        const auto startLong = (longLen - (longBays * podLong + (longBays - 1) * Aisle)) * .5f;
        const auto startShort = (shortLen - (shortBays * podShort + (shortBays - 1) * Aisle)) * .5f;
        for (int i = 0; i < longBays; ++i) {
            for (int j = 0; j < shortBays; ++j) {
                if (rng.Chance(.08f)) continue;
                // Unity rounds each bay offset to float after the multiply and add.
                const auto a = static_cast<float>(static_cast<double>(startLong) + i * (static_cast<double>(podLong) + Aisle));
                const auto b = static_cast<float>(static_cast<double>(startShort) + j * (static_cast<double>(podShort) + Aisle));
                for (const int c : {cols, 1}) {
                    const auto span = c * width + PostWidth;
                    const auto offset = a + (podLong - span) * .5f;
                    const auto rect = alongX ? Rect{floor.x + offset, floor.z + b, span, podShort} :
                        Rect{floor.x + b, floor.z + offset, podShort, span};
                    if (TryPod(out, kits, rng, occupied, clear, runs, rect, alongX, {c, rows, width, depth}, chairs)) {
                        ++made;
                        break;
                    }
                }
            }
        }
    }
    if (made > 0) return;

    const auto Snap = [](float value) { return std::nearbyint(value / Cell) * Cell; };
    for (int attempt = 0; attempt < 40 && made < 4; ++attempt) {
        const int c = rng.Range(1, 3);
        const int r = rng.Chance(.7f) ? 2 : 1;
        const bool axis = rng.Chance(alongX ? .75f : .25f);
        const auto pw = c * width + PostWidth, pd = r * depth + .07f;
        const auto w = axis ? pw : pd, d = axis ? pd : pw;
        const auto xMin = floor.x + 1.05f, zMin = floor.z + 1.05f;
        const auto xMax = floor.MaxX() - 1.05f - w, zMax = floor.MaxZ() - 1.05f - d;
        if (xMax < xMin || zMax < zMin) continue;
        const auto x = Snap(rng.Range(xMin, xMax));
        const auto z = Snap(rng.Range(zMin, zMax));
        if (TryPod(out, kits, rng, occupied, clear, runs, {x, z, w, d}, axis, {c, r, width, depth}, chairs)) ++made;
    }
}

// The live maze supplies the columns as existing obstacles. The office
// look-dev path owns its columns and uses a different entry point in Unity.
template <class LatePass>
OfficeRoomLayout SolveOfficeRoom(const RoomFurnishingPlan& room, const OfficeRoomKits& kits, LatePass late) {
    OfficeRoomLayout out;
    if (!room.eligible || room.kind != RoomFillKind::Office) return out;
    const auto floor = Rect::From(room.floor);
    if (floor.w <= 0.f || floor.d <= 0.f) return out;
    OfficeDressRandom rng(room.seed);
    const auto chairs = MapHash::Mix(std::uint32_t(room.seed));
    Occupancy occupied(floor);
    const auto entrances = Clip(room.keepClear, floor);
    for (const auto entrance : entrances) occupied.ReserveHard(Expand(entrance, .25f));
    for (const auto obstacle : room.obstacles) {
        const auto rect = Rect::From(obstacle);
        occupied.TakeObstacle(rect);
        occupied.ReserveHard(Expand(rect, .45f));
    }
    const auto clear = occupied.Joined(entrances);
    out.separatedEntrances = entrances.size() - clear.size();
    auto sides = Sides(floor);
    Shuffle(rng, sides);
    WallUnits(out.dressing, floor, room.ceiling, kits, rng, occupied, clear, sides);
    std::vector<Rect> runs;
    if (kits.deskWidth) {
        const auto width = std::max(1.5f, *kits.deskWidth) + PostWidth;
        const auto depth = std::max(.75f, kits.stations.deskDepth) + .94f;
        const bool narrow = std::min(floor.w, floor.d) < 7.f;
        if (!narrow) Pods(out, floor, kits, rng, occupied, clear, runs, width, depth, chairs);
        WallRows(out, kits, rng, occupied, clear, sides, runs, narrow ? 2 : 1, width, depth, chairs);
    }
    out.nextRandomState = rng.State();
    late(out, floor, occupied, clear, sides, runs, chairs);
    return out;
}
}  // namespace office_layout_detail

inline OfficeRoomLayout PlanOfficeRoom(const RoomFurnishingPlan& room, const OfficeRoomKits& kits) {
    return office_layout_detail::SolveOfficeRoom(room, kits, [](auto&...) {});
}

}  // namespace frontrooms::migration
