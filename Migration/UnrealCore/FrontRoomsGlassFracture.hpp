#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <limits>
#include <span>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// Which pieces a struck window breaks into, after the original's FrontRoomsGlassFractureJob. Cracks run out from the impact,
// kink and fork; ring cracks join them; every face between them is a piece. Slivers go back to their neighbours, long daggers
// split, and the frame keeps some of its glass as teeth. The same strike gives the same glass every time, on Windows to the
// last bit of the original's; the maths library of another system may round the last digit of a sine differently.
// The order of every sum, draw and comparison is the original's, because another order is another pattern.
// Lengths are metres from the middle of the pane, x across and y up, unless a name says otherwise.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wignored-pragmas"
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#endif
#pragma float_control(precise, on, push)
#if defined(__clang__)
// "Precise" alone still lets an ARM processor fuse a product into the sum that follows, which rounds differently.
#pragma STDC FP_CONTRACT OFF
#endif

namespace frontrooms::migration::glass_fracture {

struct Point final { double x = 0., y = 0.; };
using Outline = std::vector<Point>;

enum class Side : std::uint8_t { Bottom, Left, Right, Top };      // equal contacts are settled in this order
using Sides = std::array<double, 4>;

inline constexpr double Pi = 3.14159265358979323846, TwoPi = 2. * Pi;

// The original's 6 mm annealed glass on the desktop. Angles are degrees, times milliseconds.
struct Glass final {
    static constexpr double Width = 1.391, Height = 1.642, Thickness = .006, Bevel = .0003, CentreUp = 1.175;
    static constexpr double StopAcross = .6835, StopTop = 1.9835, StopBottom = .3665;       // where the frame starts to hide it
    static constexpr double ClearAcross = .600, ClearTop = 1.900, ClearBottom = .390;       // nothing stays inside this
    static constexpr double ImpactFromStop = .2;
    static constexpr int RadialsMin = 8, RadialsMax = 12;
    static constexpr double RadialJitter = .30, CoreRadius = .010, CoreJitter = .30, CoreMax = .0145;
    static constexpr double Ring1 = .030, RingGrowth = 1.55, RingGrowthJitter = .10, RingJitter = .12;
    static constexpr double Kink = 2., Lane = .40, StrongKinkShare = .15, StrongKinkMin = 4., StrongKinkMax = 7.;
    static constexpr int ForkFromRing = 2;
    static constexpr double ForkMinGap = .30, ForkShare = .30, ForkChildMin = .35, ForkChildMax = .60;
    static constexpr double ForkParentMin = .04, ForkParentMax = .12, ForkMaxToStop = .80, ForkWide = .16, ForkWideShare = .85;
    static constexpr double ChordInner = .97, ChordOuter = .45, ChordMinWedge = .012, Apart = .004, ApartShare = .05;
    static constexpr int FirstCracksMin = 5, FirstCracksMax = 8;
    static constexpr double FirstReachMin = .25, FirstReachMax = .35;
    static constexpr double DaggerMax = .90, DaggerSplitMin = .40, DaggerSplitMax = .60, DaggerTilt = 20.;
    static constexpr Sides ToothKept = {.65, .80, .80, .75};
    static constexpr double ToothPointed = .65, ToothMaxLength = .30, ToothShownMin = .006, ToothSplitTilt = 25.;
    static constexpr double CornerShare = .85, CornerLegMin = .9, CornerLegMax = 1.9;
    static constexpr double SmallestPiece = 1.e-4, MergeArea = 400.e-4;
    static constexpr double TiltMin = .2, TiltMax = .8, PushMin = .0005, PushMax = .003, PoseFalloff = .35, TiltAxisJitter = 35.;
    static constexpr double InnerReach = .15, MiddleFrom = 30., MiddleTo = 120., OuterFrom = 120., OuterTo = 300.;
    static constexpr double SpeedMin = 2., SpeedMax = 4., SpeedFalloff = .25;
    static constexpr int MostPieces = 150, FirstChipsMin = 6, FirstChipsMax = 12, SecondChipsMin = 10, SecondChipsMax = 20;
};

// ---- numbers

// PCG32, keyed by the pane's seed and by what is being decided, so that no decision shifts another one.
class Draw final {
public:
    template<class... Keys> explicit Draw(std::uint32_t seed, Keys... keys) {
        std::uint64_t key = Mix(Start, seed);
        ((key = Mix(key, static_cast<std::int64_t>(keys))), ...);
        step = Split(key ^ 0xDA3E39CB94B95BDBull) << 1 | 1u;
        Next();
        state += key;
        Next();
    }

    std::uint32_t Next() {
        const std::uint64_t old = state;
        state = old * 6364136223846793005ull + step;
        return std::rotr(static_cast<std::uint32_t>((old >> 18 ^ old) >> 27), static_cast<int>(old >> 59));
    }
    double Unit() { return (Next() >> 8) * (1. / 16777216.); }
    double Between(double low, double high) { return low + (high - low) * Unit(); }
    int Whole(int low, int high) { return low + static_cast<int>(Next() % static_cast<std::uint32_t>(high - low + 1)); }

    static std::uint64_t Key(std::int64_t a, std::int64_t b, std::int64_t c) { return Mix(Mix(Mix(Start, a), b), c); }

private:
    static constexpr std::uint64_t Start = 0x6A09E667F3BCC908ull;
    std::uint64_t state = 0, step = 0;

    static std::uint64_t Split(std::uint64_t x) {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ x >> 27) * 0x94D049BB133111EBull;
        return x ^ x >> 31;
    }
    static std::uint64_t Mix(std::uint64_t key, std::int64_t value) { return Split(key ^ static_cast<std::uint64_t>(value)); }
};

inline double Radians(double degrees) { return degrees * (Pi / 180.); }

// The length of (x, y) without the last digit's doubt of the library's hypot: scaled, squared and summed without loss, then
// corrected once.
inline double Length(double x, double y) {
    x = std::abs(x);
    y = std::abs(y);
    const double most = x > y ? x : y;
    if (x == 0. || y == 0.) return most;
    int exponent = 0;
    std::frexp(most, &exponent);
    const double scale = std::ldexp(1., -exponent);
    double whole = 1., low = 0., lost = 0.;
    const auto add = [&](double a, double b) {
        const double at = a * 134217729., aHigh = at - (at - a), aLow = a - aHigh;
        const double bt = b * 134217729., bHigh = bt - (bt - b), bLow = b - bHigh;
        const double p = aHigh * bHigh, q = aHigh * bLow + aLow * bHigh, product = p + q;
        const double sum = whole + product;
        low += p - product + q + aLow * bLow;
        lost += product - (sum - whole);
        whole = sum;
    };
    add(x * scale, x * scale);
    add(y * scale, y * scale);
    double root = std::sqrt(whole - 1. + (low + lost));
    add(-root, root);
    root += (whole - 1. + (low + lost)) / (2. * root);
    return root / scale;
}

// The nearest multiple of 1/scale to the exact value of x, ties to even.
inline double Rounded(double x, std::uint64_t scale = 10000000u) {
    int exponent = 0;
    const double fraction = std::frexp(std::abs(x), &exponent);
    const auto digits = static_cast<std::uint64_t>(std::ldexp(fraction, 53));
    const int behind = 21 - exponent;                              // bits of the upper half that lie behind the point
    if (behind < 1) return x;
    if (behind > 62) return 0.;
    const std::uint64_t low = (digits & 0xffffffffu) * scale, high = (digits >> 32) * scale + (low >> 32);
    const std::uint64_t half = 1ull << (behind - 1), rest = high & ((half << 1) - 1);
    std::uint64_t whole = high >> behind;
    if (rest > half || (rest == half && ((low & 0xffffffffu) != 0 || (whole & 1)))) ++whole;
    const double result = static_cast<double>(whole) / static_cast<double>(scale);
    return x < 0. && whole ? -result : result;
}
inline Point Rounded(Point p) { return {Rounded(p.x), Rounded(p.y)}; }

inline std::int64_t NearestEven(double x) {
    const double down = std::floor(x), over = x - down;
    const auto whole = static_cast<std::int64_t>(down);
    return over > .5 || (over == .5 && (whole & 1)) ? whole + 1 : whole;
}

// The neighbours of one crossing in the order a Python set yields them. The walk round the faces follows it.
class Neighbours final {
public:
    void Add(int key) {
        if (!Insert(slots, key)) return;
        if (++count * 5 < (slots.size() - 1) * 3) return;
        std::size_t size = 8;
        while (size <= count * 4) size *= 2;
        std::vector<int> wider(size, -1);
        for (const int old : slots) if (old >= 0) Insert(wider, old);
        slots = std::move(wider);
    }
    std::vector<int> InOrder() const {
        std::vector<int> order;
        for (const int key : slots) if (key >= 0) order.push_back(key);
        return order;
    }

private:
    std::vector<int> slots = std::vector<int>(8, -1);
    std::size_t count = 0;

    static bool Insert(std::vector<int>& table, int key) {
        const std::uint64_t mask = table.size() - 1;
        std::uint64_t rest = static_cast<std::uint64_t>(key), at = rest & mask;
        for (;;) {
            const std::uint64_t last = at + 9 <= mask ? at + 9 : at;
            for (std::uint64_t slot = at; slot <= last; ++slot) {
                if (table[slot] < 0) { table[slot] = key; return true; }
                if (table[slot] == key) return false;
            }
            rest >>= 5;
            at = (at * 5 + 1 + rest) & mask;
        }
    }
};

// ---- outlines, counter-clockwise

inline double Area(std::span<const Point> outline) {
    double sum = 0.;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const Point p = outline[i], q = outline[(i + 1) % outline.size()];
        sum += p.x * q.y - q.x * p.y;
    }
    return .5 * sum;
}

inline Point Centroid(std::span<const Point> outline) {
    const double area = Area(outline);
    double x = 0., y = 0.;
    if (std::abs(area) < 1.e-18) {
        for (const Point p : outline) { x += p.x; y += p.y; }
        return {x / static_cast<double>(outline.size()), y / static_cast<double>(outline.size())};
    }
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const Point p = outline[i], q = outline[(i + 1) % outline.size()];
        const double f = p.x * q.y - q.x * p.y;
        x += (p.x + q.x) * f;
        y += (p.y + q.y) * f;
    }
    return {x / (6. * area), y / (6. * area)};
}

// Keeps a x + b y <= c.
inline Outline Clip(std::span<const Point> outline, double a, double b, double c) {
    Outline kept;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const Point p = outline[i], q = outline[(i + 1) % outline.size()];
        const double dp = a * p.x + b * p.y - c, dq = a * q.x + b * q.y - c;
        if (dp <= 0.) kept.push_back(p);
        if ((dp < 0. && 0. < dq) || (dq < 0. && 0. < dp)) {
            const double t = dp / (dp - dq);
            kept.push_back({p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t});
        }
    }
    return kept;
}

inline Outline ClipToBox(std::span<const Point> outline, double x0, double x1, double y0, double y1) {
    Outline kept(outline.begin(), outline.end());
    const std::array<std::array<double, 3>, 4> edges{{{1., 0., x1}, {-1., 0., -x0}, {0., 1., y1}, {0., -1., -y0}}};
    for (const auto& [a, b, c] : edges) {
        kept = Clip(kept, a, b, c);
        if (kept.size() < 3) return {};
    }
    return kept;
}

// Without repeated points and points on a straight run.
inline Outline Cleaned(std::span<const Point> outline) {
    constexpr double Near = 1.e-9, Straight = 1.e-13;
    Outline kept;
    for (const Point p : outline)
        if (kept.empty() || std::abs(p.x - kept.back().x) > Near || std::abs(p.y - kept.back().y) > Near) kept.push_back(p);
    while (kept.size() > 1 && std::abs(kept[0].x - kept.back().x) <= Near && std::abs(kept[0].y - kept.back().y) <= Near)
        kept.pop_back();
    for (bool changed = true; changed && kept.size() > 3;) {
        changed = false;
        const std::size_t n = kept.size();
        for (std::size_t i = 0; i < n; ++i) {
            const Point a = kept[(i + n - 1) % n], b = kept[i], c = kept[(i + 1) % n];
            const double cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
            const double dot = (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y);
            if (std::abs(cross) > Straight || dot <= 0.) continue;
            kept.erase(kept.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            break;
        }
    }
    return kept;
}

inline bool IsConvex(std::span<const Point> outline) {
    const std::size_t n = outline.size();
    if (n < 3) return false;
    for (std::size_t i = 0; i < n; ++i) {
        const Point a = outline[(i + n - 1) % n], b = outline[i], c = outline[(i + 1) % n];
        if ((b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x) < -1.e-12) return false;
    }
    return Area(outline) > 0.;
}

inline double Turn(Point a, Point b, Point c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

// Whether two cracks without a common end touch or cross.
inline bool Cross(Point p1, Point p2, Point p3, Point p4) {
    constexpr double Flat = 1.e-14;
    const auto on = [](Point a, Point b, Point c) {
        return std::min(a.x, b.x) - 1.e-12 <= c.x && c.x <= std::max(a.x, b.x) + 1.e-12 &&
            std::min(a.y, b.y) - 1.e-12 <= c.y && c.y <= std::max(a.y, b.y) + 1.e-12;
    };
    const double d1 = Turn(p3, p4, p1), d2 = Turn(p3, p4, p2), d3 = Turn(p1, p2, p3), d4 = Turn(p1, p2, p4);
    if (((d1 > Flat && d2 < -Flat) || (d1 < -Flat && d2 > Flat)) && ((d3 > Flat && d4 < -Flat) || (d3 < -Flat && d4 > Flat)))
        return true;
    return (std::abs(d1) <= Flat && on(p3, p4, p1)) || (std::abs(d2) <= Flat && on(p3, p4, p2)) ||
        (std::abs(d3) <= Flat && on(p1, p2, p3)) || (std::abs(d4) <= Flat && on(p1, p2, p4));
}

struct Span final { double length = 0.; std::size_t from = 0, to = 0; };

inline Span Longest(std::span<const Point> outline) {
    Span best;
    for (std::size_t i = 0; i < outline.size(); ++i)
        for (std::size_t j = i + 1; j < outline.size(); ++j)
            if (const double d = Length(outline[i].x - outline[j].x, outline[i].y - outline[j].y); d > best.length) best = {d, i, j};
    return best;
}

inline Outline Hull(Outline points) {
    const auto before = [](Point a, Point b) { return a.x != b.x ? a.x < b.x : a.y < b.y; };
    std::sort(points.begin(), points.end(), before);
    points.erase(std::unique(points.begin(), points.end(), [](Point a, Point b) { return a.x == b.x && a.y == b.y; }), points.end());
    if (points.size() < 3) return points;
    const auto chain = [](auto from, auto to) {
        Outline side;
        for (; from != to; ++from) {
            while (side.size() >= 2 && Turn(side[side.size() - 2], side.back(), *from) <= 0) side.pop_back();
            side.push_back(*from);
        }
        side.pop_back();
        return side;
    };
    Outline hull = chain(points.begin(), points.end());
    const Outline upper = chain(points.rbegin(), points.rend());
    hull.insert(hull.end(), upper.begin(), upper.end());
    return hull;
}

// How far it is from a point in a box to its edge.
inline double ToEdge(double x, double y, double dx, double dy, double x0, double x1, double y0, double y1) {
    double t = std::numeric_limits<double>::infinity();
    if (dx > 1.e-15) t = std::min(t, (x1 - x) / dx);
    else if (dx < -1.e-15) t = std::min(t, (x0 - x) / dx);
    if (dy > 1.e-15) t = std::min(t, (y1 - y) / dy);
    else if (dy < -1.e-15) t = std::min(t, (y0 - y) / dy);
    return std::max(t, 0.);
}

// ---- the pattern

struct Piece final {
    enum class Kind : std::uint8_t { Core, Shard, Tooth };         // the core is crushed; teeth stay in the frame
    Kind kind = Kind::Shard;
    int ring = 0, wave = 0;                                        // which ring it lies in; 0 to 2, how late it lets go
    Outline outline;
    Point centre;
    double area = 0.;
    Point pivot, axis{1., 0.};                                     // how it leans once the pane has separated
    double lean = 0., push = 0.;
    double milliseconds = 0., speed = 0.;                          // when it lets go, and how fast
};

struct Pattern final {
    std::uint32_t seed = 0;
    int away = 1;                                                  // +1 when the glass flies towards +z
    Point impact;
    std::vector<Piece> pieces;                                     // core, shards, teeth, each from the impact outwards
    std::vector<Outline> firstCracks;
    std::vector<Point> firstChips, secondChips;                    // where small bits come off the new cracks
    Outline crater;
    double craterRadius = 0.;
};

class Generator final {
public:
    // The impact is measured across from the window's middle and up from the floor. Side is +1 when the blow goes towards +z.
    Generator(std::uint32_t windowSeed, double across, double up, double degrees, int side)
        : seed(windowSeed), away(side >= 0 ? 1 : -1), turn(Radians(degrees)) {
        hx = Glass::Width / 2.;
        hy = Glass::Height / 2.;
        const double top = Glass::CentreUp + Glass::Height / 2, bottom = Glass::CentreUp - Glass::Height / 2;
        pocket = {Glass::StopBottom - bottom, hx - Glass::StopAcross, hx - Glass::StopAcross, top - Glass::StopTop};
        band = {Glass::ClearBottom - bottom, hx - Glass::ClearAcross, hx - Glass::ClearAcross, top - Glass::ClearTop};
        stop = Inside(pocket);
        clear = Inside(band);
        ix = std::min(std::max(across, stop.x0 + Glass::ImpactFromStop), stop.x1 - Glass::ImpactFromStop);
        iy = std::min(std::max(up - Glass::CentreUp, stop.y0 + Glass::ImpactFromStop), stop.y1 - Glass::ImpactFromStop);
    }

    // False when no attempt gave a sound pattern; the original never saw that happen.
    bool Run(Pattern& result) {
        for (int attempt = 0; attempt < 96; ++attempt)
            if (Build()) { Finish(result); return true; }
        return false;
    }

private:
    enum Stream { Tracks = 1, Core, RingSizes, ForkAt, ChordAt, KinkAt, First, Teeth, SplitAt, Level2, PoseAt, ChipAt };

    struct Box final { double x0, x1, y0, y1; };
    struct Key final {                                             // a ring and the two cracks beside what is meant
        int ring = 0, a = 0, b = 0;
        auto operator<=>(const Key&) const = default;
    };
    struct KeyHash final {
        std::size_t operator()(const Key& k) const { return static_cast<std::size_t>(Draw::Key(k.ring, k.a, k.b)); }
    };
    struct Owner final { enum Kind { Track, Chord, Core, Outer } kind; Key key; };
    struct Event final { double radius, bend; std::size_t chord; bool first; };
    struct Track final {
        int id, parent;
        std::vector<int> points;
        double x, y, heading, low, high;                           // low and high bound its lane
        bool initial;
        std::vector<Event> events;
    };
    struct Chord final { Key key; double from, to; int start = -1, end = -1; };
    struct Fork final { Key key; int child; };
    struct Edge final { int from, to; Owner owner; };
    struct Face final { Outline outline; bool core; std::vector<int> around; };
    struct Part final { Piece::Kind kind; Outline outline; };

    std::uint32_t seed;
    int away;
    double turn, hx, hy, ix, iy;
    Sides pocket, band;                                            // how deep the frame hides the glass, and how far teeth may show
    Box stop, clear;

    // What repairs left out or damped; it carries over from one attempt to the next.
    std::unordered_set<Key, KeyHash> noChord, noFork;
    std::unordered_map<int, double> kinkOf;
    double kinks = 1.;

    double reach = 0.;
    int count = 0;
    std::vector<double> rings, angles;
    std::vector<Point> points;                                     // from the impact
    std::deque<Track> tracks;
    std::vector<Track*> active;                                    // in turning order
    std::unordered_map<int, Track*> byId;
    std::vector<int> core;
    std::vector<Chord> chords;
    std::vector<Fork> forks;
    std::vector<Edge> edges;
    std::unordered_map<std::uint64_t, std::size_t> edgeOf;
    std::vector<int> touched;
    std::vector<Neighbours> beside;
    std::deque<Face> faceStore;
    std::vector<Face*> faces;
    std::vector<Part> parts;

    Box Inside(const Sides& d) const {
        return {-hx + d[static_cast<int>(Side::Left)], hx - d[static_cast<int>(Side::Right)],
            -hy + d[static_cast<int>(Side::Bottom)], hy - d[static_cast<int>(Side::Top)]};
    }

    bool Build() {
        Begin();
        for (std::size_t ring = 1; ring + 1 < rings.size(); ++ring) if (!Ring(static_cast<int>(ring))) return Damp();
        if (!Close()) return Damp();
        if (RepairCrossing()) return false;
        if (!CutFaces()) return Damp();
        if (RepairSlivers()) return false;
        CutParts();
        return !RepairCount();
    }
    bool Damp() { kinks *= .5; return false; }

    // ---- cracks

    int AddPoint(double x, double y) {
        points.push_back({x, y});
        return static_cast<int>(points.size()) - 1;
    }
    Track& AddTrack(int id, int parent, int point, double x, double y, double heading, double low, double high, bool initial) {
        Track& track = tracks.emplace_back(Track{id, parent, {point}, x, y, heading, low, high, initial, {}});
        byId[id] = &track;
        return track;
    }

    double ToStop(double heading) const {
        return ToEdge(ix, iy, std::cos(heading), std::sin(heading), stop.x0, stop.x1, stop.y0, stop.y1);
    }
    double Apart(int ring) const { return std::max(Glass::Apart, Glass::ApartShare * rings[ring]); }

    // How far a crack still runs to a radius; negative when it never gets there.
    static double Way(const Track& t, double radius) {
        const double along = t.x * std::cos(t.heading) + t.y * std::sin(t.heading);
        const double inside = along * along - (t.x * t.x + t.y * t.y - radius * radius);
        return inside < 0. ? -std::numeric_limits<double>::infinity() : -along + std::sqrt(inside);
    }
    static bool Advance(Track& t, double radius) {
        const double way = Way(t, radius);
        if (way <= 1.e-9) return false;
        t.x = t.x + std::cos(t.heading) * way;
        t.y = t.y + std::sin(t.heading) * way;
        return true;
    }
    // A crack never leaves its lane, and never bends the other way than asked.
    static void Bend(Track& t, double by) {
        double to = t.heading + by;
        if (by > 0.) to = std::min(to, std::max(t.heading, t.high));
        else if (by < 0.) to = std::max(to, std::min(t.heading, t.low));
        t.heading = to;
    }
    static double Gap(const Track& a, const Track& b, bool wraps) { return (b.heading + (wraps ? TwoPi : 0.)) - a.heading; }

    void Begin() {
        reach = Length(-hx - ix, -hy - iy);
        reach = std::max(reach, Length(hx - ix, -hy - iy));
        reach = std::max(reach, Length(hx - ix, hy - iy));
        reach = std::max(reach, Length(-hx - ix, hy - iy));
        points.clear();
        tracks.clear();
        active.clear();
        byId.clear();
        chords.clear();
        forks.clear();
        rings = {Glass::CoreRadius, Glass::Ring1};
        for (int ring = 1; rings.back() < reach; ++ring)
            rings.push_back(rings.back() * Glass::RingGrowth *
                Draw(seed, RingSizes, ring).Between(1. - Glass::RingGrowthJitter, 1. + Glass::RingGrowthJitter));

        count = Draw(seed, Tracks).Whole(Glass::RadialsMin, Glass::RadialsMax);
        angles.clear();
        std::vector<double> radii;
        for (int i = 0; i < count; ++i)
            angles.push_back(turn + (i + Draw(seed, Tracks, 1, i).Between(-Glass::RadialJitter, Glass::RadialJitter)) * TwoPi / count);
        for (int i = 0; i < count; ++i)
            radii.push_back(Glass::CoreRadius * (1. + Draw(seed, Core, i).Between(-Glass::CoreJitter, Glass::CoreJitter)));
        // No corner of the crushed core may bend inwards, and it stays under 15 mm.
        for (int pass = 0; pass < 4 * count; ++pass) {
            bool done = true;
            for (int i = 0; i < count; ++i) {
                const int before = (i - 1 + count) % count, after = (i + 1) % count;
                const double ax = radii[before] * std::cos(angles[before]), ay = radii[before] * std::sin(angles[before]);
                const double bx = radii[after] * std::cos(angles[after]), by = radii[after] * std::sin(angles[after]);
                const double ux = std::cos(angles[i]), uy = std::sin(angles[i]), ex = bx - ax, ey = by - ay;
                const double across = ux * ey - uy * ex;
                if (std::abs(across) < 1.e-15) continue;
                const double t = (ax * ey - ay * ex) / across;
                if (radii[i] < t * 1.02) { radii[i] = t * 1.02; done = false; }
            }
            if (done) break;
        }
        if (const double most = *std::max_element(radii.begin(), radii.end()); most > Glass::CoreMax)
            for (double& radius : radii) radius = radius * Glass::CoreMax / most;

        core.clear();
        for (int i = 0; i < count; ++i) {
            const double left = i > 0 ? angles[i] - angles[i - 1] : angles[0] - (angles[count - 1] - TwoPi);
            const double right = i + 1 < count ? angles[i + 1] - angles[i] : (angles[0] + TwoPi) - angles[i];
            const double x = radii[i] * std::cos(angles[i]), y = radii[i] * std::sin(angles[i]);
            core.push_back(AddPoint(x, y));
            active.push_back(&AddTrack(i, -1, core.back(), x, y, angles[i], angles[i] - Glass::Lane * left,
                angles[i] + Glass::Lane * right, true));
        }
    }

    bool Ring(int ring) {
        if (ring >= Glass::ForkFromRing) {
            const double low = (rings[ring - 1] * (1. + Glass::RingJitter) + .5 * Apart(ring - 1)) * 1.02;
            const double high = (rings[ring] * (1. - Glass::RingJitter) - .5 * Apart(ring)) * .98;
            if (high > low && !AddForks(ring, low, high)) return false;
        }
        return AddChords(ring);
    }

    bool AddForks(int ring, double low, double high) {
        struct Plan { Track *a, *b; bool wraps; Key key; double side, radius, child, parent, gap; };
        std::vector<Plan> plans;
        std::unordered_set<int> used;
        const std::size_t n = active.size();
        for (std::size_t i = 0; i < n; ++i) {
            Track &a = *active[i], &b = *active[(i + 1) % n];
            const bool wraps = i + 1 == n;
            const Key key{ring, a.id, b.id};
            Draw draw(seed, ForkAt, ring, a.id, b.id);
            const double chance = draw.Unit(), side = draw.Unit(), at = draw.Unit(), child = draw.Unit(), parent = draw.Unit();
            const double gap = Gap(a, b, wraps), width = rings[ring] * gap;
            double share = Glass::ForkShare;
            if (width > Glass::ForkWide)
                share += (Glass::ForkWideShare - share) * std::min(1., (width - Glass::ForkWide) / Glass::ForkWide);
            const bool open = gap > Glass::ForkMinGap || (width > Glass::ForkWide && gap > .10);
            if (!open || chance >= share || noFork.contains(key) || used.contains(a.id) || used.contains(b.id)) continue;
            const double radius = low + at * (high - low), middle = a.heading + .5 * gap;
            if (radius > Glass::ForkMaxToStop * ToStop(middle)) continue;
            used.insert(a.id);
            used.insert(b.id);
            plans.push_back({&a, &b, wraps, key, side, radius, child, parent, gap});
        }
        for (const Plan& plan : plans) {
            Track &a = *plan.a, &b = *plan.b;
            Track& parent = plan.side < .5 ? a : b;
            const double s = &parent == &a ? 1. : -1.;
            if (!Advance(parent, plan.radius)) return false;
            const int point = AddPoint(parent.x, parent.y);
            parent.points.push_back(point);
            const double childShare = Glass::ForkChildMin + plan.child * (Glass::ForkChildMax - Glass::ForkChildMin);
            const double parentShare = Glass::ForkParentMin + plan.parent * (Glass::ForkParentMax - Glass::ForkParentMin);
            const double heading = parent.heading + s * plan.gap * childShare, margin = .08 * plan.gap;
            Bend(parent, -s * plan.gap * parentShare);
            const int id = 1000 + static_cast<int>(Draw::Key(plan.key.ring, plan.key.a, plan.key.b) & 0x7FFFFFFu);
            Track* child = nullptr;
            if (s > 0) {
                const double toParent = .5 * (parent.heading + heading);
                const double toOther = .5 * (heading + b.heading + (plan.wraps ? TwoPi : 0.));
                parent.high = std::min(parent.high, toParent - margin);
                child = &AddTrack(id, parent.id, point, parent.x, parent.y, heading, toParent + margin, toOther - margin, false);
                b.low = std::max(b.low, plan.wraps ? toOther + margin - TwoPi : toOther + margin);
            } else {
                const double other = a.heading - (plan.wraps ? TwoPi : 0.);
                const double toParent = .5 * (heading + parent.heading), toOther = .5 * (other + heading);
                parent.low = std::max(parent.low, toParent + margin);
                child = &AddTrack(id, parent.id, point, parent.x, parent.y, heading, toOther + margin, toParent - margin, false);
                a.high = std::min(a.high, plan.wraps ? toOther - margin + TwoPi : toOther - margin);
                if (plan.wraps) {
                    child->heading += TwoPi;
                    child->low += TwoPi;
                    child->high += TwoPi;
                }
            }
            forks.push_back({plan.key, id});
            const auto place = std::find(active.begin(), active.end(), &parent);
            if (s > 0) active.insert(place + 1, child);
            else if (plan.wraps) active.push_back(child);
            else active.insert(place, child);
        }
        // Headings keep rising from the first crack on.
        const double base = active[0]->heading;
        for (Track* t : active) {
            while (t->heading < base - 1.e-9) { t->heading += TwoPi; t->low += TwoPi; t->high += TwoPi; }
            while (t->heading >= base + TwoPi - 1.e-9) { t->heading -= TwoPi; t->low -= TwoPi; t->high -= TwoPi; }
        }
        return true;
    }

    bool AddChords(int ring) {
        constexpr double Jitter = Glass::RingJitter;
        const std::size_t n = active.size();
        for (Track* t : active) t->events.clear();
        for (std::size_t i = 0; i < n; ++i) {
            Track &a = *active[i], &b = *active[(i + 1) % n];
            const Key key{ring, a.id, b.id};
            Draw draw(seed, ChordAt, ring, a.id, b.id);
            const double chance = draw.Unit(), fromAt = draw.Unit(), toAt = draw.Unit();
            const double middle = a.heading + .5 * Gap(a, b, i + 1 == n);
            const double edge = std::max(ToStop(middle), Glass::Ring1 * 1.0001);
            const double out = edge <= Glass::Ring1 ? 0.
                : std::min(1., std::max(0., std::log(rings[ring] / Glass::Ring1) / std::log(edge / Glass::Ring1)));
            const double share = Glass::ChordInner + (Glass::ChordOuter - Glass::ChordInner) * out;
            if (chance >= share || noChord.contains(key) || rings[ring] * (1. - Jitter) > reach) continue;
            double from = rings[ring] * (1. - Jitter + 2. * Jitter * fromAt), to = rings[ring] * (1. - Jitter + 2. * Jitter * toAt);
            // A ring crack runs across its wedge: never in a thin one, and never steeper than about 48 degrees.
            const double wayA = Way(a, rings[ring]), wayB = Way(b, rings[ring]);
            if (std::isinf(wayA) || std::isinf(wayB)) continue;
            const Point pa{a.x + std::cos(a.heading) * wayA, a.y + std::sin(a.heading) * wayA};
            const Point pb{b.x + std::cos(b.heading) * wayB, b.y + std::sin(b.heading) * wayB};
            const double width = Length(pa.x - pb.x, pa.y - pb.y);
            if (width < std::max(Glass::ChordMinWedge, 2.5 * Apart(ring))) continue;
            const double limit = .5 * width;
            if (std::abs(from - to) > limit) {
                const double mean = .5 * (from + to);
                const bool rises = from < to;
                from = rises ? mean - .5 * limit : mean + .5 * limit;
                to = rises ? mean + .5 * limit : mean - .5 * limit;
            }
            a.events.push_back({from, -1., chords.size(), true});
            b.events.push_back({to, 1., chords.size(), false});
            chords.push_back({key, from, to});
        }
        for (Track* t : active) {
            auto& events = t->events;
            if (events.empty()) continue;
            if (events.size() == 2) {
                // The ring cracks on the two sides of a crack end at visibly different points.
                if (events[1].radius < events[0].radius) std::swap(events[0], events[1]);
                const double apart = Apart(ring), gap = events[1].radius - events[0].radius;
                if (gap < apart) {
                    const double shift = .5 * (apart - gap);
                    events[0].radius = events[0].radius - shift;
                    events[1].radius = events[1].radius + shift;
                }
            }
            double last = -1.;
            for (const Event& event : events) {
                double radius = event.radius;
                if (radius <= last + 1.e-6) radius = last + 1.e-6;
                last = radius;
                if (!Advance(*t, radius)) return false;
                const int point = AddPoint(t->x, t->y);
                t->points.push_back(point);
                Chord& chord = chords[event.chord];
                (event.first ? chord.start : chord.end) = point;
                Draw draw(seed, KinkAt, chord.key.ring, chord.key.a, chord.key.b, event.first ? 0 : 1);
                double bend = Radians(Glass::Kink) * draw.Between(.5, 1.5);
                if (draw.Unit() < Glass::StrongKinkShare) bend = Radians(draw.Between(Glass::StrongKinkMin, Glass::StrongKinkMax));
                const auto damped = kinkOf.find(t->id);
                bend *= (damped == kinkOf.end() ? 1. : damped->second) * kinks;
                Bend(*t, event.bend * bend);
            }
        }
        return true;
    }

    static std::uint64_t Directed(int from, int to) {
        return static_cast<std::uint64_t>(from) << 32 | static_cast<std::uint32_t>(to);
    }

    bool Close() {
        const double outer = 2.6 * reach + .1;
        for (Track* t : active) {
            if (!Advance(*t, outer)) return false;
            t->points.push_back(AddPoint(t->x, t->y));
        }
        edges.clear();
        for (const Track& t : tracks)
            for (std::size_t i = 0; i + 1 < t.points.size(); ++i) edges.push_back({t.points[i], t.points[i + 1], {Owner::Track, {t.id}}});
        for (const Chord& chord : chords) edges.push_back({chord.start, chord.end, {Owner::Chord, chord.key}});
        for (std::size_t i = 0; i < core.size(); ++i) edges.push_back({core[i], core[(i + 1) % core.size()], {Owner::Core, {}}});
        for (std::size_t i = 0; i < active.size(); ++i)
            edges.push_back({active[i]->points.back(), active[(i + 1) % active.size()]->points.back(), {Owner::Outer, {}}});
        edgeOf.clear();
        for (std::size_t i = 0; i < edges.size(); ++i) {
            edgeOf[Directed(edges[i].from, edges[i].to)] = i;
            edgeOf[Directed(edges[i].to, edges[i].from)] = i;
        }
        return true;
    }
    const Owner& OwnerOf(int from, int to) const { return edges[edgeOf.at(Directed(from, to))].owner; }

    // ---- repairs. Each leaves out or damps one thing; true means the pattern has to be built again.

    static bool ClipSegment(Point& p, Point& q, const Box& box) {
        double from = 0., to = 1.;
        const double dx = q.x - p.x, dy = q.y - p.y;
        const double toward[] = {-dx, dx, -dy, dy}, room[] = {p.x - box.x0, box.x1 - p.x, p.y - box.y0, box.y1 - p.y};
        for (int k = 0; k < 4; ++k) {
            if (toward[k] == 0.) {
                if (room[k] < 0.) return false;
                continue;
            }
            const double r = room[k] / toward[k];
            if (toward[k] < 0.) {
                if (r > to) return false;
                from = std::max(from, r);
            } else {
                if (r < from) return false;
                to = std::min(to, r);
            }
        }
        const Point start = p;
        p = {start.x + from * dx, start.y + from * dy};
        q = {start.x + to * dx, start.y + to * dy};
        return true;
    }

    bool RepairCrossing() {
        const Box around{-hx - .05 - ix, hx + .05 - ix, -hy - .05 - iy, hy + .05 - iy};
        struct Bounds { double x0, x1, y0, y1; std::size_t edge; };
        std::vector<Bounds> boxes;
        for (std::size_t i = 0; i < edges.size(); ++i) {
            Point p = points[edges[i].from], q = points[edges[i].to];
            if (ClipSegment(p, q, around))
                boxes.push_back({std::min(p.x, q.x), std::max(p.x, q.x), std::min(p.y, q.y), std::max(p.y, q.y), i});
        }
        std::sort(boxes.begin(), boxes.end(), [](const Bounds& a, const Bounds& b) {
            return std::tie(a.x0, a.x1, a.y0, a.y1, a.edge) < std::tie(b.x0, b.x1, b.y0, b.y1, b.edge);
        });
        using Pair = std::pair<std::size_t, std::size_t>;
        Pair first{edges.size(), edges.size()};
        for (std::size_t i = 0; i < boxes.size(); ++i)
            for (std::size_t j = i + 1; j < boxes.size() && boxes[j].x0 <= boxes[i].x1 + 1.e-12; ++j) {
                const Bounds &a = boxes[i], &b = boxes[j];
                if (b.y0 > a.y1 + 1.e-12 || b.y1 < a.y0 - 1.e-12) continue;
                const Edge &e = edges[a.edge], &f = edges[b.edge];
                if (e.from == f.from || e.from == f.to || e.to == f.from || e.to == f.to) continue;
                if (Cross(points[e.from], points[e.to], points[f.from], points[f.to]))
                    first = std::min(first, Pair{std::min(a.edge, b.edge), std::max(a.edge, b.edge)});
            }
        if (first.first == edges.size()) return false;
        const Owner pair[] = {edges[first.first].owner, edges[first.second].owner};
        for (const Owner& owner : pair) if (owner.kind == Owner::Chord && noChord.insert(owner.key).second) return true;
        for (const Owner& owner : pair)
            if (owner.kind == Owner::Track && !byId.at(owner.key.ring)->initial && noFork.insert(ForkOf(owner.key.ring)).second) return true;
        bool damped = false;
        for (const Owner& owner : pair) {
            if (owner.kind != Owner::Track) continue;
            const auto found = kinkOf.find(owner.key.ring);
            const double now = found == kinkOf.end() ? 1. : found->second;
            if (now <= 0.) continue;
            kinkOf[owner.key.ring] = now <= .5 ? 0. : .5;
            damped = true;
        }
        if (!damped) kinks *= .5;
        return true;
    }

    Key ForkOf(int child) const {
        return std::find_if(forks.begin(), forks.end(), [child](const Fork& fork) { return fork.child == child; })->key;
    }

    // Walks round every face between the cracks. False when one of them bends inwards.
    bool CutFaces() {
        touched.clear();
        beside.assign(points.size(), {});
        std::vector<bool> seen(points.size());
        const auto touch = [&](int at, int other) {
            if (!seen[at]) { seen[at] = true; touched.push_back(at); }
            beside[at].Add(other);
        };
        for (const Edge& edge : edges)
            if (edge.from != edge.to) { touch(edge.from, edge.to); touch(edge.to, edge.from); }
        std::vector<std::vector<int>> turning(points.size());
        for (const int at : touched) {
            std::vector<std::pair<double, int>> order;
            for (const int other : beside[at].InOrder())
                order.emplace_back(std::atan2(points[other].y - points[at].y, points[other].x - points[at].x), other);
            std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& [angle, other] : order) turning[at].push_back(other);
        }

        faceStore.clear();
        faces.clear();
        std::unordered_set<std::uint64_t> walked;
        for (const int start : touched)
            for (const int next : beside[start].InOrder()) {
                if (walked.contains(Directed(start, next))) continue;
                std::vector<int> around;
                for (int a = start, b = next; walked.insert(Directed(a, b)).second;) {
                    around.push_back(a);
                    const auto& order = turning[b];
                    const auto at = static_cast<std::size_t>(std::find(order.begin(), order.end(), a) - order.begin());
                    a = std::exchange(b, order[(at + order.size() - 1) % order.size()]);
                }
                if (!CutFace(std::move(around))) return false;
            }
        return true;
    }

    bool CutFace(std::vector<int> around) {
        Outline outline;
        for (const int at : around) outline.push_back(points[at]);
        if (!(Area(outline) > 0.)) return true;
        for (Point& p : outline) p = {p.x + ix, p.y + iy};
        const Outline whole = Cleaned(outline);
        Outline inside = Cleaned(ClipToBox(whole, -hx, hx, -hy, hy));
        if (inside.size() < 3 || Area(inside) <= 1.e-14) return true;
        if (!IsConvex(whole)) return false;
        const bool isCore = around.size() == core.size() && std::all_of(around.begin(), around.end(),
            [this](int at) { return std::find(core.begin(), core.end(), at) != core.end(); });
        faces.push_back(&faceStore.emplace_back(Face{std::move(inside), isCore, std::move(around)}));
        return true;
    }

    using Place = std::pair<std::int64_t, std::int64_t>;           // a piece's middle in tenths of a millimetre: its own key
    static Place PlaceOf(std::span<const Point> outline) {
        const Point c = Centroid(outline);
        return {NearestEven((c.x + 10.) * 10000.), NearestEven((c.y + 10.) * 10000.)};
    }
    static bool Smaller(const Face* a, const Face* b) {
        const double areaA = Area(a->outline), areaB = Area(b->outline);
        return areaA != areaB ? areaA < areaB : PlaceOf(a->outline) < PlaceOf(b->outline);
    }

    // The ring crack farthest out round a face that is still allowed.
    const Key* OutermostChord(const Face& face, const std::vector<Key>& taken) const {
        const Key* best = nullptr;
        double most = 0.;
        for (std::size_t i = 0; i < face.around.size(); ++i) {
            const int from = face.around[i], to = face.around[(i + 1) % face.around.size()];
            const Owner& owner = OwnerOf(from, to);
            if (owner.kind != Owner::Chord || noChord.contains(owner.key) ||
                std::find(taken.begin(), taken.end(), owner.key) != taken.end()) continue;
            const double d = Length(.5 * (points[from].x + points[to].x), .5 * (points[from].y + points[to].y));
            if (!best || d > most || (d == most && owner.key > *best)) { best = &owner.key; most = d; }
        }
        return best;
    }

    bool RepairSlivers() {
        const auto isSmall = [](const Face* face) { return !face->core && Area(face->outline) < Glass::SmallestPiece; };
        std::vector<Face*> slivers;
        std::copy_if(faces.begin(), faces.end(), std::back_inserter(slivers), isSmall);
        std::stable_sort(slivers.begin(), slivers.end(), Smaller);
        std::vector<Key> dropped;
        for (const Face* face : slivers)
            if (const Key* key = OutermostChord(*face, dropped)) dropped.push_back(*key);
        noChord.insert(dropped.begin(), dropped.end());
        if (!dropped.empty()) return true;

        std::vector<Place> hopeless;
        for (;;) {
            Face* worst = nullptr;
            for (Face* face : faces)
                if (isSmall(face) && std::find(hopeless.begin(), hopeless.end(), PlaceOf(face->outline)) == hopeless.end() &&
                    (!worst || Smaller(face, worst))) worst = face;
            if (!worst) return false;
            for (std::size_t i = 0; i < worst->around.size(); ++i) {
                const Owner& owner = OwnerOf(worst->around[i], worst->around[(i + 1) % worst->around.size()]);
                if (owner.kind == Owner::Track && !byId.at(owner.key.ring)->initial &&
                    noFork.insert(ForkOf(owner.key.ring)).second) return true;
            }
            if (!Merge(*worst)) hopeless.push_back(PlaceOf(worst->outline));
        }
    }

    static bool ShareEdge(std::span<const Point> a, std::span<const Point> b) {
        for (std::size_t i = 0; i < a.size(); ++i) {
            const Point p = a[i], q = a[(i + 1) % a.size()];
            const double ex = q.x - p.x, ey = q.y - p.y, square = ex * ex + ey * ey;
            if (square < 1.e-18) continue;
            const double length = std::sqrt(square);
            for (std::size_t j = 0; j < b.size(); ++j) {
                const Point r = b[j], s = b[(j + 1) % b.size()];
                if (std::abs(Turn(p, q, r)) > 1.e-9 * length || std::abs(Turn(p, q, s)) > 1.e-9 * length) continue;
                const double t0 = ((r.x - p.x) * ex + (r.y - p.y) * ey) / square, t1 = ((s.x - p.x) * ex + (s.y - p.y) * ey) / square;
                if ((std::min(1., std::max(t0, t1)) - std::max(0., std::min(t0, t1))) * length > 1.e-6) return true;
            }
        }
        return false;
    }

    // Gives a sliver to the first neighbour with which it makes one convex piece.
    bool Merge(Face& sliver) {
        std::vector<std::pair<Place, Face*>> others;
        for (Face* face : faces) if (face != &sliver && !face->core) others.emplace_back(PlaceOf(face->outline), face);
        std::stable_sort(others.begin(), others.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [place, other] : others) {
            if (!ShareEdge(sliver.outline, other->outline)) continue;
            Outline both = sliver.outline;
            both.insert(both.end(), other->outline.begin(), other->outline.end());
            const Outline hull = Hull(std::move(both));
            if (hull.size() < 3 || std::abs(Area(hull) - (Area(sliver.outline) + Area(other->outline))) >= 1.e-10) continue;
            other->outline = Cleaned(hull);
            faces.erase(std::find(faces.begin(), faces.end(), &sliver));
            return true;
        }
        return false;
    }

    // ---- pieces

    Sides Contacts(std::span<const Point> outline) const {
        constexpr double On = 1.e-9;
        Sides sum{};
        for (std::size_t i = 0; i < outline.size(); ++i) {
            const Point p = outline[i], q = outline[(i + 1) % outline.size()];
            const double length = Length(q.x - p.x, q.y - p.y);
            if (std::abs(p.x + hx) < On && std::abs(q.x + hx) < On) sum[static_cast<int>(Side::Left)] += length;
            if (std::abs(p.x - hx) < On && std::abs(q.x - hx) < On) sum[static_cast<int>(Side::Right)] += length;
            if (std::abs(p.y - hy) < On && std::abs(q.y - hy) < On) sum[static_cast<int>(Side::Top)] += length;
            if (std::abs(p.y + hy) < On && std::abs(q.y + hy) < On) sum[static_cast<int>(Side::Bottom)] += length;
        }
        return sum;
    }
    static double Most(const Sides& contact) { return *std::max_element(contact.begin(), contact.end()); }
    double InClear(std::span<const Point> outline) const { return Area(ClipToBox(outline, clear.x0, clear.x1, clear.y0, clear.y1)); }

    // Depth from the glass edge is n.p + off, the place along that edge t.p.
    struct Rim final { double nx, ny, off, tx, ty; };
    Rim RimOf(Side side) const {
        switch (side) {
        case Side::Left: return {1., 0., hx, 0., 1.};
        case Side::Right: return {-1., 0., hx, 0., 1.};
        case Side::Top: return {0., -1., hy, 1., 0.};
        default: return {0., 1., hy, 1., 0.};
        }
    }

    static std::pair<Outline, Outline> CutAlong(std::span<const Point> outline, double px, double py, double dx, double dy) {
        const double nx = -dy, ny = dx, c = nx * px + ny * py;
        return {Cleaned(Clip(outline, -nx, -ny, -c)), Cleaned(Clip(outline, nx, ny, c))};
    }

    void SplitDagger(Outline outline, std::vector<Outline>& out) const {
        const Span longest = Longest(outline);
        if (longest.length <= Glass::DaggerMax) { out.push_back(std::move(outline)); return; }
        const Place place = PlaceOf(outline);
        Draw draw(seed, SplitAt, place.first, place.second);
        const double at = draw.Between(Glass::DaggerSplitMin, Glass::DaggerSplitMax);
        const Point from = outline[longest.from];
        double ax = outline[longest.to].x - from.x, ay = outline[longest.to].y - from.y;
        const double length = Length(ax, ay);
        ax = ax / length;
        ay = ay / length;
        const double angle = Radians(90. + draw.Between(-Glass::DaggerTilt, Glass::DaggerTilt));
        auto [left, right] = CutAlong(outline, from.x + ax * at * length, from.y + ay * at * length,
            ax * std::cos(angle) - ay * std::sin(angle), ax * std::sin(angle) + ay * std::cos(angle));
        if (left.size() < 3 || right.size() < 3) { out.push_back(std::move(outline)); return; }
        SplitDagger(std::move(left), out);
        SplitDagger(std::move(right), out);
    }

    // Cracks into the frame, so that no tooth is longer than 30 cm along its side.
    void SplitForTeeth(Outline outline, Side side, Draw draw, std::vector<Outline>& out) const {
        const Rim rim = RimOf(side);
        const Outline shown = Clip(outline, rim.nx, rim.ny, band[static_cast<int>(side)] - rim.off);
        if (shown.size() < 3) { out.push_back(std::move(outline)); return; }
        const auto [low, high] = Along(shown, rim);
        if (high - low <= Glass::ToothMaxLength) { out.push_back(std::move(outline)); return; }
        const double at = low + draw.Between(.35, .65) * (high - low);
        const double angle = Radians(draw.Between(-Glass::ToothSplitTilt, Glass::ToothSplitTilt));
        auto [left, right] = CutAlong(outline, -rim.nx * rim.off + rim.tx * at, -rim.ny * rim.off + rim.ty * at,
            rim.nx * std::cos(angle) - rim.ny * std::sin(angle), rim.nx * std::sin(angle) + rim.ny * std::cos(angle));
        if (left.size() < 3 || right.size() < 3 || Area(left) < Glass::SmallestPiece || Area(right) < Glass::SmallestPiece) {
            out.push_back(std::move(outline));
            return;
        }
        SplitForTeeth(std::move(left), side, Draw(draw.Next(), SplitAt, 1), out);
        SplitForTeeth(std::move(right), side, Draw(draw.Next(), SplitAt, 2), out);
    }
    static std::pair<double, double> Along(std::span<const Point> outline, const Rim& rim) {
        double low = rim.tx * outline[0].x + rim.ty * outline[0].y, high = low;
        for (const Point p : outline.subspan(1)) {
            const double at = rim.tx * p.x + rim.ty * p.y;
            low = std::min(low, at);
            high = std::max(high, at);
        }
        return {low, high};
    }

    void CutParts() {
        parts.clear();
        std::vector<Outline> shards;
        for (const Face* face : faces) {
            if (face->core) parts.push_back({Piece::Kind::Core, face->outline});
            else SplitDagger(face->outline, shards);
        }
        for (Outline& shard : shards) {
            const Sides contact = Contacts(shard);
            if (Most(contact) < .005) { parts.push_back({Piece::Kind::Shard, std::move(shard)}); continue; }
            const auto first = static_cast<Side>(std::max_element(contact.begin(), contact.end()) - contact.begin());
            const Place place = PlaceOf(shard);
            std::vector<Outline> split;
            SplitForTeeth(std::move(shard), first, Draw(seed, SplitAt, 7, place.first, place.second), split);
            for (Outline& part : split) CutTeeth(std::move(part));
        }
    }

    // Which of the pane's corners the outline has: left before right, top before bottom.
    std::pair<double, double> CornerOf(std::span<const Point> outline) const {
        for (const auto& [x, y] : {std::pair{-1., 1.}, std::pair{1., 1.}, std::pair{-1., -1.}, std::pair{1., -1.}})
            for (const Point p : outline)
                if (std::abs(p.x - x * hx) <= 1.e-9 && std::abs(p.y - y * hy) <= 1.e-9) return {x, y};
        return {0., 0.};
    }

    std::pair<Outline, Outline> CutCorner(std::span<const Point> outline, std::pair<double, double> corner, Draw draw) const {
        const auto [sx, sy] = corner;
        const double a = draw.Between(Glass::CornerLegMin, Glass::CornerLegMax);
        double b = draw.Between(Glass::CornerLegMin, Glass::CornerLegMax);
        if (1. / a + 1. / b <= 1.02) b = 1.02 - 1. / a > 1.e-6 ? 1. / (1.02 - 1. / a) : Glass::CornerLegMax;
        const double cx = sx * hx, cy = sy * hy;
        const double x1 = cx - sx * (a * band[static_cast<int>(sx > 0. ? Side::Right : Side::Left)]), y1 = cy;
        const double x2 = cx, y2 = cy - sy * (b * band[static_cast<int>(sy > 0. ? Side::Top : Side::Bottom)]);
        double nx = -(y2 - y1), ny = x2 - x1;
        if (nx * (cx - x1) + ny * (cy - y1) < 0.) { nx = -nx; ny = -ny; }
        const double c = nx * x1 + ny * y1;
        return {Cleaned(Clip(outline, -nx, -ny, -c)), Cleaned(Clip(outline, nx, ny, c))};
    }

    // A leaning cut that stays within what may show of a tooth. False when this side cannot have one.
    bool CutTooth(std::span<const Point> outline, Side side, Draw draw, Outline& tooth, Outline& rest) const {
        const Rim rim = RimOf(side);
        const double depth = band[static_cast<int>(side)], hidden = pocket[static_cast<int>(side)];
        const Outline shown = Clip(outline, rim.nx, rim.ny, depth - rim.off);
        if (shown.size() < 3 || Area(shown) < 1.e-10) return false;
        const auto [low, high] = Along(shown, rim);
        if (high - low < .01) return false;
        const double least = hidden + Glass::ToothShownMin;
        if (least >= depth) return false;
        const bool pointed = draw.Unit() < Glass::ToothPointed;
        const double a = draw.Unit(), b = draw.Unit(), flip = draw.Unit(), span = depth - hidden;
        double from = pointed ? hidden + .25 * span * a : hidden + (.30 + .70 * a) * span;
        double to = pointed ? depth - .10 * span * b : hidden + (.30 + .70 * b) * span;
        if (pointed && flip < .5) std::swap(from, to);
        if (std::max(from, to) < least) return false;
        const double slope = (to - from) / (high - low);
        const double nx = rim.nx - slope * rim.tx, ny = rim.ny - slope * rim.ty, c = from - rim.off - slope * low;
        tooth = Cleaned(Clip(outline, nx, ny, c));
        rest = Cleaned(Clip(outline, -nx, -ny, -c));
        return true;
    }

    void CutTeeth(Outline outline) {
        using Kind = Piece::Kind;
        const Sides contact = Contacts(outline);
        if (Most(contact) < .005) { parts.push_back({Kind::Shard, std::move(outline)}); return; }
        const Place place = PlaceOf(outline);
        Draw draw(seed, Teeth, 1, place.first, place.second);
        const auto large = [](const Outline& part) { return part.size() >= 3 && Area(part) >= Glass::SmallestPiece; };
        if (const auto corner = CornerOf(outline); corner.first != 0. &&
            Draw(seed, Teeth, 3, place.first, place.second).Unit() < Glass::CornerShare) {
            for (int attempt = 0; attempt < 3; ++attempt) {
                auto [tooth, rest] = CutCorner(outline, corner, Draw(seed, Teeth, 4, attempt, place.first, place.second));
                if (!large(tooth) || InClear(tooth) > 1.e-12) continue;
                if (large(rest)) {
                    parts.push_back({Kind::Tooth, std::move(tooth)});
                    parts.push_back({Kind::Shard, std::move(rest)});
                    return;
                }
                if (rest.size() < 3 || Area(rest) < 1.e-10) {
                    parts.push_back({Kind::Tooth, std::move(tooth)});
                    return;
                }
            }
        }
        std::vector<Side> sides;
        for (const Side side : {Side::Bottom, Side::Left, Side::Right, Side::Top})
            if (contact[static_cast<int>(side)] >= .005) sides.push_back(side);
        std::stable_sort(sides.begin(), sides.end(),
            [&](Side a, Side b) { return contact[static_cast<int>(a)] > contact[static_cast<int>(b)]; });
        for (const Side side : sides) {
            const int s = static_cast<int>(side);
            if (draw.Unit() >= Glass::ToothKept[s] || Contacts(outline)[s] < .005) continue;
            if (InClear(outline) < 1.e-12 && Area(outline) >= Glass::SmallestPiece && band[s] > pocket[s] + 1.e-9) {
                parts.push_back({Kind::Tooth, std::move(outline)});
                return;
            }
            for (int attempt = 0; attempt < 4; ++attempt) {
                Outline tooth, rest;
                if (!CutTooth(outline, side, Draw(seed, Teeth, 2, attempt, place.first, place.second), tooth, rest)) break;
                if (!large(tooth) || !large(rest) || InClear(tooth) > 1.e-12) continue;
                parts.push_back({Kind::Tooth, std::move(tooth)});
                outline = std::move(rest);
                break;
            }
        }
        parts.push_back({Kind::Shard, std::move(outline)});
    }

    // Too many pieces: the outermost ring cracks go whose two faces make no new dagger, then the outermost fork.
    bool RepairCount() {
        const int excess = static_cast<int>(parts.size()) - Glass::MostPieces;
        if (excess <= 0) return false;
        std::unordered_map<Key, std::vector<const Face*>, KeyHash> sharing;
        std::vector<Key> keys;
        for (const Face* face : faces) {
            if (face->core) continue;
            for (std::size_t i = 0; i < face->around.size(); ++i) {
                const Owner& owner = OwnerOf(face->around[i], face->around[(i + 1) % face->around.size()]);
                if (owner.kind != Owner::Chord || noChord.contains(owner.key)) continue;
                auto& pair = sharing[owner.key];
                if (pair.empty()) keys.push_back(owner.key);
                pair.push_back(face);
            }
        }
        struct Choice { int tier; double area; Key key; };
        std::vector<Choice> choices;
        for (const Key& key : keys) {
            const auto& pair = sharing[key];
            if (pair.size() != 2) continue;
            const Outline &a = pair[0]->outline, &b = pair[1]->outline;
            Outline both = a;
            both.insert(both.end(), b.begin(), b.end());
            if (Longest(Hull(std::move(both))).length > Glass::DaggerMax) continue;
            const double area = Area(a) + Area(b);
            const bool framed = Most(Contacts(a)) > 0. || Most(Contacts(b)) > 0.;
            choices.push_back({framed ? 2 : area <= Glass::MergeArea ? 0 : 1, area, key});
        }
        std::sort(choices.begin(), choices.end(), [](const Choice& a, const Choice& b) {
            const int ringA = -a.key.ring, ringB = -b.key.ring;
            return std::tie(a.tier, ringA, a.area, a.key) < std::tie(b.tier, ringB, b.area, b.key);
        });
        for (std::size_t i = 0; i < choices.size() && i < static_cast<std::size_t>(excess); ++i) noChord.insert(choices[i].key);
        if (!choices.empty()) return true;
        const Fork* outermost = nullptr;
        for (const Fork& fork : forks)
            if (!noFork.contains(fork.key) && (!outermost || fork.key.ring > outermost->key.ring ||
                (fork.key.ring == outermost->key.ring && fork.key < outermost->key))) outermost = &fork;
        if (outermost) noFork.insert(outermost->key);
        return outermost != nullptr;
    }

    // ---- what the rest of the game reads, rounded to a tenth of a micrometre like the original's

    void Finish(Pattern& out) const {
        out = {};
        out.seed = seed;
        out.away = away;
        out.impact = Rounded({ix, iy});
        FirstCracks(out);
        Chips(out);
        struct Order { int rank; double distance, angle; std::size_t part; };
        std::vector<Order> order;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const Point c = Centroid(parts[i].outline);
            order.push_back({static_cast<int>(parts[i].kind), Rounded(Length(c.x - ix, c.y - iy), 1000000u),
                Rounded(std::atan2(c.y - iy, c.x - ix), 1000000u), i});
        }
        std::sort(order.begin(), order.end(), [](const Order& a, const Order& b) {
            return std::tie(a.rank, a.distance, a.angle, a.part) < std::tie(b.rank, b.distance, b.angle, b.part);
        });
        for (const Order& entry : order) out.pieces.push_back(Describe(parts[entry.part]));
        for (Outline& crack : out.firstCracks) for (Point& p : crack) p = Rounded(p);
        for (Point& p : out.firstChips) p = Rounded(p);
        for (Point& p : out.secondChips) p = Rounded(p);
        for (const Piece& piece : out.pieces) {
            if (piece.kind != Piece::Kind::Core) continue;
            out.crater = piece.outline;
            for (const Point p : out.crater) out.craterRadius = std::max(out.craterRadius, Length(p.x - ix, p.y - iy));
            out.craterRadius = Rounded(out.craterRadius);
            for (Point& p : out.crater) p = Rounded(p);
            break;
        }
        for (Piece& piece : out.pieces) {
            for (Point& p : piece.outline) p = Rounded(p);
            piece.area = Rounded(piece.area);
            piece.centre = Rounded(piece.centre);
            piece.pivot = Rounded(piece.pivot);
            piece.axis = Rounded(piece.axis);
            piece.lean = Rounded(piece.lean);
            piece.push = Rounded(piece.push);
            piece.milliseconds = Rounded(piece.milliseconds);
            piece.speed = Rounded(piece.speed);
        }
    }

    // Five to eight of the cracks run a quarter to a third of their way at the first blow.
    void FirstCracks(Pattern& out) const {
        const int wanted = std::min(count, Draw(seed, First).Whole(Glass::FirstCracksMin, Glass::FirstCracksMax));
        std::vector<std::pair<double, const Track*>> chosen;
        for (const Track& t : tracks) if (t.initial) chosen.emplace_back(Draw(seed, First, 1, t.id).Unit(), &t);
        std::sort(chosen.begin(), chosen.end(),
            [](const auto& a, const auto& b) { return std::tie(a.first, a.second->id) < std::tie(b.first, b.second->id); });
        chosen.resize(static_cast<std::size_t>(wanted));
        std::sort(chosen.begin(), chosen.end(), [](const auto& a, const auto& b) { return a.second->id < b.second->id; });
        for (const auto& [score, t] : chosen) {
            const double limit = Draw(seed, First, 2, t->id).Between(Glass::FirstReachMin, Glass::FirstReachMax) * ToStop(angles[t->id]);
            Outline crack{points[t->points[0]]};
            for (std::size_t i = 1; i < t->points.size(); ++i) {
                const Point p = points[t->points[i]];
                if (Length(p.x, p.y) < limit) { crack.push_back(p); continue; }
                const Point q = crack.back();
                double low = 0., high = 1.;
                for (int pass = 0; pass < 60; ++pass) {
                    const double middle = .5 * (low + high);
                    (Length(q.x + (p.x - q.x) * middle, q.y + (p.y - q.y) * middle) < limit ? low : high) = middle;
                }
                crack.push_back({q.x + (p.x - q.x) * high, q.y + (p.y - q.y) * high});
                break;
            }
            for (Point& p : crack) p = {p.x + ix, p.y + iy};
            out.firstCracks.push_back(std::move(crack));
        }
    }

    void Chips(Pattern& out) const {
        const auto between = [](Point a, Point b, double f) { return Point{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}; };
        Draw first(seed, ChipAt, 1);
        const int firstCount = first.Whole(Glass::FirstChipsMin, Glass::FirstChipsMax);
        for (int i = 0; i < firstCount; ++i) {
            const Outline& crack = out.firstCracks[first.Next() % out.firstCracks.size()];
            const std::size_t at = first.Next() % (crack.size() - 1);
            out.firstChips.push_back(between(crack[at], crack[at + 1], first.Unit()));
        }
        Draw second(seed, ChipAt, 2);
        const auto wanted = static_cast<std::size_t>(second.Whole(Glass::SecondChipsMin, Glass::SecondChipsMax));
        std::vector<const Outline*> loose;
        for (const Part& part : parts) if (part.kind != Piece::Kind::Core) loose.push_back(&part.outline);
        for (std::size_t i = 0; i < wanted * 8 && out.secondChips.size() < wanted; ++i) {
            const Outline& piece = *loose[second.Next() % loose.size()];
            const std::size_t at = second.Next() % piece.size();
            const Point p = between(piece[at], piece[(at + 1) % piece.size()], second.Unit());
            if (std::abs(p.x) < hx - 1.e-6 && std::abs(p.y) < hy - 1.e-6) out.secondChips.push_back(p);
        }
    }

    Piece Describe(const Part& part) const {
        Piece piece;
        piece.kind = part.kind;
        piece.outline = part.outline;
        piece.centre = Centroid(part.outline);
        piece.area = Area(part.outline);
        const double fromX = piece.centre.x - ix, fromY = piece.centre.y - iy, distance = Length(fromX, fromY);
        while (static_cast<std::size_t>(piece.ring) + 1 < rings.size() && rings[piece.ring + 1] <= distance) ++piece.ring;
        if (part.kind != Piece::Kind::Shard) return piece;

        // It hangs by the corner farthest from the impact; its inner end swings away from the blow.
        const Place place = PlaceOf(part.outline);
        Draw pose(seed, PoseAt, place.first, place.second);
        const double close = std::exp(-distance / Glass::PoseFalloff);
        piece.lean = pose.Between(Glass::TiltMin, Glass::TiltMax) * close;
        piece.push = pose.Between(Glass::PushMin, Glass::PushMax) * close;
        const double jitter = Radians(pose.Between(-Glass::TiltAxisJitter, Glass::TiltAxisJitter));
        double most = -1.;
        for (const Point p : part.outline)
            if (const double d = std::pow(p.x - ix, 2.) + std::pow(p.y - iy, 2.); d > most) { most = d; piece.pivot = p; }
        double inX = ix - piece.pivot.x, inY = iy - piece.pivot.y;
        const double length = Length(inX, inY);
        if (length != 0.) { inX = inX / length; inY = inY / length; }
        const double ax = inY, ay = -inX, c = std::cos(jitter), s = std::sin(jitter);
        piece.axis = {ax * c - ay * s, ax * s + ay * c};

        Draw release(seed, PoseAt, 99, place.first, place.second);
        const double unit = distance != 0. ? distance : 1.;
        const double edge = ToEdge(ix, iy, fromX / unit, fromY / unit, stop.x0, stop.x1, stop.y0, stop.y1);
        if (distance >= Glass::InnerReach) {
            if (Most(Contacts(part.outline)) >= .005 || distance > .75 * edge) {
                piece.milliseconds = release.Between(Glass::OuterFrom, Glass::OuterTo);
                piece.wave = 2;
            } else {
                const double out = std::min(1., std::max(0., (distance - Glass::InnerReach) / std::max(1.e-6, .75 * edge - Glass::InnerReach)));
                const double when = Glass::MiddleFrom + out * (Glass::MiddleTo - Glass::MiddleFrom) + release.Between(-10., 10.);
                piece.milliseconds = std::max(Glass::MiddleFrom, std::min(Glass::MiddleTo, when));
                piece.wave = 1;
            }
        }
        piece.speed = release.Between(Glass::SpeedMin, Glass::SpeedMax) * std::exp(-distance / Glass::SpeedFalloff);
        return piece;
    }
};

}  // namespace frontrooms::migration::glass_fracture

#pragma float_control(pop)
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
