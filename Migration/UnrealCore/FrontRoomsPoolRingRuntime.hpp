#pragma once

#include "FrontRoomsPoolPlayerRings.hpp"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace frontrooms::migration::pool_rings {

inline constexpr std::size_t BodyLimit = 12;
inline constexpr std::size_t SlotLimit = 16;

struct Slot final {
    float x, z, age, volume;
    float radius, splashRadius, splashShare, agitation;
    std::int32_t waterId;
};

class RouteState final {
public:
    void ReplaceWater(std::vector<WaterBody> candidates) {
        available = std::move(candidates);
        selected.clear();
        ++selectionVersion;
        activeCount = 0;
        slotCount = 0;
        contact.ClearContact();
        nextBodyCheck = 0.;
    }

    void Tick(Position feet, Position eye, float deltaTime, double realTime, bool reduceMotion,
              std::size_t budget = SlotLimit) {
        if (available.empty()) return;
        if (selected.empty()) SelectBodies(feet);
        if (const auto event = contact.Report(feet, RingClock(), selected, reduceMotion)) Add(*event);

        // FrontRoomsStructuresWater tests the position on its two-second maintenance interval.
        if (realTime >= nextBodyCheck) {
            nextBodyCheck = realTime + 2.;
            if (available.size() > BodyLimit && SquaredDistance(feet, selectedAt) > 64.f) SelectBodies(feet);
        }

        const float elapsed = std::max(deltaTime, 0.f);
        if (reduceMotion) {
            frozen = true;
            fade = std::max(0.f, fade - elapsed);
            if (fade <= 0.f) activeCount = 0;
        } else {
            if (frozen) {
                // ReportBody runs before the thaw, and Unity clears old and newly reported rings together.
                activeCount = 0;
                frozen = false;
            }
            fade = 1.f;
            clock += elapsed;
        }
        Publish(eye, std::min(budget, SlotLimit));
    }

    std::span<const WaterBody> SelectedBodies() const { return selected; }
    std::uint64_t WaterSelectionVersion() const { return selectionVersion; }
    std::span<const Slot> Slots() const { return {slots.data(), slotCount}; }
    double ClockSeconds() const { return clock; }

private:
    static constexpr std::size_t LiveLimit = 48;
    static constexpr float ReachPerSecond = 1.f;
    static constexpr float WallReflection = .85f;

    struct LiveRing {
        Emission ring;
        std::size_t waterIndex;
    };

    struct ScoredSlot {
        Slot slot;
        float score;
        std::size_t order;
    };

    static float SquaredDistance(Position a, Position b) {
        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    static float HorizontalDistance(float x, float z) { return std::sqrt(x * x + z * z); }

    static float DistanceToWater(const WaterBody& water, Position feet) {
        return SquaredDistance(feet, {std::clamp(feet.x, water.minX, water.maxX), water.surfaceY,
                                     std::clamp(feet.z, water.minZ, water.maxZ)});
    }

    void SelectBodies(Position feet) {
        struct Candidate { std::size_t index; float distance; };
        std::vector<Candidate> nearby;
        nearby.reserve(available.size());
        for (std::size_t index = 0; index < available.size(); ++index)
            nearby.push_back({index, DistanceToWater(available[index], feet)});
        const auto count = std::min(nearby.size(), BodyLimit);
        std::partial_sort(nearby.begin(), nearby.begin() + count, nearby.end(), [](const Candidate& a, const Candidate& b) {
            return a.distance == b.distance ? a.index < b.index : a.distance < b.distance;
        });
        selected.clear();
        selected.reserve(count);
        for (std::size_t index = 0; index < count; ++index) selected.push_back(available[nearby[index].index]);
        selectedAt = feet;
        ++selectionVersion;
    }

    float RingClock() const { return static_cast<float>(std::fmod(clock, 86400.)); }

    void Add(const Emission& event) {
        const auto water = std::find_if(selected.begin(), selected.end(),
            [&](const WaterBody& candidate) { return candidate.id == event.waterId; });
        if (activeCount == LiveLimit) {
            const float now = RingClock();
            const auto ageScore = [now](const LiveRing& record) {
                const auto& ring = record.ring;
                return std::pow(ring.volume, 1.f / 3.f) * (1.f - (now - ring.born) / ring.life);
            };
            const auto weakest = std::min_element(live.begin(), live.end(),
                [&](const LiveRing& a, const LiveRing& b) { return ageScore(a) < ageScore(b); });
            std::move(weakest + 1, live.end(), weakest);
            --activeCount;
        }
        live[activeCount++] = {event, static_cast<std::size_t>(water - selected.begin())};
    }

    void Publish(Position eye, std::size_t budget) {
        const float now = RingClock();
        const auto end = std::remove_if(live.begin(), live.begin() + activeCount, [now](const LiveRing& record) {
            const float age = now - record.ring.born;
            return age > record.ring.life || age < -1.f;
        });
        activeCount = static_cast<std::size_t>(end - live.begin());

        std::size_t count = 0;
        for (std::size_t index = 0; index < activeCount; ++index) {
            const auto& record = live[index];
            const auto& ring = record.ring;
            const float age = std::max(now - ring.born, 1e-3f);
            const float lifeLeft = 1.f - age / ring.life;
            const float gain = std::clamp(lifeLeft * 4.f, 0.f, 1.f) * fade;
            const float volume = ring.volume * gain;
            const float distance = HorizontalDistance(ring.point.x - eye.x, ring.point.z - eye.z);
            const float score = std::pow(std::max(ring.volume, 1e-12f), 1.f / 3.f) * lifeLeft / (1.f + .5f * distance);
            ranked[count] = {{ring.point.x, ring.point.z, age, volume, ring.radius, ring.splashRadius, ring.splashShare,
                              ring.agitation * gain, ring.waterId}, score, count};
            ++count;

            // The original live ring remembers its registration index, including after the twelve-body reselect.
            if (record.waterIndex >= selected.size()) continue;
            const auto& water = selected[record.waterIndex];
            for (int sideX = -1; sideX <= 1; ++sideX) {
                for (int sideZ = -1; sideZ <= 1; ++sideZ) {
                    if (sideX == 0 && sideZ == 0) continue;
                    const float x = sideX == 0 ? ring.point.x : 2.f * (sideX < 0 ? water.minX : water.maxX) - ring.point.x;
                    const float z = sideZ == 0 ? ring.point.z : 2.f * (sideZ < 0 ? water.minZ : water.maxZ) - ring.point.z;
                    const float dx = std::max({water.minX - x, 0.f, x - water.maxX});
                    const float dz = std::max({water.minZ - z, 0.f, z - water.maxZ});
                    if (HorizontalDistance(dx, dz) > ReachPerSecond * age) continue;
                    const float reflection = sideX != 0 && sideZ != 0 ? WallReflection * WallReflection : WallReflection;
                    ranked[count] = {{x, z, age, volume * reflection, ring.radius, ring.splashRadius, ring.splashShare,
                                      0.f, water.id}, score * reflection * .8f, count};
                    ++count;
                }
            }
        }

        slotCount = std::min(count, budget);
        std::partial_sort(ranked.begin(), ranked.begin() + slotCount, ranked.begin() + count,
            [](const ScoredSlot& a, const ScoredSlot& b) {
                return a.score == b.score ? a.order < b.order : a.score > b.score;
            });
        for (std::size_t index = 0; index < slotCount; ++index) slots[index] = ranked[index].slot;
    }

    PlayerContact contact;
    double clock{};
    double nextBodyCheck{};
    float fade{1.f};
    bool frozen{};
    Position selectedAt{};
    std::vector<WaterBody> available;
    std::vector<WaterBody> selected;
    std::uint64_t selectionVersion = 0;
    std::array<LiveRing, LiveLimit> live{};
    std::size_t activeCount{};
    std::array<ScoredSlot, LiveLimit * 9> ranked{};
    std::array<Slot, SlotLimit> slots{};
    std::size_t slotCount{};
};

} // namespace frontrooms::migration::pool_rings
