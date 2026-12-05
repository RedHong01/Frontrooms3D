#pragma once

#include "FrontRoomsLostHelp.hpp"

namespace frontrooms::migration {

struct SheetPoint final {
    float x = 0, z = 0;
    constexpr SheetPoint operator+(SheetPoint p) const { return {x + p.x, z + p.z}; }
    constexpr SheetPoint operator-(SheetPoint p) const { return {x - p.x, z - p.z}; }
    constexpr SheetPoint operator*(float n) const { return {x * n, z * n}; }
    constexpr float Dot(SheetPoint p) const { return x * p.x + z * p.z; }
    float Length() const { return std::sqrt(Dot(*this)); }
};

struct SheetRect final { float minX, minZ, maxX, maxZ; };
struct SheetSpan final { float from, to; };
struct SheetPosition final { float x, y, z; };
enum class SheetWall : std::uint8_t { East, North, West, South };

struct SheetOpening final {
    GridCoord from, into;
    SheetWall direction;
    SheetPoint crossing;
    float score = 0, metres = 0;
    bool ahead = false;
};

struct SheetSpot final {
    GridCoord cell;
    SheetWall wall;
    float along;
    GridCoord from, into;
    SheetPoint center;
    float metres, degrees;
    std::uint32_t hash;
    std::int32_t rank;
};

// Engine-provided built geometry, opening spans and the current calm route.
class LostSheetMap {
public:
    virtual ~LostSheetMap() = default;
    virtual bool IsBuilt(GridCoord cell) const = 0;
    virtual EdgeKind Edge(GridCoord a, GridCoord b) const = 0;
    virtual bool Passable(GridCoord a, GridCoord b) const = 0;
    virtual bool RoomExcluded(GridCoord cell) const = 0;
    virtual std::vector<GridCoord> Room(GridCoord cell) const = 0;
    virtual std::optional<SheetPoint> Crossing(GridCoord a, GridCoord b) const = 0;
    virtual std::optional<SheetSpan> Opening(GridCoord a, GridCoord b) const = 0;
    virtual bool HingeHigh(GridCoord a, GridCoord b) const = 0;
    virtual bool Routed(GridCoord cell) const = 0;
    virtual std::int32_t Seed() const = 0;
};

namespace lost_sheet_detail {

inline constexpr auto CellSize = MapConstants::CellSizeMeters;
inline constexpr std::array<GridCoord, 4> Steps{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};

inline GridCoord Step(GridCoord c, SheetWall wall) {
    const auto d = Steps[static_cast<std::size_t>(wall)];
    return {c.x + d.x, c.y + d.y};
}

inline SheetPoint Into(SheetWall wall) {
    const auto d = Steps[static_cast<std::size_t>(wall)];
    return {static_cast<float>(d.x), static_cast<float>(d.y)};
}

inline SheetPoint Right(SheetWall wall) {
    const auto normal = Into(wall);
    return {normal.z, -normal.x};
}

inline SheetWall AlongWall(SheetWall wall, std::int32_t direction) {
    const auto k = static_cast<std::int32_t>(wall);
    return static_cast<SheetWall>((k + (direction > 0 ? 3 : 1)) & 3);
}

inline SheetPoint CellCenter(GridCoord c) { return {(c.x + .5f) * CellSize, (c.y + .5f) * CellSize}; }

struct EdgeFrame final {
    SheetPoint start, axis;

    static EdgeFrame For(GridCoord a, GridCoord b) {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        if (a.x < b.x) return {{(a.x + 1) * CellSize, a.y * CellSize}, {0, 1}};
        return {{a.x * CellSize, (a.y + 1) * CellSize}, {1, 0}};
    }
};

inline bool HasSpan(EdgeKind edge) {
    return edge == EdgeKind::Door || edge == EdgeKind::Arch || edge == EdgeKind::Window;
}

// The Unity comparators have float tie tolerances. Insertion order resolves
// ambiguous tolerance ties without passing a fuzzy ordering to std::sort.
template <class Iterator, class Less>
void Rank(Iterator begin, Iterator end, Less less) {
    for (auto current = begin; current != end; ++current) {
        for (auto at = current; at != begin && less(*at, *(at - 1)); --at) std::iter_swap(at, at - 1);
    }
}

}  // namespace lost_sheet_detail

class LostSheetPlacement final {
public:
    static constexpr float CenterHeight = 1.56f, FrameWidth = .4668f, FrameHeight = .3138f;
    static constexpr float ClearAlong = 1.2f, ClearDeep = 1.0f, ClearBottom = .1f, ClearTop = 2.1f;
    static constexpr float ClearOffFace = .03f, FixtureMargin = .1f, SampleOffFace = .01f;
    static constexpr float SlowTickSeconds = .25f;
    static constexpr std::int32_t MaxSnapshots = 8;

    static SheetPoint FaceCenter(GridCoord cell, SheetWall wall, float along) {
        using namespace lost_sheet_detail;
        return CellCenter(cell) + Into(wall) * (CellSize * .5f - .08f - .0005f) + Right(wall) * along;
    }


    // Nine world-facing samples on the frame, in Unity map-local metres.
    // The caller supplies live projection and architecture-aware occlusion.
    static std::array<SheetPosition, 9> Samples(GridCoord cell, SheetWall wall, float along) {
        using namespace lost_sheet_detail;
        const auto face = FaceCenter(cell, wall, along) - Into(wall) * SampleOffFace;
        const auto right = Right(wall);
        std::array<SheetPosition, 9> samples{};
        std::size_t index = 0;
        for (auto y = -1; y <= 1; ++y) {
            for (auto x = -1; x <= 1; ++x) {
                const auto p = face + right * (x * FrameWidth * .5f);
                samples[index++] = {p.x, CenterHeight + y * FrameHeight * .5f, p.z};
            }
        }
        return samples;
    }

    template <class Occluded>
    static bool OutOfSight(const std::array<SheetPosition, 9>& samples, Occluded architecture) {
        return std::all_of(samples.begin(), samples.end(), architecture);
    }

    template <class Occluded>
    static bool InView(SheetPosition projectedCenter, const std::array<SheetPosition, 9>& samples, Occluded blocked) {
        if (projectedCenter.z < .1f || projectedCenter.x < .02f || projectedCenter.x > .98f
            || projectedCenter.y < .02f || projectedCenter.y > .98f) return false;
        auto visible = 0;
        for (const auto point : samples) {
            if (!blocked(point) && ++visible >= 2) return true;
        }
        return false;
    }

    template <class Project, class Occluded>
    static bool AnyVisible(const std::array<SheetPosition, 9>& samples, Project project, Occluded blocked) {
        for (const auto point : samples) {
            const auto p = project(point);
            if (p.z < .01f || p.x < -.05f || p.x > 1.05f || p.y < -.05f || p.y > 1.05f) continue;
            if (!blocked(point)) return true;
        }
        return false;
    }

    template <class Clear, class Hidden>
    static std::optional<SheetSpot> FirstFit(const std::vector<SheetSpot>& candidates, Clear clear, Hidden hidden) {
        const auto limit = std::min(candidates.size(), std::size_t{48});
        for (std::size_t i = 0; i < limit; ++i) {
            if (clear(candidates[i]) && hidden(candidates[i])) return candidates[i];
        }
        return {};
    }

    static SheetRect ClearRect(GridCoord cell, SheetWall wall, float along) {
        using namespace lost_sheet_detail;
        const auto at = FaceCenter(cell, wall, along);
        const auto right = Right(wall);
        const auto a = at - right * (ClearAlong * .5f);
        const auto b = at + right * (ClearAlong * .5f) - Into(wall) * ClearDeep;
        return {std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.x, b.x), std::max(a.z, b.z)};
    }

    static std::vector<SheetOpening> Openings(const LostSheetMap& map, GridCoord player, SheetPoint eye,
                                               SheetPoint velocity, SheetPoint look) {
        using namespace lost_sheet_detail;
        std::vector<SheetOpening> found;
        if (!map.IsBuilt(player)) return found;
        const auto room = map.Room(player);
        const auto heading = velocity.Length() > .5f ? velocity : look;
        const auto h = heading.Dot(heading) > 1e-6f ? heading * (1.0f / heading.Length()) : SheetPoint{};
        for (const auto a : room) {
            for (std::size_t k = 0; k < Steps.size(); ++k) {
                const auto wall = static_cast<SheetWall>(k);
                const auto b = Step(a, wall);
                if (std::find(room.begin(), room.end(), b) != room.end() || !map.IsBuilt(b) || !map.Passable(a, b)) continue;
                const auto crossing = map.Crossing(a, b);
                if (!crossing || !std::isfinite(crossing->x)) continue;
                const auto ray = *crossing - eye;
                const auto length = ray.Length();
                const auto dot = length > .0001f ? (ray * (1.0f / length)).Dot(h) : 1.0f;
                found.push_back({a, b, wall, *crossing, dot - .05f * length, length, dot >= .34202f});
            }
        }
        Rank(found.begin(), found.end(), [](const SheetOpening& a, const SheetOpening& b) {
            if (a.ahead != b.ahead) return a.ahead;
            if (a.ahead && std::abs(a.score - b.score) > 1e-5f) return a.score > b.score;
            if (!a.ahead && std::abs(a.metres - b.metres) > 1e-5f) return a.metres < b.metres;
            if (a.from != b.from) return PlanningCoordLess{}(a.from, b.from);
            return a.direction < b.direction;
        });
        return found;
    }

    static bool OpeningsClear(const LostSheetMap& map, GridCoord cell, SheetWall wall, float along) {
        using namespace lost_sheet_detail;
        constexpr auto half = FrameWidth * .5f;
        const auto left = along - half, right = along + half;
        const auto tangent = Right(wall), normal = Into(wall), center = CellCenter(cell);
        for (const auto side : {-1, 1}) {
            const auto neighbour = Step(cell, AlongWall(wall, side));
            const auto other = Step(neighbour, wall);
            if (!HasSpan(map.Edge(neighbour, other))) continue;
            const auto opening = map.Opening(neighbour, other).value_or(SheetSpan{0, CellSize});
            const auto line = EdgeFrame::For(neighbour, other);
            const auto p0 = (line.start + line.axis * opening.from - center).Dot(tangent);
            const auto p1 = (line.start + line.axis * opening.to - center).Dot(tangent);
            const auto low = std::min(p0, p1), high = std::max(p0, p1);
            if ((high < left ? left - high : low > right ? low - right : -1.0f) < 1.0f) return false;
        }
        const auto wallLine = (center + normal * (CellSize * .5f)).Dot(normal);
        for (const auto side : {-1, 1}) {
            const auto neighbour = Step(cell, AlongWall(wall, side));
            if (!HasSpan(map.Edge(cell, neighbour))) continue;
            const auto opening = map.Opening(cell, neighbour).value_or(SheetSpan{0, CellSize});
            const auto line = EdgeFrame::For(cell, neighbour);
            const auto d0 = wallLine - (line.start + line.axis * opening.from).Dot(normal);
            const auto d1 = wallLine - (line.start + line.axis * opening.to).Dot(normal);
            const auto depth = std::max(0.0f, std::min(d0, d1));
            const auto lateral = std::max(0.0f, CellSize * .5f - (side > 0 ? right : -left));
            if (SheetPoint{lateral, depth}.Length() < 1.0f) return false;
        }
        return true;
    }
    static bool SweepHits(SheetRect rect, GridCoord a, GridCoord b, bool hingeHigh) {
        using namespace lost_sheet_detail;
        const auto line = EdgeFrame::For(a, b);
        constexpr float doorWidth = 1.0f, radius = doorWidth + .05f;
        const auto hinge = line.start + line.axis * (CellSize * .5f + (hingeHigh ? .5f : -.5f));
        const auto shut = line.axis * (hingeHigh ? -1.0f : 1.0f);
        for (const auto side : {-1.0f, 1.0f}) {
            const auto swing = SheetPoint{-line.axis.z, line.axis.x} * side;
            for (auto corner = 0; corner < 4; ++corner) {
                const auto delta = SheetPoint{corner % 2 == 0 ? rect.minX : rect.maxX,
                                              corner < 2 ? rect.minZ : rect.maxZ} - hinge;
                if (delta.Dot(delta) <= radius * radius && delta.Dot(shut) >= 0 && delta.Dot(swing) >= 0) return true;
            }
            for (auto radial = 1; radial <= 8; ++radial) {
                for (auto angle = 0; angle <= 12; ++angle) {
                    constexpr auto radians = .017453292519943296f;
                    const auto rot = angle * 7.5f * radians;
                    const auto p = hinge + (shut * std::cos(rot) + swing * std::sin(rot)) * (radius * radial / 8.0f);
                    if (p.x > rect.minX && p.x < rect.maxX && p.z > rect.minZ && p.z < rect.maxZ) return true;
                }
            }
        }
        return false;
    }

    static bool SweepsClear(const LostSheetMap& map, GridCoord cell, SheetWall wall, float along) {
        using namespace lost_sheet_detail;
        const auto rect = ClearRect(cell, wall, along);
        for (const auto a : {cell, Step(cell, AlongWall(wall, -1)), Step(cell, AlongWall(wall, 1))}) {
            for (std::size_t k = 0; k < Steps.size(); ++k) {
                const auto b = Step(a, static_cast<SheetWall>(k));
                if (map.Edge(a, b) == EdgeKind::Door && SweepHits(rect, a, b, map.HingeHigh(a, b))) return false;
            }
        }
        return true;
    }

    static std::vector<SheetSpot> Candidates(const LostSheetMap& map, const std::vector<SheetOpening>& openings,
                                               std::int32_t predicted) {
        std::vector<SheetSpot> spots;
        if (predicted < 0 || static_cast<std::size_t>(predicted) >= openings.size()) return spots;
        Walls(map, openings[predicted], 0, spots);
        auto rank = 1;
        for (std::size_t i = 0; i < openings.size(); ++i) {
            if (i != static_cast<std::size_t>(predicted)) Walls(map, openings[i], rank++, spots);
        }
        return spots;
    }

private:
    static void Walls(const LostSheetMap& map, const SheetOpening& opening, std::int32_t rank, std::vector<SheetSpot>& into) {
        using namespace lost_sheet_detail;
        const auto room = map.Room(opening.into);
        if (std::any_of(room.begin(), room.end(), [&](GridCoord c) { return map.RoomExcluded(c); })) return;
        const auto wall = opening.direction;
        const auto before = into.size();
        for (const auto cell : room) {
            if (map.Edge(cell, Step(cell, wall)) != EdgeKind::Wall || !map.Routed(cell)) continue;
            for (const auto along : {0.0f, -.5f, .5f}) {
                const auto center = FaceCenter(cell, wall, along);
                const auto delta = center - opening.crossing;
                const auto distance = delta.Length();
                if (distance < 1.5f || distance > 4.0f) continue;
                constexpr auto radToDegrees = 57.29577951308232f;
                const auto degrees = std::acos(std::clamp(delta.Dot(Into(wall)) / distance, -1.0f, 1.0f)) * radToDegrees;
                if (degrees > 45 || !OpeningsClear(map, cell, wall, along) || !SweepsClear(map, cell, wall, along)) continue;
                const auto keyed = static_cast<std::int32_t>(static_cast<std::uint32_t>(cell.x) * 4 + static_cast<std::uint32_t>(wall));
                const auto hash = MapHash::Hash(map.Seed(), keyed, cell.y, 271) ^ static_cast<std::uint32_t>(along * 2 + 1);
                into.push_back({cell, wall, along, opening.from, opening.into, center, distance, degrees, hash, rank});
            }
        }
        Rank(into.begin() + static_cast<std::ptrdiff_t>(before), into.end(), [](const SheetSpot& a, const SheetSpot& b) {
            if (std::abs(a.degrees - b.degrees) > .5f) return a.degrees < b.degrees;
            const auto da = std::abs(a.metres - 2.5f), db = std::abs(b.metres - 2.5f);
            if (std::abs(da - db) > .01f) return da < db;
            return a.hash < b.hash;
        });
    }
};

class LostSheetPredictor final {
public:
    void Reset() { *this = {}; }

    std::int32_t Update(const std::vector<SheetOpening>& openings, float now) {
        if (openings.empty()) {
            Reset();
            return -1;
        }
        const auto& best = openings.front();
        std::size_t held = 0;
        if (previous_) {
            const auto at = std::find_if(openings.begin(), openings.end(),
                [&](const SheetOpening& o) { return *previous_ == std::make_pair(o.from, o.into); });
            if (at != openings.end()) held = static_cast<std::size_t>(at - openings.begin());
        }
        const auto candidate = std::make_pair(best.from, best.into);
        if (held > 0) {
            const auto& live = openings[held];
            if (!best.ahead || (live.ahead && best.score < live.score + .15f)) {
                challenger_.reset();
                return static_cast<std::int32_t>(held);
            }
            if (!challenger_ || *challenger_ != candidate) {
                challenger_ = candidate;
                since_ = now;
                return static_cast<std::int32_t>(held);
            }
            if (now - since_ < .5f) return static_cast<std::int32_t>(held);
        }
        previous_ = candidate;
        challenger_.reset();
        return 0;
    }

private:
    using Edge = std::pair<GridCoord, GridCoord>;
    std::optional<Edge> previous_, challenger_;
    float since_ = 0;
};

}  // namespace frontrooms::migration
