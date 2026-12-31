#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::lamps {

struct WarningLampMap final {
    std::function<bool(GridCoord)> built;
    std::function<EdgeKind(GridCoord, GridCoord)> edge;
    std::function<GridCoord(GridCoord)> zone;
    std::function<std::optional<CellRect>(GridCoord)> room;
    std::function<relay::Point(GridCoord)> center;
    // The actual built fixture's effective mode, or none when the map does not contain a lamp.
    std::function<std::optional<ModuleLamp>(GridCoord)> lamp;
    std::function<float(GridCoord)> holdWeight;
    std::function<void(GridCoord, bool)> ambientHold;
    std::function<void(GridCoord, ModuleLamp, float)> hold;
    std::function<void(GridCoord, float, float)> releaseHold;
};

struct WarningDip final {
    GridCoord cell;
    float at, multiplier, hold, attack, release, tail;
};

struct WarningBurst final {
    relay::Point center;
    int lampCount;
};

struct WarningEvents final {
    std::optional<WarningBurst> burst;
    std::vector<WarningDip> due;
};

class WarnLamps final {
public:
    // With the lamps taken each of them answers the Relay by itself (FrontRoomsWarnLookLamps.hpp). A burst is then one sag
    // of the whole room, all or none, of which only the time, the event and the count of live lamps are left: no lamp dips
    // and none is held.
    explicit WarnLamps(std::int32_t seed, bool lampsTaken = false)
        : lampsTaken_(lampsTaken), rng_(static_cast<std::uint32_t>(seed) ^ 0x9e3779b9u),
          restoreRng_(static_cast<std::uint32_t>(seed) ^ 0x85ebca6bu) {
        if (!rng_) rng_ = 1;
        if (!restoreRng_) restoreRng_ = 1;
    }

    static constexpr float DipSpacing = .55f, DipAttack = .05f, DipRelease = .30f, DipTail = .09f, Jitter = .04f;
    static constexpr float HoldIn = .3f, HoldInReduced = .5f, HoldSettle = .6f, RestoreSeconds = 1.2f;

    const WarningEvents& Events() const { return events_; }
    bool Bursting() const { return clock_ < burstEnd_; }
    int BurstCount() const { return bursts_; }
    float Clock() const { return clock_; }
    const std::vector<GridCoord>& Room() const { return room_; }
    const std::vector<GridCoord>& Live() const { return live_; }
    const std::vector<GridCoord>& AmbientHeld() const { return held_; }
    std::size_t FlickerHolds() const { return joins_.size(); }
    std::size_t OverrideCount() const { return overrides_.size(); }

    // Advance after WarnLamps::Tick, in the same game-lighting update that advances the ambient lamp modes.
    void AdvanceOverrides(float dt) {
        for (std::size_t i = overrides_.size(); i > 0; --i) {
            Override& o = overrides_[i - 1];
            if (!o.releasing) {
                o.age += dt;
                if (o.age < o.dip.attack) {
                    o.weight = o.age / o.dip.attack;
                    continue;
                }
                if (o.age < o.dip.attack + o.dip.hold) {
                    o.weight = 1.f;
                    continue;
                }
                o.releasing = true;
                o.releaseFrom = 1.f;
                o.releaseAge = o.age - o.dip.attack - o.dip.hold;
            } else {
                o.releaseAge += dt;
            }
            const float t = std::clamp(o.releaseAge / o.dip.release, 0.f, 1.f);
            if (o.dip.tail > 0.f) {
                const float k = o.dip.release / o.dip.tail;
                const float end = std::exp(-k);
                o.weight = o.releaseFrom * ((std::exp(-k * t) - end) / (1.f - end));
            } else {
                o.weight = o.releaseFrom * (1.f - t);
            }
            if (o.releaseAge >= o.dip.release) overrides_.erase(overrides_.begin() + (i - 1));
        }
    }

    float Multiplier(GridCoord cell) const {
        float multiplier = 1.f;
        for (const auto& o : overrides_)
            if (o.dip.cell == cell) multiplier = std::min(multiplier, 1.f + (o.dip.multiplier - 1.f) * o.weight);
        return multiplier;
    }

    const WarningEvents& Tick(float dt, int stage, bool lockedOn, bool reduced, GridCoord player,
        GridCoord relay, const WarningLampMap& map, float lightRadius = 16.f) {
        events_.burst.reset();
        events_.due.clear();
        clock_ += std::max(0.f, dt);
        stage = std::clamp(stage, 0, 2);
        if (stage != stage_) StageChanged(stage, map);
        PlayDue(reduced);
        if (stage_ == 0) return events_;
        HoldRoom(player, reduced, map);
        if (lockedOn || clock_ < nextBurst_ || Bursting()) return events_;
        BeginBurst(player, relay, reduced, lightRadius, map);
        return events_;
    }

    void Reset(const WarningLampMap& map) {
        roomFor_.reset();
        stage_ = 0;
        nextBurst_ = Infinity;
        burstEnd_ = -Infinity;
        pending_.clear();
        events_.burst.reset();
        events_.due.clear();
        ReleaseAll();
        ReleaseAmbient(map);
        ReleaseFlickering(false, map);
    }

    static float CellJitter(GridCoord c) {
        const auto hash = (static_cast<std::uint32_t>(c.x) * 73856093u ^ static_cast<std::uint32_t>(c.y) * 19349663u) * 2654435761u;
        return 2.f * Jitter * (static_cast<float>(hash >> 8) / 16777216.f);
    }

private:
    static constexpr float Infinity = std::numeric_limits<float>::infinity();
    static constexpr std::array<GridCoord, 4> Steps{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

    struct Join { GridCoord cell; float at; };
    struct Override {
        WarningDip dip;
        float weight = 0.f, age = 0.f, releaseFrom = 0.f, releaseAge = 0.f;
        bool releasing = false;
    };
    struct WalkStep { GridCoord cell; int depth; };

    bool lampsTaken_;
    std::uint32_t rng_, restoreRng_;
    float clock_ = 0.f, nextBurst_ = Infinity, lastBurstEnd_ = -Infinity, burstEnd_ = -Infinity;
    int stage_ = 0, bursts_ = 0;
    std::optional<GridCoord> roomFor_, holdFor_;
    std::vector<GridCoord> room_, live_, held_, holdRoom_, wide_;
    std::vector<Join> joins_;
    std::vector<WarningDip> pending_;
    std::vector<Override> overrides_;
    WarningEvents events_;

    static bool Contains(const std::vector<GridCoord>& cells, GridCoord cell) {
        return std::find(cells.begin(), cells.end(), cell) != cells.end();
    }

    static std::uint32_t Next(std::uint32_t& rng) {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    }

    static float Range(std::uint32_t& rng, float lo, float hi) {
        return lo + (hi - lo) * (static_cast<float>(Next(rng) & 0xffffffu) / 16777216.f);
    }

    void StageChanged(int next, const WarningLampMap& map) {
        const int from = stage_;
        stage_ = next;
        if (next == 0) {
            nextBurst_ = Infinity;
            pending_.clear();
            ReleaseAll();
            ReleaseAmbient(map);
            ReleaseFlickering(true, map);
            burstEnd_ = std::min(burstEnd_, clock_ + DipRelease);
        } else if (from == 0) {
            nextBurst_ = clock_ + Range(rng_, .3f, 1.f);
        } else if (next == 2 && from == 1 && !Bursting() && clock_ - lastBurstEnd_ >= 2.5f) {
            nextBurst_ = clock_;
        }
    }

    void BeginBurst(GridCoord player, GridCoord relay, bool reduced, float radius, const WarningLampMap& map) {
        if (!roomFor_ || player != *roomFor_) {
            RoomOf(player, room_, map);
            roomFor_ = player;
        }
        SelectLive(player, relay, radius, map);
        float ready = clock_;
        for (const auto& join : joins_)
            if (Contains(live_, join.cell)) ready = std::max(ready, join.at);
        if (ready > clock_) {
            nextBurst_ = ready;
            return;
        }

        const int dips = lampsTaken_ ? 0 : stage_ == 1 ? (Next(rng_) % 2u == 0 ? 2 : 3) : 2;
        float last = clock_;
        if (lampsTaken_) {
            if (!reduced) Next(rng_);  // The sag's depth.
            last = clock_ + 2.f * Jitter + (reduced ? .6f + 1.f + .6f : .08f + Range(rng_, 1.f, 1.5f) + .5f);
        } else if (reduced) {
            for (const auto cell : live_)
                pending_.push_back({cell, clock_ + CellJitter(cell), .7f, 0.f, .6f, .6f, 0.f});
            last = clock_ + 2.f * Jitter + 2.f * .6f;
        } else {
            for (int i = 0; i < dips; ++i) {
                const float at = clock_ + static_cast<float>(i) * DipSpacing;
                const float depth = i == 0 ? Range(rng_, .55f, .62f) : Range(rng_, .65f, .75f);
                const float hold = Range(rng_, .04f, .08f);
                for (const auto cell : live_)
                    pending_.push_back({cell, at + CellJitter(cell), depth, hold, DipAttack, DipRelease, DipTail});
                last = at + 2.f * Jitter + DipAttack + hold + DipRelease;
            }
        }
        lastBurstEnd_ = burstEnd_ = last;
        nextBurst_ = last + (stage_ == 1 ? Range(rng_, 3.f, 6.5f) : Range(rng_, 2.5f, 4.f));
        ++bursts_;
        events_.burst = WarningBurst{Center(map), static_cast<int>(live_.size())};
        PlayDue(reduced);
    }

    void PlayDue(bool reduced) {
        for (auto it = pending_.begin(); it != pending_.end();) {
            if (it->at > clock_) {
                ++it;
                continue;
            }
            WarningDip dip = *it;
            if (reduced) {
                dip.attack = std::max(dip.attack, .5f);
                dip.release = std::max(dip.release, .5f);
                dip.tail = 0.f;
            }
            overrides_.push_back({dip});
            events_.due.push_back(dip);
            it = pending_.erase(it);
        }
    }

    void ReleaseAll() {
        for (auto& o : overrides_) {
            if (o.releasing) continue;
            o.releasing = true;
            o.releaseFrom = o.weight;
            o.releaseAge = 0.f;
        }
    }

    void HoldRoom(GridCoord player, bool reduced, const WarningLampMap& map) {
        if (lampsTaken_ || (holdFor_ && player == *holdFor_)) return;
        holdFor_ = player;
        RoomOf(player, holdRoom_, map);
        for (const auto cell : held_)
            if (!Contains(holdRoom_, cell) && map.ambientHold) map.ambientHold(cell, false);
        for (const auto cell : holdRoom_)
            if (map.ambientHold) map.ambientHold(cell, true);
        held_ = holdRoom_;

        const auto flickers = [&](GridCoord cell) {
            const auto mode = map.lamp(cell);
            return mode && (*mode == ModuleLamp::Stutter || *mode == ModuleLamp::Failing);
        };
        for (auto it = joins_.begin(); it != joins_.end();) {
            if (Contains(holdRoom_, it->cell) && flickers(it->cell)) {
                ++it;
                continue;
            }
            const float delay = Range(restoreRng_, 2.f, 6.f);
            if (map.releaseHold) map.releaseHold(it->cell, delay, RestoreSeconds);
            it = joins_.erase(it);
        }

        std::vector<Join> next;
        next.reserve(holdRoom_.size());
        const float seconds = reduced ? HoldInReduced : HoldIn;
        for (const auto cell : holdRoom_) {
            if (!flickers(cell)) continue;
            const auto join = std::find_if(joins_.begin(), joins_.end(), [&](const Join& entry) { return entry.cell == cell; });
            if (join != joins_.end()) {
                next.push_back(*join);
                continue;
            }
            const float weight = map.holdWeight ? map.holdWeight(cell) : 0.f;
            if (map.hold) map.hold(cell, *map.lamp(cell) == ModuleLamp::Failing ? ModuleLamp::Dim : ModuleLamp::Steady, seconds);
            next.push_back({cell, weight >= 1.f ? clock_ : clock_ + (1.f - weight) * seconds + HoldSettle});
        }
        joins_ = std::move(next);
    }

    void ReleaseAmbient(const WarningLampMap& map) {
        for (const auto cell : held_)
            if (map.ambientHold) map.ambientHold(cell, false);
        held_.clear();
        holdFor_.reset();
    }

    void ReleaseFlickering(bool late, const WarningLampMap& map) {
        for (const auto& join : joins_) {
            const float delay = late ? Range(restoreRng_, 2.f, 6.f) : 0.f;
            if (map.releaseHold) map.releaseHold(join.cell, delay, RestoreSeconds);
        }
        joins_.clear();
    }

    void SelectLive(GridCoord player, GridCoord relay, float radius, const WarningLampMap& map) {
        const auto relayRoom = map.room(relay);
        const relay::Point centre = map.center(player);
        const auto collect = [&](const std::vector<GridCoord>& cells) {
            live_.clear();
            for (const auto cell : cells) {
                if (!lampsTaken_ && (std::max(std::abs(cell.x - relay.x), std::abs(cell.y - relay.y)) <= 2
                    || (relayRoom && relayRoom->Contains(cell.x, cell.y)))) continue;
                const auto mode = map.lamp(cell);
                if (!mode || *mode == ModuleLamp::Dead || *mode == ModuleLamp::Off) continue;
                if (!lampsTaken_ && (*mode == ModuleLamp::Failing || *mode == ModuleLamp::Stutter) &&
                    std::none_of(joins_.begin(), joins_.end(), [&](const Join& join) { return join.cell == cell; })) continue;
                const auto p = map.center(cell);
                const float x = p.x - centre.x, y = p.y - centre.y, z = p.z - centre.z;
                if (x*x + y*y + z*z <= radius * radius) live_.push_back(cell);
            }
        };
        collect(room_);
        const bool wide = live_.size() < 2;
        if (wide) {
            Walk(player, 3, 12, true, wide_, map);
            collect(wide_);
        }
        if (lampsTaken_ && Contains(wide ? wide_ : room_, relay)) live_.clear();
    }

    static void RoomOf(GridCoord player, std::vector<GridCoord>& output, const WarningLampMap& map) {
        output.clear();
        if (!map.built(player)) return;
        const auto room = map.room(player);
        if (!room) {
            Walk(player, 2, 9, false, output, map);
            return;
        }
        for (int y = room->y; y < room->y + room->h; ++y)
            for (int x = room->x; x < room->x + room->w; ++x)
                if (map.built({x, y})) output.push_back({x, y});
    }

    static void Walk(GridCoord start, int depth, std::size_t limit, bool wide, std::vector<GridCoord>& output,
        const WarningLampMap& map) {
        output.clear();
        if (!map.built(start)) return;
        const GridCoord zone = wide ? map.zone(start) : GridCoord{};
        std::array<WalkStep, 25> queue{};
        queue[0] = {start, 0};
        std::size_t tail = 1;
        for (std::size_t head = 0; head < tail && output.size() < limit; ++head) {
            const auto current = queue[head];
            output.push_back(current.cell);
            if (current.depth >= depth) continue;
            for (const auto step : Steps) {
                const GridCoord next{current.cell.x + step.x, current.cell.y + step.y};
                if (!map.built(next)) continue;
                if (std::any_of(queue.begin(), queue.begin() + tail, [&](const WalkStep& s) { return s.cell == next; })) continue;
                const auto edge = map.edge(current.cell, next);
                if (edge != EdgeKind::Open && !(wide && edge == EdgeKind::Arch)) continue;
                if (wide && map.zone(next) != zone) continue;
                queue[tail++] = {next, current.depth + 1};
            }
        }
    }

    relay::Point Center(const WarningLampMap& map) const {
        const auto& cells = live_.empty() ? room_ : live_;
        if (cells.empty()) return {};
        relay::Point result;
        for (const auto cell : cells) {
            const auto p = map.center(cell);
            result.x += p.x;
            result.y += p.y;
            result.z += p.z;
        }
        const auto count = static_cast<float>(cells.size());
        return {result.x / count, result.y / count, result.z / count};
    }
};

} // namespace frontrooms::migration::lamps
