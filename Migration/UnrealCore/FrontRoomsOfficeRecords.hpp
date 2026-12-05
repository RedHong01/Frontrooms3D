#pragma once

#include "FrontRoomsOfficeRecordsKits.hpp"
#include "FrontRoomsOfficeRoomLayout.hpp"

namespace frontrooms::migration {
namespace office_layout_detail {

class RecordsPlanner final {
public:
    RecordsPlanner(OfficeRoomLayout& room, Rect floor, float ceiling, Occupancy& occupied,
                   std::span<const Rect> entrances, const std::array<Side, 4>& sides,
                   std::span<const Rect> runs, const OfficeRecordsKits& kits)
        : room_(room), floor_(floor), ceiling_(ceiling), occupied_(occupied),
          entrances_(entrances), sides_(sides), runRects_(runs), kits_(kits) {}

    void Place(std::int32_t seed, std::uint32_t chairs) {
        OfficeDressRandom rng(seed ^ RecordsSeed);
        std::array<int, 4> order{0, 1, 2, 3};
        Shuffle(rng, order);
        const auto area = floor_.w * floor_.d;
        const auto maximum = area > 100.f ? 4 : area > 40.f ? 3 : 2;
        int runs = 0;
        bool drawerOut = false;
        for (const auto i : order) {
            if (runs >= maximum) break;
            OfficeDressRandom wallRng(seed ^ RecordsSeed ^ (i + 1) * 7919);
            if (!wallRng.Chance(.8f)) continue;
            if (PlaceAlongWall(sides_[i], wallRng, drawerOut)) ++runs;
        }
        StackChairs(seed, chairs);
        Screens(seed);
    }

private:
    using Asset = OfficeRecordAsset;

    static constexpr int RecordsSeed = 0x2F1A5C3;
    static constexpr float WallGap = .03f, Joint = .004f, Step = .1f, DrawerAisle = .75f, ScreenToe = .04f;

    OfficeRoomLayout& room_;
    Rect floor_;
    float ceiling_;
    Occupancy& occupied_;
    std::span<const Rect> entrances_;
    const std::array<Side, 4>& sides_;
    std::span<const Rect> runRects_;
    const OfficeRecordsKits& kits_;

    const std::optional<OfficeRecordBounds>& Info(Asset asset) const { return kits_.At(asset).bounds; }
    bool Has(Asset asset) const { return kits_.At(asset).available; }

    void Kit(Asset asset, roomMarkers::Point p, float yaw, bool colliders,
             OfficeArtHook hook = OfficeArtHook::None) {
        room_.dressing.Add({-1, OfficeNodeKind::Kit, OfficeRecordKitNames[static_cast<std::size_t>(asset)],
            {}, p, yaw, colliders, hook});
    }

    static Point Centre(const Side& side, float t, float w, float d) {
        return side.a + side.Along() * (t + w * .5f) + side.inward * (WallGap + d * .5f);
    }

    static Rect FrontBand(const Side& side, Point centre, float w, float d, float aisle, float from = 0.f) {
        const auto c = centre + side.inward * (d * .5f + from + (aisle - from) * .5f);
        return Footprint(c, side.Along(), side.inward, std::max(.05f, w * .5f - .05f),
            std::max(.005f, (aisle - from) * .5f - .005f));
    }

    bool RecordFits(const Side& side, float t, float w, float d) {
        const auto centre = Centre(side, t, w, d);
        const auto foot = Footprint(centre, side.Along(), side.inward, w * .5f, d * .5f);
        if (!occupied_.FreeForLate(foot) || Touches(entrances_, Expand(foot, .1f))) return false;
        const auto band = FrontBand(side, centre, w, d, MinAisle);
        return occupied_.Inside(band) && !occupied_.HitsProp(band, .01f);
    }

    bool PlaceRecord(const Side& side, float t, float w, float d, Asset asset, bool open, float turn = 0.f) {
        const auto centre = Centre(side, t, w, d);
        const auto along = side.Along();
        const auto foot = Footprint(centre, along, side.inward, w * .5f, d * .5f);
        if (!occupied_.FreeForLate(foot) || Touches(entrances_, Expand(foot, .1f))) return false;
        std::optional<Rect> drawer;
        if (open && Info(Asset::Lateral4Open) && Info(Asset::Lateral4)) {
            const auto reach = Info(Asset::Lateral4Open)->maxZ - Info(Asset::Lateral4)->maxZ;
            const auto box = Footprint(centre + side.inward * (d * .5f + reach * .5f), along,
                side.inward, w * .5f - .02f, reach * .5f);
            const auto left = FrontBand(side, centre, w, d, reach + DrawerAisle, reach);
            if (occupied_.Inside(left) && !occupied_.HitsProp(left, .01f) &&
                !occupied_.HitsProp(box, .005f) && !Touches(entrances_, box)) drawer = box;
        }
        const auto band = FrontBand(side, centre, w, d, MinAisle, Cell);
        if (!Commit(occupied_, entrances_, foot, band, true)) return false;
        if (drawer) occupied_.TakeObstacle(*drawer);
        const auto& info = Info(asset);
        const auto origin = centre - along * (info ? info->centreX : 0.f) - side.inward * (info ? info->centreZ : 0.f);
        Kit(drawer ? Asset::Lateral4Open : asset, {origin.x, 0.f, origin.z},
            side.yaw + turn, true, OfficeArtHook::OccludeWallOutlets);
        return true;
    }

    bool PlaceAlongWall(const Side& side, OfficeDressRandom& rng, bool& drawerOut) {
        const auto preferShelf = rng.Chance(.4f);
        const auto lateralCap = rng.Range(2, 6);
        const auto shelfCap = rng.Range(3, 9);
        for (int option = 0; option < 2; ++option) {
            const bool shelf = (option == 0) == preferShelf;
            const auto& info = Info(shelf ? Asset::OpenShelf : Asset::Lateral4);
            if (!info || ceiling_ < info->height + (shelf ? .35f : .30f)) continue;
            const auto w = info->halfWidth * 2.f, d = info->depth;
            const auto length = side.Length();
            float bestT = -1.f;
            int bestCount = 0;
            bool wasFit = false;
            for (float t = .02f; t <= length - w - .02f; t += Step) {
                const auto fit = RecordFits(side, t, w, d);
                if (fit && !wasFit) {
                    int count = 1;
                    const auto cap = shelf ? shelfCap : lateralCap;
                    while (count < cap && t + (count + 1) * (w + Joint) - Joint <= length - .02f &&
                           RecordFits(side, t + count * (w + Joint), w, d)) ++count;
                    if (count > bestCount || (count == bestCount && rng.Chance(.5f))) {
                        bestCount = count;
                        bestT = t;
                    }
                }
                wasFit = fit;
            }
            if (bestCount < 2) continue;

            const int openAt = !shelf && !drawerOut && rng.Chance(.5f) ? rng.Range(0, bestCount) : -1;
            const bool counterEnd = !shelf && rng.Chance(.25f);
            bool lastGappy = false;
            float runEnd = bestT;
            int built = 0;
            for (int i = 0; i < bestCount; ++i) {
                const auto t = bestT + i * (w + Joint);
                Asset asset;
                if (shelf) {
                    lastGappy = !lastGappy && i > 0 && rng.Chance(.25f) && Has(Asset::OpenShelfGappy);
                    asset = lastGappy ? Asset::OpenShelfGappy : Asset::OpenShelf;
                } else if (counterEnd && i == bestCount - 1 && Has(Asset::Lateral2)) {
                    asset = Asset::Lateral2;
                } else {
                    asset = rng.Chance(.25f) && Has(Asset::Lateral5) ? Asset::Lateral5 : Asset::Lateral4;
                }
                const bool open = i == openAt && Has(Asset::Lateral4Open);
                if (!PlaceRecord(side, t, w, d, asset, open)) break;
                if (open) drawerOut = true;
                else TopCartons(rng, side, t, w, d, asset);
                runEnd = t + w;
                ++built;
            }
            if (built == 0) continue;
            if (rng.Chance(.7f)) {
                const auto asset = rng.Chance(.4f) ? Asset::Stack5 : rng.Chance(.5f) ? Asset::Stack3 : Asset::Sagging;
                const auto turn = rng.Range(-6.f, 6.f);
                const bool atEnd = rng.Chance(.5f);
                if (!PlaceCartons(side, atEnd ? runEnd : bestT, atEnd, asset, turn))
                    PlaceCartons(side, atEnd ? bestT : runEnd, !atEnd, asset, turn);
            }
            return true;
        }
        return false;
    }

    void TopCartons(OfficeDressRandom& rng, const Side& side, float t, float w, float d, Asset asset) {
        const auto& info = Info(asset);
        if (!info) return;
        const bool shelf = asset == Asset::OpenShelf || asset == Asset::OpenShelfGappy;
        const auto roll = rng.Next();
        const auto u0 = rng.Range(-.24f, .24f);
        const auto turn0 = rng.Range(-9.f, 9.f);
        const auto u1 = rng.Range(-.24f, .24f);
        const auto turn1 = rng.Range(-9.f, 9.f);
        const auto top = shelf ? info->top.value_or(info->height) : info->height;
        const auto centre = Centre(side, t, w, d);
        const auto along = side.Along();
        if (shelf) {
            if (roll >= .22f || ceiling_ < top + .26f + .25f || !Has(Asset::Carton)) return;
            const auto p = centre + along * (u0 * .8f);
            Kit(Asset::Carton, {p.x, top, p.z}, side.yaw + 90.f + turn0 * .5f, false);
            return;
        }
        if (asset == Asset::Lateral2 && roll < .4f && Has(Asset::CartonLidOff)) {
            const auto p = centre + along * (std::clamp(u0, -.12f, 0.f) - .19f) - side.inward * .02f;
            Kit(Asset::CartonLidOff, {p.x, top, p.z}, side.yaw + turn0 * .4f, false);
            return;
        }
        if (roll >= .38f || !Has(Asset::Carton)) return;
        const bool pair = roll < .1f;
        const auto first = centre + along * (pair ? -.2f + u0 * .1f : u0) - side.inward * .02f;
        Kit(Asset::Carton, {first.x, top, first.z}, side.yaw + turn0, false);
        if (pair) {
            const auto second = centre + along * (.22f + u1 * .08f) - side.inward * .02f;
            Kit(Asset::Carton, {second.x, top, second.z}, side.yaw + turn1, false);
        }
    }

    bool PlaceCartons(const Side& side, float at, bool after, Asset asset, float turn) {
        const auto& info = Info(asset);
        if (!info) return false;
        const auto w = info->halfWidth * 2.f + .02f, d = info->depth + .02f;
        const auto t = after ? at + .08f : at - .08f - w;
        if (t < .02f || t + w > side.Length() - .02f || !RecordFits(side, t, w, d)) return false;
        return PlaceRecord(side, t, w, d, asset, false, turn);
    }

    void StackChairs(std::int32_t seed, std::uint32_t chairs) {
        OfficeDressRandom rng(seed ^ RecordsSeed ^ 0x51AC);
        const auto& stack = Info(Asset::Chairs);
        if (!rng.Chance(.6f) || !stack) return;
        auto asset = chairs < 1288490189u ? Asset::Chairs : Asset::ChairsCharcoal;
        if (rng.Chance(.12f)) asset = Asset::ChairsTeal;
        if (!Has(asset)) asset = Asset::Chairs;
        const auto start = rng.Range(0, static_cast<int>(sides_.size()));
        const auto w = stack->halfWidth * 2.f, d = stack->depth;
        for (std::size_t i = 0; i < sides_.size(); ++i) {
            const auto& side = sides_[(start + i) % sides_.size()];
            const auto t = rng.Chance(.5f) ? .06f : side.Length() - w - .06f;
            if (RecordFits(side, t, w, d) && PlaceRecord(side, t, w, d, asset, false, rng.Range(-8.f, 8.f))) break;
        }
    }

    bool CommitScreen(Asset asset, Rect box, Rect beyond, Point at, float yaw) {
        if (!occupied_.FreeForLate(box) || Touches(entrances_, Expand(box, .1f))) return false;
        if (!occupied_.Inside(beyond) || occupied_.HitsProp(beyond, .01f)) return false;
        if (!Commit(occupied_, entrances_, box, beyond, true)) return false;
        Kit(asset, {at.x, 0.f, at.z}, yaw, true);
        return true;
    }

    bool PodScreen(const OfficePlacedRun& pod, Rect r, int end, int half, Asset asset, const OfficeRecordBounds& info) {
        const auto len = info.meshWidth, feet = info.maxZ;
        const auto a0 = pod.alongX ? r.z : r.x;
        const auto a1 = pod.alongX ? r.MaxZ() : r.MaxX();
        const auto endAt = pod.alongX ? (end == 0 ? r.x : r.MaxX()) : (end == 0 ? r.z : r.MaxZ());
        const float sign = end == 0 ? -1.f : 1.f;
        const auto mid = (a0 + a1) * .5f;
        auto across = pod.shape.rows == 2 ? (half == 0 ? (a0 + mid) * .5f : (mid + a1) * .5f) : mid;
        const auto min = a0 + len * .5f - .3f, max = a1 - len * .5f + .3f;
        across = across < min ? min : across > max ? max : across;
        const auto plane = endAt + sign * (ScreenToe + feet);
        if (pod.alongX) {
            const Rect box{plane - feet, across - len * .5f, feet * 2.f, len};
            const Rect beyond{sign > 0.f ? plane + feet : plane - feet - MinAisle,
                across - len * .5f + .05f, MinAisle, len - .1f};
            return CommitScreen(asset, box, beyond, {plane, across}, sign > 0.f ? 90.f : -90.f);
        }
        const Rect box{across - len * .5f, plane - feet, len, feet * 2.f};
        const Rect beyond{across - len * .5f + .05f, sign > 0.f ? plane + feet : plane - feet - MinAisle,
            len - .1f, MinAisle};
        return CommitScreen(asset, box, beyond, {across, plane}, sign > 0.f ? 0.f : 180.f);
    }

    bool RowScreen(const OfficePlacedRun& row, int end, Asset asset, const OfficeRecordBounds& info) {
        const auto side = std::find_if(sides_.begin(), sides_.end(), [&](const auto& s) { return s.wall == *row.wall; });
        const auto len = info.meshWidth, feet = info.maxZ;
        const float sign = end == 0 ? -1.f : 1.f;
        const auto t = (end == 0 ? row.wallStart : row.wallEnd) + sign * (PostWidth * .5f + ScreenToe + feet);
        const auto along = side->Along();
        const auto c = side->a + along * t + side->inward * (.02f + len * .5f);
        const auto box = Footprint(c, along, side->inward, feet, len * .5f);
        const auto beyond = Footprint(c + along * (sign * (feet + MinAisle * .5f)),
            along, side->inward, MinAisle * .5f, len * .5f - .05f);
        const auto yaw = side->yaw + (sign > 0.f ? 90.f : -90.f);
        return CommitScreen(asset, box, beyond, c, yaw);
    }

    void Screens(std::int32_t seed) {
        const auto& low = Info(Asset::ScreenLow);
        if (!low) return;
        const auto maximum = floor_.w * floor_.d > 100.f ? 3 : 2;
        int screens = 0;
        OfficeDressRandom rng(seed ^ RecordsSeed ^ 0x5C2E);
        std::vector<int> order;
        order.reserve(room_.runs.size());
        for (std::size_t i = 0; i < room_.runs.size(); ++i) order.push_back(static_cast<int>(i));
        Shuffle(rng, order);
        for (const auto i : order) {
            if (screens >= maximum) break;
            const auto& run = room_.runs[i];
            const int first = rng.Chance(.5f) ? 0 : 1;
            for (int e = 0; e < 2 && screens < maximum; ++e) {
                if (!rng.Chance(.65f)) continue;
                const auto asset = rng.Chance(.3f) && Has(Asset::ScreenMid) ? Asset::ScreenMid : Asset::ScreenLow;
                const auto* info = Info(asset) ? &*Info(asset) : &*low;
                const auto end = (first + e) % 2;
                const auto half = rng.Chance(.5f) ? 0 : 1;
                const auto fit = run.wall ? RowScreen(run, end, asset, *info) :
                    PodScreen(run, runRects_[i], end, half, asset, *info);
                if (fit) ++screens;
            }
        }
    }
};

}  // namespace office_layout_detail

inline OfficeRoomLayout PlanOfficeRoomWithRecords(const RoomFurnishingPlan& room, const OfficeRoomKits& kits,
                                                    const OfficeRecordsKits& records, std::int32_t recordsSeed = 0) {
    return office_layout_detail::SolveOfficeRoom(room, kits,
        [&](auto& layout, auto floor, auto& occupied, const auto& entrances,
            const auto& sides, const auto& runs, auto chairs) {
            office_layout_detail::RecordsPlanner late(layout, floor, room.ceiling, occupied, entrances, sides, runs, records);
            late.Place(recordsSeed != 0 ? recordsSeed : room.seed, chairs);
        });
}

}  // namespace frontrooms::migration
