#pragma once

#include "FrontRoomsFurniturePile.hpp"

#include <cstddef>

/**
 * Lets a furniture pile come to rest. Unity's solver takes every piece for the box around it, so a chair that stands on its back posts hangs
 * in the air wherever its box is empty, and one may stick deep in another. Here each piece first moves out of what it runs into, the shortest
 * way; then it falls on what its real surface meets first, and leans over while its weight hangs out beyond what holds it. They touch, a few
 * millimetres deep. Only the copies of one thing in a row run through one another: that is how Unity lays them. What to put there, and about
 * where, stays the solver's.
 */
namespace frontrooms::migration {

/** A model's surface as points about two centimetres apart, in the model's own metres, and the way the surface faces at each. */
struct PilePoint {
    PileVector at, out;
};
struct PileShape {
    std::vector<PilePoint> points;
};

struct PileSettled {
    enum class End : std::uint8_t { Kept, Stands, Leans, Hangs };
    End end = End::Kept;
    float fell = 0.f, turned = 0.f;      // metres, degrees
    int holds = 0;                      // places that hold it, a hand's breadth apart
    bool joined = false;                // it stands on the floor, or runs into something that is joined itself
};

namespace pile_settle {

using pile_detail::Rotation;
using pile_detail::Up;
inline constexpr float Column = .02f, Beside = .015f, Reach = .025f, Touch = .006f, Grown = .005f, Hand = .12f;
inline constexpr int Few = 5;           // so many points may lie behind a surface before it counts as running into it

/** What lies there already: its surface points in columns two centimetres wide, each from the floor up. */
class Ground {
    struct Mark { PileVector at, out; int group; };

public:
    explicit Ground(float radius) : half(radius + 1.5f), side(static_cast<int>(half * 2.f / Column) + 1), columns(static_cast<std::size_t>(side) * side) {}

    void Add(const std::vector<PilePoint>& points, int group) {
        std::vector<std::size_t> touched;
        for (const auto& p : points)
            if (const int i = Index(p.at.x), j = Index(p.at.z); i >= 0 && j >= 0 && i < side && j < side) {
                touched.push_back(static_cast<std::size_t>(i) * side + j);
                columns[touched.back()].push_back({p.at, p.out, group});
                top = std::max(top, p.at.y);
            }
        std::sort(touched.begin(), touched.end());
        touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
        for (const auto k : touched) std::stable_sort(columns[k].begin(), columns[k].end(), [](const Mark& a, const Mark& b) { return a.at.y < b.at.y; });
    }

    /** How far a point may fall, no more than to the floor; below zero when it is in something by less than Reach. Nothing lands on a wall. */
    float Gap(PileVector p) const {
        float highest = 0.f;
        Near(p, Beside, [&](const std::vector<Mark>& column) {
            for (auto q = Above(column, p.y + Reach); q != column.begin() && (--q)->at.y > highest;)
                if (q->out.y > .3f && Under(*q, p)) { highest = q->at.y; break; }
        });
        return p.y - highest;
    }

    /** The shortest way down for any of these points. */
    float Least(const std::vector<PileVector>& under) const {
        float least = std::numeric_limits<float>::max();
        for (const auto p : under) least = std::min(least, Gap(p));
        return least;
    }

    /** Whether a surface passes right here: 1 when the point is before it, -1 when it is behind it, 0 when there is none. */
    int Crosses(PileVector p, int group = NoGroup) const {
        constexpr float Here = .011f;
        float least = Here * Here;
        int found = 0;
        if (p.y > top + Here) return 0;
        Near(p, Here, [&](const std::vector<Mark>& column) {
            for (auto q = Above(column, p.y + Here); q != column.begin() && (--q)->at.y >= p.y - Here;) {
                if (q->group == group) continue;
                const auto to = p - q->at;
                if (const float away = to.Dot(to); away < least) { least = away; found = to.Dot(q->out) < -.001f ? -1 : 1; }
            }
        });
        return found;
    }

    /** Whether more than a few of these points lie behind surfaces of other things than the copies of the same one. */
    bool RunsIn(const std::vector<PilePoint>& points, int group, int few = Few) const {
        int behind = 0;
        for (const auto& p : points)
            if (Crosses(p.at, group) < 0 && ++behind > few) return true;
        return false;
    }

    static constexpr int NoGroup = std::numeric_limits<int>::min();

private:
    int Index(float v) const { return static_cast<int>(std::floor((v + half) / Column)); }

    static std::vector<Mark>::const_iterator Above(const std::vector<Mark>& column, float height) {
        return std::upper_bound(column.begin(), column.end(), height, [](float y, const Mark& q) { return y < q.at.y; });
    }

    static bool Under(const Mark& q, PileVector p) {
        return (q.at.x - p.x) * (q.at.x - p.x) + (q.at.z - p.z) * (q.at.z - p.z) <= Beside * Beside;
    }

    template<class Visit>
    void Near(PileVector p, float away, Visit visit) const {
        for (int a = std::max(Index(p.x - away), 0), i = std::min(Index(p.x + away), side - 1); a <= i; ++a)
            for (int b = std::max(Index(p.z - away), 0), j = std::min(Index(p.z + away), side - 1); b <= j; ++b)
                if (const auto& column = columns[static_cast<std::size_t>(a) * side + b]; !column.empty()) visit(column);
    }

    float half, top = -1.f;
    int side;
    std::vector<std::vector<Mark>> columns;
};

inline std::vector<PilePoint> Posed(const PileShape& shape, PileVector at, PileRotation turn) {
    std::vector<PilePoint> out;
    out.reserve(shape.points.size());
    for (const auto& p : shape.points) out.push_back({at + turn * p.at, turn * p.out});
    return out;
}

/** Only the lowest point of each column can land on something: of a bottom, of a panel that stands on its edge, of a sheet of paper, which has but one face. */
inline std::vector<PileVector> Underside(const std::vector<PilePoint>& points) {
    int x0 = std::numeric_limits<int>::max(), z0 = x0, x1 = std::numeric_limits<int>::min(), z1 = x1;
    const auto cell = [](float v) { return static_cast<int>(std::floor(v / Column)); };
    for (const auto& [p, way] : points) {
        x0 = std::min(x0, cell(p.x)); x1 = std::max(x1, cell(p.x));
        z0 = std::min(z0, cell(p.z)); z1 = std::max(z1, cell(p.z));
    }
    if (points.empty()) return {};
    const auto wide = static_cast<std::size_t>(z1 - z0 + 1);
    std::vector<const PileVector*> lowest(static_cast<std::size_t>(x1 - x0 + 1) * wide);
    for (const auto& [p, way] : points) {
        auto& found = lowest[static_cast<std::size_t>(cell(p.x) - x0) * wide + static_cast<std::size_t>(cell(p.z) - z0)];
        if (!found || p.y < found->y) found = &p;
    }
    std::vector<PileVector> out;
    for (const auto* p : lowest)
        if (p) out.push_back(*p);
    std::sort(out.begin(), out.end(), [](auto a, auto b) { return a.x != b.x ? a.x < b.x : a.z != b.z ? a.z < b.z : a.y < b.y; });
    return out;
}

/** How deep a thing must sink for its surface to run through the other's for certain: points stand for a surface, and one may miss by a finger. */
inline float Joined(const Ground& ground, const std::vector<PileVector>& under) {
    std::vector<float> gaps;
    gaps.reserve(under.size());
    for (const auto p : under) gaps.push_back(ground.Gap(p));
    const auto sixth = gaps.begin() + std::min<std::ptrdiff_t>(5, static_cast<std::ptrdiff_t>(gaps.size()) - 1);
    std::nth_element(gaps.begin(), sixth, gaps.end());
    return std::clamp(*sixth + .004f, Grown, .018f);
}

/** How many separate places these are. */
inline int Places(const std::vector<PileVector>& points) {
    std::vector<PileVector> centres;
    for (const auto p : points)
        if (std::none_of(centres.begin(), centres.end(), [&](auto c) { return (c - p).Length() < Hand; })) centres.push_back(p);
    return static_cast<int>(centres.size());
}

/** The point of the convex outline of some points (seen from above) that is nearest to another point; none when that lies inside. */
inline std::optional<PileVector> Outside(std::vector<PileVector> points, PileVector p) {
    std::sort(points.begin(), points.end(), [](auto a, auto b) { return a.x != b.x ? a.x < b.x : a.z < b.z; });
    const auto cross = [](PileVector o, PileVector a, PileVector b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); };
    std::vector<PileVector> hull;
    for (int pass = 0; pass < 2; ++pass) {
        const auto start = hull.size();
        for (const auto q : points) {
            while (hull.size() >= start + 2 && cross(hull[hull.size() - 2], hull.back(), q) <= 0.f) hull.pop_back();
            hull.push_back(q);
        }
        hull.pop_back();
        std::reverse(points.begin(), points.end());
    }
    if (hull.empty()) hull.push_back(points.front());
    bool inside = hull.size() > 2;
    PileVector best = hull.front();
    float least = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < hull.size(); ++i) {
        const auto a = hull[i], b = hull[(i + 1) % hull.size()];
        if (cross(a, b, p) < 0.f) inside = false;
        const float dx = b.x - a.x, dz = b.z - a.z, squared = dx * dx + dz * dz;
        const float t = squared > 0.f ? std::clamp(((p.x - a.x) * dx + (p.z - a.z) * dz) / squared, 0.f, 1.f) : 0.f;
        const auto q = a + (b - a) * t;
        const float away = (q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z);
        if (away < least) { least = away; best = q; }
    }
    return inside || least < .0001f ? std::nullopt : std::optional(best);
}

/** How far a thing may lean over while it looks for a hold. */
inline float Lean(const PileKit& kit) {
    switch (kit.category) {
    case PileClass::Seat: case PileClass::Small: case PileClass::Screen: return 70.f;
    case PileClass::Tall: case PileClass::Table: return 45.f;
    default: return 20.f;
    }
}

} // namespace pile_settle

/** Moves the pieces of a plan, each after those it may lie on. The same plan always comes to rest in the same way. */
inline std::vector<PileSettled> SettleFurniturePile(std::span<const PileKit> kits, std::span<const PileShape> shapes, float radius, FurniturePilePlan& plan) {
    using namespace pile_settle;
    Ground ground(radius);
    std::vector<PileSettled> report;
    report.reserve(plan.placements.size());
    for (auto& piece : plan.placements) {
        PileSettled now;
        const auto& shape = shapes[piece.kit];
        auto at = piece.localPosition;
        auto turn = piece.rotation;
        auto points = Posed(shape, at, turn);
        const auto fall = [&](float metres) { at.y -= metres; for (auto& p : points) p.at.y -= metres; now.fell += metres; };

        const int group = piece.copyGroup >= 0 ? piece.copyGroup : -1 - static_cast<int>(report.size());
        const auto low = [&] {
            float lowest = std::numeric_limits<float>::max();
            for (const auto& p : points) lowest = std::min(lowest, p.at.y);
            return lowest;
        };
        const auto shift = [&](PileVector by) { at = at + by; for (auto& p : points) p.at = p.at + by; };
        float highest = 0.f;
        for (const auto& p : points) highest = std::max(highest, p.at.y);
        const auto within = [&](PileVector by) {
            for (const auto& p : points)
                if (std::hypot(p.at.x + by.x, p.at.z + by.z) > radius || p.at.y + by.y > std::max(plan.heightLimit, highest)) return false;
            return true;
        };
        const auto clear = [&](PileVector by, int few) {
            // A fifth of the points tells most of the ways that are not free.
            int behind = 0;
            for (std::size_t i = 0; i < points.size(); i += 5)
                if (ground.Crosses(points[i].at + by, group) < 0 && ++behind > few / 3) return false;
            behind = 0;
            for (const auto& p : points)
                if (ground.Crosses(p.at + by, group) < 0 && ++behind > few) return false;
            return true;
        };
        float slid = 0.f;
        if (piece.rest == PileRest::EdgeLean) {
            // It stands on the floor with one edge and leans only until it touches: back up from where the plan pushed it in.
            fall(low());
            const auto meant = points;
            const auto meantAt = at;
            const auto meantTurn = turn;
            for (int step = 0; step < 64 && ground.RunsIn(points, group); ++step) {
                const auto axis = (turn * Up).Cross(Up);
                if (axis.Length() < .02f) break;
                PileVector foot;
                int feet = 0;
                for (const auto& p : points)
                    if (p.at.y < .012f) { foot = foot + p.at; ++feet; }
                if (feet == 0) break;
                foot = foot * (1.f / static_cast<float>(feet));
                const auto up = Rotation(.75f, axis.Normalized());
                at = foot + up * (at - foot);
                turn = up * turn;
                points = Posed(shape, at, turn);
                fall(low());
                now.turned += .75f;
            }
            // Its foot stands in the other thing: then it leans as it was meant to, a little farther out.
            if (ground.RunsIn(points, group)) { points = meant; at = meantAt; turn = meantTurn; now.turned = 0.f; }
        }
        if (ground.RunsIn(points, group)) {
            // The shortest way out: aside or up.
            std::vector<PileVector> ways;
            for (const float far : {.02f, .04f, .06f, .09f, .12f, .16f, .21f, .27f, .34f, .42f, .52f}) {
                ways.push_back({0.f, far, 0.f});
                for (int k = 0; k < 12; ++k) ways.push_back(pile_detail::Radial(far, static_cast<float>(k) * pile_detail::Pi / 6.f));
            }
            for (const float far : {.64f, .78f, .95f, 1.15f, 1.4f}) ways.push_back({0.f, far, 0.f});
            for (const auto by : ways)
                if (within(by) && clear(by, Few)) { shift(by); break; }
        }
        std::vector<PileVector> crossed;
        bool floor = false;
        int behind = 0;
        for (const auto& p : points) {
            floor = floor || p.at.y <= Touch;
            if (const int side = ground.Crosses(p.at)) {
                crossed.push_back(p.at);
                behind += side < 0;
            }
        }
        now.holds = Places(crossed);
        // Run into one another in the plan already: the copies in a row, and what found no way out.
        bool rests = now.holds >= 2 && behind >= 4 && static_cast<int>(crossed.size()) - behind >= 4;
        float budget = Lean(kits[piece.kit]);
        const auto before = points;
        const auto atBefore = at;
        const auto turnBefore = turn;
        for (int step = 0; step < 34 && !rests; ++step) {
            const auto under = Underside(points);
            std::vector<float> gaps(under.size());
            float least = std::numeric_limits<float>::max();
            for (std::size_t i = 0; i < under.size(); ++i) least = std::min(least, gaps[i] = ground.Gap(under[i]));
            if (least > Touch) { fall(least); for (auto& g : gaps) g -= least; }
            std::vector<PileVector> held;
            for (std::size_t i = 0; i < under.size(); ++i)
                if (gaps[i] <= Touch) held.push_back(under[i]);
            now.holds = Places(held);
            PileVector weight;
            for (const auto& p : points) weight = weight + p.at;
            weight = weight * (1.f / static_cast<float>(points.size()));
            const auto edge = Outside(held, weight);
            if (!edge) { rests = true; now.end = now.turned > .5f ? PileSettled::End::Leans : PileSettled::End::Stands; break; }
            // It tips over the edge of what holds it until something else stops it.
            PileVector way{weight.x - edge->x, 0.f, weight.z - edge->z};
            way = way.Normalized();
            PileVector pivot = *edge;
            float nearest = std::numeric_limits<float>::max();
            for (const auto h : held)
                if (const float d = std::hypot(h.x - edge->x, h.z - edge->z); d < nearest) { nearest = d; pivot.y = h.y; }
            float angle = std::numeric_limits<float>::max();
            for (std::size_t i = 0; i < under.size(); ++i)
                if (const float out = (under[i] - pivot).Dot(way); out > .01f) angle = std::min(angle, std::max(gaps[i], 0.f) / out);
            angle = std::max(std::min(std::atan(angle) * pile_detail::RadToDeg, 7.f), .15f);
            if (angle > budget) break;
            budget -= angle;
            const auto tip = Rotation(angle, Up.Cross(way));
            const auto wasAt = at;
            const auto wasTurn = turn;
            const auto was = points;
            at = pivot + tip * (at - pivot);
            turn = tip * turn;
            points = Posed(shape, at, turn);
            if (ground.RunsIn(points, group, Few * 6)) {
                at = wasAt; turn = wasTurn; points = was;
                // It cannot tip over, so it slides off, unless its flank meets something there: then that holds it as well.
                const auto off = way * .04f + Up * .012f;
                if (slid < .6f && within(off) && clear(off, Few * 3)) {
                    shift(off);
                    slid += .04f;
                    continue;
                }
                rests = true;
                now.end = PileSettled::End::Leans;
                break;
            }
            now.turned += angle;
        }
        for (const auto& p : points)
            if (std::hypot(p.at.x, p.at.z) > radius + .03f && now.turned > 0.f) { rests = false; break; }
        if (!rests) {
            // Nothing within reach would stop it: it stays as it was meant to lie, and sinks in until it is held in more than one place.
            points = before; at = atBefore; turn = turnBefore;
            now = {};
            const auto under = Underside(points);
            std::vector<std::pair<float, PileVector>> met;
            for (const auto p : under) met.push_back({ground.Gap(p), p});
            std::stable_sort(met.begin(), met.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            float depth = met.front().first;
            std::vector<PileVector> held;
            for (const auto& [gap, p] : met) {
                if (gap > met.front().first + .012f) break;
                held.push_back(p);
                if (const int places = Places(held); places > now.holds) { now.holds = places; depth = gap; }
                if (now.holds >= 3) break;
            }
            fall(depth);
            now.end = PileSettled::End::Hangs;
        }
        if (now.end != PileSettled::End::Kept) {
            float lowest = std::numeric_limits<float>::max();
            for (const auto& p : points) lowest = std::min(lowest, p.at.y);
            if (lowest > .02f) fall(Joined(ground, Underside(points)));
        }
        if (const float lowest = low(); lowest < -.002f) fall(lowest);
        // Whatever happened, in the end it touches the floor or runs into what lies below.
        for (int more = 0; !now.joined; ++more) {
            int inside = 0, beside = 0;
            for (const auto& p : points) {
                const int side = ground.Crosses(p.at);
                inside += side < 0;
                beside += side > 0;
                now.joined = now.joined || p.at.y <= .012f;
            }
            now.joined = now.joined || inside >= 3 || more >= 1 && inside + beside >= 3;
            if (now.joined || more == 40) break;
            fall(more < 3 ? .005f : std::max(ground.Least(Underside(points)), 0.f) + .005f);
        }
        piece.localPosition = at;
        piece.rotation = turn;
        ground.Add(points, group);
        report.push_back(now);
    }
    return report;
}

} // namespace frontrooms::migration
