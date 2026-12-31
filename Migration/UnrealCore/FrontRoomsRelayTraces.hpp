#pragma once

#include "FrontRoomsLampCircuits.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

// FrontRoomsRelayTraces: where the Relay has lingered, and whether it is near in the player's own open space. The rules only:
// this decides, the host draws. Places are metres of the map, x and z on the floor.
// The source computes in double and rounds as it stores a float; the arithmetic below does the same.
namespace frontrooms::migration::relay {

struct TraceMap final {
    int seed = 0;
    std::optional<CellRect> station;
    std::function<const ChunkSnapshot*(GridCoord)> chunk;
    // never: the start area, the stairwells and pools, the EXIT's 5 x 5, a Run! room.
    std::function<bool(GridCoord)> built, never;
    std::function<EdgeKind(GridCoord, GridCoord)> edge;
    std::function<bool(GridCoord, GridCoord)> passageOpen;
};

enum class TraceState : std::uint8_t { None, Fresh, Old };

struct TraceEvent final {
    // WallLive: a wall near the Relay begins to change. The place of a trace is the middle of its cells.
    enum class Kind : std::uint8_t { Left, Aged, Removed, LiveOn, LiveOff, WallLive } kind = Kind::Left;
    lamp_circuits::Key area;
    Point at;
    int cells = 0;
    float clock = 0.f;
};

struct TraceArea final {
    static constexpr float Never = std::numeric_limits<float>::infinity();
    float presence = 0.f, lastDwell = -Never, hold = 0.f, notBefore = -Never;
    TraceState state = TraceState::None;
    int traces = 0;
    Point centre;
    std::vector<GridCoord> cells;
};

class Traces final {
public:
    using Key = lamp_circuits::Key;
    using Area = TraceArea;
    using Events = std::vector<TraceEvent>;
    static constexpr float LiveMetres = 12.f, LiveHoldMetres = 12.5f, TrailSeconds = .75f, LiveGrowAt = .5f, LiveGrowRearm = .4f;
    static constexpr float StandRate = 1.f, SlowRate = .6f, StandBelow = .3f, SlowUpTo = 2.2f, DecayRate = .1f, Threshold = 3.f;
    static constexpr float SpeedSmoothing = .25f, FreshMin = 45.f, FreshMax = 90.f, CapUntouched = 20.f;
    static constexpr float AwayClear = 3.f, AwayPush = 2.f;
    static constexpr int Cap = 6, SaltFresh = 431, SaltAway = 433;

    float Clock() const { return now_; }
    float Speed() const { return speed_; } // The Relay's, smoothed, in metres a second.
    bool Live() const { return live_; }
    // 0 to 1 while live, heavier the nearer.
    float LiveNear() const { return live_ ? static_cast<float>(std::clamp(1. - static_cast<double>(liveDistance_) / LiveMetres, 0., 1.)) : 0.f; }
    const std::map<Key, Area>& Areas() const { return areas_; }
    // In the order they were left.
    const std::vector<Key>& Fresh() const { return fresh_; }

    bool IsTraceCell(GridCoord cell) const {
        return std::any_of(areas_.begin(), areas_.end(), [&](const auto& item) {
            return item.second.state != TraceState::None && Holds(item.second, cell);
        });
    }

    // A new floor: every trace and count goes.
    void Reset(Events& events) {
        while (!areas_.empty()) Remove(areas_.begin()->first, events);
        speed_ = 0.f;
        wasOnMap_ = trailSet_ = false;
        here_ = {};
        if (live_) events.push_back({TraceEvent::Kind::LiveOff, {}, {}, 0, now_});
        live_ = false;
        liveDistance_ = Never;
    }

    // A chunk came back rearranged: its areas are other rooms now.
    void ShiftChunk(const TraceMap& map, GridCoord chunk, Events& events) {
        const auto origin = MapGenerator::Cell(chunk, 0, 0);
        const bool station = map.station && map.station->Overlaps({origin.x, origin.y, MapConstants::ChunkCells, MapConstants::ChunkCells});
        RemoveIf([&](const Key& key, const Area&) { return key == Key::Station() ? station : key.chunk == chunk; }, events);
    }

    // The goal was planned again. The station's area goes, so do those of the chunks either plan touches, and any trace that
    // now holds a cell that never takes one.
    void Replan(const TraceMap& map, bool stationMoved, const std::vector<GridCoord>& touched, Events& events) {
        if (stationMoved && areas_.count(Key::Station())) Remove(Key::Station(), events);
        for (const auto chunk : touched) ShiftChunk(map, chunk, events);
        RemoveIf([&](const Key&, const Area& area) {
            return area.state != TraceState::None && std::any_of(area.cells.begin(), area.cells.end(), map.never);
        }, events);
    }

    // A fresh trace at once, as a full dwell would leave it.
    bool LeaveAt(const TraceMap& map, GridCoord cell, Events& events) {
        const Key key = AreaOf(map, cell);
        if (!key.Valid()) return false;
        Area& area = areas_[key];
        if (area.state == TraceState::Fresh) return false;
        const auto was = std::pair{area.presence, area.lastDwell};
        area.presence = Threshold;
        area.lastDwell = now_;
        if (TryTrace(map, key, area, events)) return true;
        std::tie(area.presence, area.lastDwell) = was;
        Tidy();
        return false;
    }

    void Tick(const TraceMap& map, float seconds, const std::optional<Point>& relay, const std::optional<Point>& player, Events& events) {
        const float dt = std::max(0.f, seconds);
        now_ += dt;
        if (relay) {
            if (!wasOnMap_) speed_ = 0.f;
            else if (dt > 0.f) speed_ = static_cast<float>(speed_ + (static_cast<double>(Length(relay->x - last_.x, relay->z - last_.z)) / dt - speed_)
                * (1. - Decay(dt, SpeedSmoothing)));
            last_ = *relay;
        }
        if (wasOnMap_ && !relay) AwayMoment(map);
        wasOnMap_ = relay.has_value();
        here_ = relay ? AreaOf(map, CellOf(*relay)) : Key{};

        // The area under the Relay gains by its pace, every other one fades.
        for (auto& [key, area] : areas_)
            if (key != here_) area.presence = std::max(0.f, static_cast<float>(area.presence - static_cast<double>(DecayRate) * dt));
        const float rate = speed_ < StandBelow ? StandRate : speed_ <= SlowUpTo ? SlowRate : 0.f;
        if (here_.Valid() && rate > 0.f) {
            Area& area = areas_[here_];
            area.presence = std::min(Threshold, static_cast<float>(area.presence + static_cast<double>(rate) * dt));
            area.lastDwell = now_;
        }

        for (std::size_t i = fresh_.size(); i-- > 0;)
            if (fresh_[i] != here_ && now_ >= AgeAt(areas_.at(fresh_[i]))) Age(fresh_[i], events);
        if (const auto found = areas_.find(here_); found != areas_.end() && found->second.state != TraceState::Fresh
            && found->second.presence >= Threshold) TryTrace(map, found->first, found->second, events);
        Tidy();
        UpdateLive(map, dt, relay, player, events);
    }

    // The straight flat line between two places crosses only open sides, arches and glass between built cells.
    static bool OpenBetween(const TraceMap& map, Point from, Point to) {
        constexpr double Size = MapConstants::CellSizeMeters;
        const auto open = [&](GridCoord a, GridCoord b) {
            if (!map.built(a) || !map.built(b)) return false;
            const auto kind = map.edge(a, b);
            return kind == EdgeKind::Window || ((kind == EdgeKind::Open || kind == EdgeKind::Arch) && map.passageOpen(a, b));
        };
        // Every step here is rounded to a float: far from the middle of the map an exact corner is missed by as much.
        const auto part = [](double value) { return static_cast<float>(value); };
        const float x0 = part(from.x / Size), y0 = part(from.z / Size), dx = part(part(to.x / Size) - static_cast<double>(x0)), dy = part(part(to.z / Size) - static_cast<double>(y0));
        GridCoord cell = CellOf(from);
        const GridCoord end = CellOf(to);
        if (!map.built(cell)) return false;
        const int sx = dx > 0.f ? 1 : -1, sy = dy > 0.f ? 1 : -1;
        const float stepX = std::abs(dx) > 1e-6f ? part(1. / std::abs(dx)) : Never, stepY = std::abs(dy) > 1e-6f ? part(1. / std::abs(dy)) : Never;
        float tx = std::abs(dx) > 1e-6f ? part((sx > 0 ? cell.x + 1 - static_cast<double>(x0) : static_cast<double>(x0) - cell.x) * stepX) : Never;
        float ty = std::abs(dy) > 1e-6f ? part((sy > 0 ? cell.y + 1 - static_cast<double>(y0) : static_cast<double>(y0) - cell.y) * stepY) : Never;
        for (int guard = 0; guard < 64; ++guard) {
            if (cell == end) return true;
            const GridCoord viaX{cell.x + sx, cell.y}, viaY{cell.x, cell.y + sy}, corner{cell.x + sx, cell.y + sy};
            if (std::abs(tx - ty) < 1e-5f) {
                if (!((open(cell, viaX) && open(viaX, corner)) || (open(cell, viaY) && open(viaY, corner)))) return false;
                cell = corner;
                tx += stepX;
                ty += stepY;
                continue;
            }
            const auto next = tx < ty ? viaX : viaY;
            if (tx < ty) tx += stepX;
            else ty += stepY;
            if (!open(cell, next)) return false;
            cell = next;
        }
        return false;
    }

private:
    static constexpr float Never = Area::Never;
    std::map<Key, Area> areas_;
    std::vector<Key> fresh_;
    float now_ = 0.f, speed_ = 0.f, liveDistance_ = Never;
    Point last_, trail_;
    bool wasOnMap_ = false, live_ = false, trailSet_ = false, grown_ = false;
    Key here_;
    GridCoord trailCell_;

    static float Length(float x, float z) { return static_cast<float>(std::sqrt(static_cast<double>(x) * x + static_cast<double>(z) * z)); }
    static float Apart(Point a, Point b) {
        const double x = static_cast<double>(a.x) - b.x, z = static_cast<double>(a.z) - b.z;
        return std::sqrt(static_cast<float>(x * x + z * z));
    }
    static double Decay(float dt, float seconds) { return static_cast<float>(std::exp(static_cast<double>(static_cast<float>(-static_cast<double>(dt) / seconds)))); }
    static bool Holds(const Area& area, GridCoord cell) { return std::find(area.cells.begin(), area.cells.end(), cell) != area.cells.end(); }

    static GridCoord CellOf(Point at) {
        return {static_cast<int>(std::floor(at.x / static_cast<double>(MapConstants::CellSizeMeters))),
            static_cast<int>(std::floor(at.z / static_cast<double>(MapConstants::CellSizeMeters)))};
    }

    static Key AreaOf(const TraceMap& map, GridCoord cell) {
        const auto* chunk = map.chunk(MapGenerator::ChunkOf(cell));
        return chunk ? lamp_circuits::Divide(*chunk, map.station).KeyOf(cell) : Key{};
    }

    // An area's draw: its chunk and code, and how many traces it has held on this floor.
    static float Draw(const TraceMap& map, const Key& key, int salt, int traces) {
        return MapHash::Unit(MapHash::Hash(map.seed, key.chunk.x * 64 + key.Code() + 1, key.chunk.y, salt, traces));
    }

    static float AgeAt(const Area& area) { return std::max(area.lastDwell + area.hold, area.notBefore); }

    // A block without the cells that never take a trace, a room or the station all or none; never 1-3 cells.
    static std::vector<GridCoord> Traceable(const TraceMap& map, const Key& key) {
        std::vector<GridCoord> cells;
        if (key == Key::Station()) {
            if (map.station) cells = lamp_circuits::CellsOf(*map.station);
        } else if (const auto* chunk = map.chunk(key.chunk)) cells = lamp_circuits::Divide(*chunk, map.station).Cells(key);
        const auto end = std::remove_if(cells.begin(), cells.end(), map.never);
        if (key.kind != lamp_circuits::Kind::Block && end != cells.end()) return {};
        cells.erase(end, cells.end());
        if (cells.size() <= static_cast<std::size_t>(lamp_circuits::FragmentCells)) cells.clear();
        return cells;
    }

    // The seventh fresh trace first ages the earliest one the Relay is not in and has left alone for a while, else it waits.
    bool TryTrace(const TraceMap& map, const Key& key, Area& area, Events& events) {
        auto cells = Traceable(map, key);
        if (cells.empty()) return false;
        if (fresh_.size() >= static_cast<std::size_t>(Cap)) {
            const auto oldest = std::find_if(fresh_.begin(), fresh_.end(), [&](const Key& other) {
                return other != here_ && static_cast<double>(now_) - areas_.at(other).lastDwell >= CapUntouched;
            });
            if (oldest == fresh_.end()) return false;
            Age(Key(*oldest), events);
        }
        area.state = TraceState::Fresh;
        area.hold = static_cast<float>(FreshMin + static_cast<double>(FreshMax - FreshMin) * Draw(map, key, SaltFresh, area.traces));
        area.notBefore = -Never;
        area.cells = std::move(cells);
        float x = 0.f, z = 0.f;
        for (const auto cell : area.cells) {
            x += (cell.x + .5f) * MapConstants::CellSizeMeters;
            z += (cell.y + .5f) * MapConstants::CellSizeMeters;
        }
        const auto count = static_cast<float>(area.cells.size());
        area.centre = {x / count, 0.f, z / count};
        ++area.traces;
        fresh_.push_back(key);
        Raise(TraceEvent::Kind::Left, key, area, events);
        return true;
    }

    void Age(Key key, Events& events) {
        Area& area = areas_.at(key);
        std::erase(fresh_, key);
        area.state = TraceState::Old;
        area.presence = 0.f;
        Raise(TraceEvent::Kind::Aged, key, area, events);
    }

    void Remove(Key key, Events& events) {
        const auto found = areas_.find(key);
        std::erase(fresh_, key);
        if (found->second.state != TraceState::None) Raise(TraceEvent::Kind::Removed, key, found->second, events);
        areas_.erase(found);
    }

    template <class Match> void RemoveIf(Match&& match, Events& events) {
        std::vector<Key> gone;
        for (const auto& [key, area] : areas_) if (match(key, area)) gone.push_back(key);
        for (const auto& key : gone) Remove(key, events);
    }

    void Raise(TraceEvent::Kind kind, const Key& key, const Area& area, Events& events) const {
        events.push_back({kind, key, area.centre, static_cast<int>(area.cells.size()), now_});
    }

    void Tidy() {
        std::erase_if(areas_, [](const auto& item) { return item.second.state == TraceState::None && item.second.presence <= 0.f; });
    }

    // Leaving the map, the Relay takes no trace with it: an ageing due then comes 3 to 5 s later.
    void AwayMoment(const TraceMap& map) {
        for (const auto& key : fresh_) {
            Area& area = areas_.at(key);
            if (AgeAt(area) > static_cast<double>(now_) + AwayClear) continue;
            area.notBefore = static_cast<float>(static_cast<double>(now_) + AwayClear + static_cast<double>(AwayPush) * Draw(map, key, SaltAway, area.traces));
        }
    }

    void UpdateLive(const TraceMap& map, float dt, const std::optional<Point>& relay, const std::optional<Point>& player, Events& events) {
        if (relay && trailSet_) {
            const auto share = static_cast<float>(1. - Decay(dt, TrailSeconds));
            trail_.x += (relay->x - trail_.x) * share;
            trail_.z += (relay->z - trail_.z) * share;
        } else if (relay) trail_ = *relay;
        trailSet_ = relay.has_value();
        const float metres = relay && player ? Apart(*relay, *player) : Never;
        const bool on = metres <= (live_ ? LiveHoldMetres : LiveMetres) && OpenBetween(map, *player, *relay);
        const bool changed = on != live_;
        live_ = on;
        liveDistance_ = on ? metres : Never;
        if (changed) events.push_back({on ? TraceEvent::Kind::LiveOn : TraceEvent::Kind::LiveOff, {}, {}, 0, now_});
        if (!on) return;
        // Other walls begin to change as the trail reaches another cell, or as the change grows past half.
        const auto cell = CellOf(trail_);
        const float near = LiveNear();
        const bool grows = near >= LiveGrowAt && (changed || !grown_);
        const bool mark = changed || cell != trailCell_ || grows;
        if (changed) grown_ = grows;
        else if (grows) grown_ = true;
        else if (near < LiveGrowRearm) grown_ = false;
        trailCell_ = cell;
        if (mark) events.push_back({TraceEvent::Kind::WallLive, {}, WallNear(map, trail_), 0, now_});
    }

    // The nearest wall face of the place's cell or its neighbours, else the place itself.
    static Point WallNear(const TraceMap& map, Point at) {
        constexpr GridCoord sides[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const auto centre = CellOf(at);
        Point best = at;
        double nearest = Never;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                const GridCoord cell{centre.x + x, centre.y + y};
                if (!map.built(cell)) continue;
                for (const auto side : sides) {
                    if (map.edge(cell, {cell.x + side.x, cell.y + side.y}) != EdgeKind::Wall) continue;
                    const Point face{(cell.x + .5f + side.x * .5f) * MapConstants::CellSizeMeters, 0.f, (cell.y + .5f + side.y * .5f) * MapConstants::CellSizeMeters};
                    const double dx = static_cast<double>(face.x) - at.x, dz = static_cast<double>(face.z) - at.z;
                    if (dx * dx + dz * dz >= nearest) continue;
                    nearest = dx * dx + dz * dz;
                    best = face;
                }
            }
        return best;
    }
};

} // namespace frontrooms::migration::relay
