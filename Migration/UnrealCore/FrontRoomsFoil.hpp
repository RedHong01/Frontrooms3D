#pragma once

#include "FrontRoomsMapGenerator.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace frontrooms::migration {

namespace trigger_detail {

struct CoordLess final {
    bool operator()(GridCoord a, GridCoord b) const { return a.y != b.y ? a.y < b.y : a.x < b.x; }
};

inline constexpr std::array<GridCoord, 4> Cardinal{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};

inline std::int64_t Manhattan(GridCoord a, GridCoord b) {
    return std::abs(std::int64_t(a.x) - b.x) + std::abs(std::int64_t(a.y) - b.y);
}

inline std::uint64_t EdgeId(GridCoord a, GridCoord b) {
    if (b.x < a.x || b.y < a.y) std::swap(a, b);
    return MapGenerator::EdgeId(a, b.x > a.x);
}

}  // namespace trigger_detail

enum class TriggerDeviceKind : std::uint8_t { None, Run, Foil, AlarmDoor };

class TriggerDeviceBudget final {
public:
    static constexpr std::int32_t RollSalt = 0x52554e31;

    explicit TriggerDeviceBudget(std::int32_t seed, std::vector<float> zonesPerDevice = {3.f, 2.5f, 2.f, 1.75f, 1.5f})
        : seed_(seed), zonesPerDevice_(std::move(zonesPerDevice)) {}

    float ChanceAt(int tier) const {
        if (zonesPerDevice_.empty()) return 0.f;
        const float zones = zonesPerDevice_[std::min<std::size_t>(std::max(1, tier) - 1, zonesPerDevice_.size() - 1)];
        return zones > 0.f ? std::min(1.f, 1.f / zones) : 0.f;
    }

    float MaxChance() const {
        float best = 0.f;
        for (int tier = 1; tier <= static_cast<int>(zonesPerDevice_.size()); ++tier)
            best = std::max(best, ChanceAt(tier));
        return best;
    }

    float Roll(GridCoord zone) const { return MapHash::Unit(MapHash::Hash(seed_, zone.x, zone.y, RollSalt)); }
    bool HasSlot(GridCoord zone, int tier) const { return Roll(zone) < ChanceAt(tier); }

    TriggerDeviceKind HolderOf(GridCoord zone) const {
        const auto item = holders_.find(zone);
        return item != holders_.end() ? item->second : TriggerDeviceKind::None;
    }

    bool Take(GridCoord zone, TriggerDeviceKind kind) {
        if (kind == TriggerDeviceKind::None || !holders_.emplace(zone, kind).second) return false;
        ++counts_[static_cast<std::size_t>(kind)];
        return true;
    }

    std::size_t Count(TriggerDeviceKind kind) const { return counts_[static_cast<std::size_t>(kind)]; }
    std::size_t Devices() const { return holders_.size(); }

private:
    std::int32_t seed_;
    std::vector<float> zonesPerDevice_;
    std::map<GridCoord, TriggerDeviceKind, trigger_detail::CoordLess> holders_;
    std::array<std::size_t, 4> counts_{};
};

enum class FoilMiss : std::uint8_t { None, NotTall, Arrival, NoSlot, Taken, NoWindow };

struct FoilRules final {
    bool force = false;
    int minStartCells = 15;
    int minPlainPerZone = 2;
};

struct FoilCandidate final {
    GridCoord tall;
    GridCoord other;
    GridCoord neighbour;
    std::uint64_t edge = 0;
    std::uint32_t rank = 0;
    bool plain = false;
    bool excluded = false;
};

struct FoilZonePlan final {
    GridCoord zone;
    int tier = 1;
    FoilMiss miss = FoilMiss::None;
    std::vector<FoilCandidate> windows;
    int foiled = -1;
    int plain = 0;

    const FoilCandidate* Chosen() const { return foiled >= 0 ? &windows[foiled] : nullptr; }
};

struct FoilQueries final {
    std::function<int(GridCoord)> zoneTier;
    std::function<bool(GridCoord)> walled;
    std::function<bool(GridCoord)> blocked;
    std::function<bool(GridCoord, GridCoord)> calmTouches;
};

// Own one allocator per floor when that floor's foil flag is on. All device
// planners on the same floor share the trigger budget. Queries use the floor's
// existing first-visit zone tier and preserved reservations.
class FoilAllocator final {
public:
    static constexpr std::int32_t EdgeSalt = 0x464f4931;

    FoilAllocator(MapGenerator& generator, TriggerDeviceBudget& budget, FoilRules rules = {}, FoilQueries queries = {})
        : generator_(generator), budget_(budget), rules_(rules), queries_(std::move(queries)) {}

    FoilAllocator(const FoilAllocator&) = delete;
    FoilAllocator& operator=(const FoilAllocator&) = delete;

    void SetStart(GridCoord door) { start_ = door; arrival_ = generator_.ZoneOf(door).id; }
    void SetReady(bool ready) { ready_ = ready; }

    const FoilZonePlan* Plan(GridCoord zone) {
        if (const auto item = plans_.find(zone); item != plans_.end()) return &item->second;
        if (!ready_ || generator_.Zone(zone).height != ZoneHeight::Tall) return nullptr;
        FoilZonePlan plan;
        plan.zone = zone;
        if (queries_.zoneTier) plan.tier = std::max(1, queries_.zoneTier(zone));
        plan.windows = Candidates(zone);
        MarkPlain(plan);
        Decide(plan);
        const auto item = plans_.emplace(zone, std::move(plan)).first;
        decided_.push_back(&item->second);
        return &item->second;
    }

    bool IsFoiled(GridCoord a, GridCoord b) {
        if (trigger_detail::Manhattan(a, b) != 1) return false;
        const auto heightA = generator_.HeightOf(a);
        const auto heightB = generator_.HeightOf(b);
        if ((heightA == ZoneHeight::Tall) == (heightB == ZoneHeight::Tall)) return false;
        const auto* plan = Plan(generator_.ZoneOf(heightA == ZoneHeight::Tall ? a : b).id);
        const auto* choice = plan ? plan->Chosen() : nullptr;
        return choice && choice->edge == trigger_detail::EdgeId(a, b);
    }

    bool IsActiveFoil(GridCoord a, GridCoord b) {
        return IsFoiled(a, b) && !(queries_.calmTouches && queries_.calmTouches(a, b));
    }

    bool Touches(GridCoord zone) const { return touched_.contains(zone); }
    std::size_t FoiledCount() const { return foiled_.size(); }

    std::optional<GridCoord> FoiledZone(std::uint64_t edge) const {
        const auto item = foiled_.find(edge);
        return item != foiled_.end() ? std::optional(item->second) : std::nullopt;
    }

    const std::vector<const FoilZonePlan*>& Decided() const { return decided_; }

    static std::string DeviceId(GridCoord a, GridCoord b) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const auto text = [](GridCoord cell) { return "(" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ")"; };
        return "foil:" + text(a) + "-" + text(b);
    }

    std::vector<FoilCandidate> Candidates(GridCoord zone) {
        constexpr int N = MapConstants::ChunkCells;
        std::vector<FoilCandidate> list;
        for (int y = (zone.y - 2) * N; y < (zone.y + 3) * N; ++y) {
            for (int x = (zone.x - 2) * N; x < (zone.x + 3) * N; ++x) {
                const GridCoord cell{x, y};
                if (generator_.ZoneOf(cell).id != zone) continue;
                const GridCoord chunk = MapGenerator::ChunkOf(cell);
                for (const auto step : trigger_detail::Cardinal) {
                    const GridCoord other{x + step.x, y + step.y};
                    if (MapGenerator::ChunkOf(other) == chunk) continue;
                    const auto zoneOther = generator_.ZoneOf(other);
                    if (zoneOther.height == ZoneHeight::Tall) continue;
                    const GridCoord lower = step.x < 0 || step.y < 0 ? other : cell;
                    const bool east = step.x != 0;
                    if (generator_.BorderEdge(lower, east) != EdgeKind::Window) continue;
                    if (queries_.walled && (queries_.walled(cell) || queries_.walled(other))) continue;
                    list.push_back({cell, other, zoneOther.id, MapGenerator::EdgeId(lower, east),
                        MapHash::Hash(generator_.Seed(), lower.x, lower.y, EdgeSalt, east ? 1 : 2),
                        false, Excluded(cell, other, zoneOther.id)});
                }
            }
        }
        std::sort(list.begin(), list.end(), [](const FoilCandidate& a, const FoilCandidate& b) {
            return a.rank != b.rank ? a.rank < b.rank :
                std::bit_cast<std::int64_t>(a.edge) < std::bit_cast<std::int64_t>(b.edge);
        });
        return list;
    }

private:
    bool Excluded(GridCoord tall, GridCoord other, GridCoord zoneOther) const {
        if (start_ && (zoneOther == arrival_ || trigger_detail::Manhattan(tall, *start_) < rules_.minStartCells ||
            trigger_detail::Manhattan(other, *start_) < rules_.minStartCells)) return true;
        if (queries_.calmTouches && queries_.calmTouches(tall, other)) return true;
        return queries_.blocked && (queries_.blocked(tall) || queries_.blocked(other));
    }

    void MarkPlain(FoilZonePlan& plan) const {
        std::set<GridCoord, trigger_detail::CoordLess> borders;
        for (FoilCandidate& candidate : plan.windows) {
            if (borders.insert(candidate.neighbour).second) {
                candidate.plain = true;
                ++plan.plain;
            }
        }
        const int needed = std::min(std::max(0, rules_.minPlainPerZone), static_cast<int>(plan.windows.size()));
        for (FoilCandidate& candidate : plan.windows) {
            if (plan.plain >= needed) break;
            if (!candidate.plain) {
                candidate.plain = true;
                ++plan.plain;
            }
        }
    }

    void Decide(FoilZonePlan& plan) {
        if (start_ && plan.zone == arrival_) { plan.miss = FoilMiss::Arrival; return; }
        if (!rules_.force && !budget_.HasSlot(plan.zone, plan.tier)) { plan.miss = FoilMiss::NoSlot; return; }
        if (budget_.HolderOf(plan.zone) != TriggerDeviceKind::None) { plan.miss = FoilMiss::Taken; return; }
        for (int index = static_cast<int>(plan.windows.size()) - 1; index >= 0; --index) {
            const FoilCandidate& candidate = plan.windows[index];
            if (candidate.plain || candidate.excluded) continue;
            plan.foiled = index;
            budget_.Take(plan.zone, TriggerDeviceKind::Foil);
            foiled_.emplace(candidate.edge, plan.zone);
            touched_.insert(plan.zone);
            touched_.insert(candidate.neighbour);
            return;
        }
        plan.miss = FoilMiss::NoWindow;
    }

    MapGenerator& generator_;
    TriggerDeviceBudget& budget_;
    FoilRules rules_;
    FoilQueries queries_;
    std::optional<GridCoord> start_;
    GridCoord arrival_;
    bool ready_ = false;
    std::map<GridCoord, FoilZonePlan, trigger_detail::CoordLess> plans_;
    std::map<std::uint64_t, GridCoord> foiled_;
    std::set<GridCoord, trigger_detail::CoordLess> touched_;
    std::vector<const FoilZonePlan*> decided_;
};

}  // namespace frontrooms::migration
