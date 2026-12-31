#pragma once

#include "FrontRoomsGlassDebris.hpp"
#include "FrontRoomsGlassFracture.hpp"

// The cracked pane as triangles, after the original's FrontRoomsGlassFractureMeshes: thin gaps and a crushed pit for the first
// blow, then every piece as a bevelled prism where the second blow leaves it. z runs through the glass; the pane's middle is 0.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wignored-pragmas"
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#endif
#pragma float_control(precise, on, push)
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

namespace frontrooms::migration::glass_fracture {

enum class Face : std::uint8_t { Pane, Fracture, Crushed, Edge };

struct Vertex final {
    std::array<float, 3> position, normal;
    std::array<std::uint8_t, 4> color;                             // 255 on a crack, the crack's own roll, depth across the glass, 255
    std::array<float, 2> rest;                                     // where this point was on the whole pane
    std::array<float, 4> key;                                      // the pane's two numbers, the ring, the face
};
static_assert(sizeof(Vertex) == 52);

struct Mesh final {
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
};

struct Shard final {
    int piece = 0, sideStart = 0, sideCount = 0, faceStart = 0, faceCount = 0, hullStart = 0, hullCount = 0;
    std::array<float, 3> centre{};                                 // where its middle sits after the second blow
};

struct Stages final {
    Mesh cracks, pane;                                             // in the pane all cracks come before all faces: faces blend over them
    std::vector<std::uint16_t> teeth;                              // what stays in the frame, out of the pane's vertices
    std::vector<Shard> shards;
    std::vector<std::array<float, 3>> hulls;                       // each shard's outline on one side, then on the other
};

struct Solid final { double x = 0., y = 0., z = 0.; };
inline Solid operator-(Solid a, Solid b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline double Dot(Solid a, Solid b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Solid Cross(Solid a, Solid b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Solid Unit(Solid v) {
    const double length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return length > 1.e-30 ? Solid{v.x / length, v.y / length, v.z / length} : v;
}

inline Solid Tilted(Solid p, Point pivot, Point axis, double radians) {
    const double x = p.x - pivot.x, y = p.y - pivot.y, c = std::cos(radians), s = std::sin(radians);
    const double along = axis.x * x + axis.y * y;
    return {pivot.x + (x * c + axis.y * p.z * s + axis.x * along * (1. - c)),
        pivot.y + (y * c + -axis.x * p.z * s + axis.y * along * (1. - c)), p.z * c + (axis.x * y - axis.y * x) * s};
}

// Where a point of a loose piece is after the second blow: the piece drops askew into the putty, then leans away from the blow.
inline Solid Posed(const Pattern& pattern, int index, Solid p) {
    constexpr double SeatMin = .40, SeatMax = .60;
    const Piece& piece = pattern.pieces[index];
    if (piece.kind != Piece::Kind::Shard) return p;
    const double degrees = SeatMin + (SeatMax - SeatMin) * GlassRoll(pattern.seed, 41, index), round = TwoPi * GlassRoll(pattern.seed, 42, index);
    p = Tilted(p, piece.centre, {std::cos(round), std::sin(round)}, degrees * Pi / 180.);
    p.z *= pattern.away;
    p = Tilted(p, piece.pivot, piece.axis, Radians(piece.lean));
    p.z = (p.z + piece.push) * pattern.away;
    return p;
}

// A convex outline moved inwards.
inline Outline Inset(const Outline& outline, double by) {
    Outline moved;
    const std::size_t n = outline.size();
    for (std::size_t i = 0; i < n; ++i) {
        const Point p = outline[(i + n - 1) % n], q = outline[i], r = outline[(i + 1) % n];
        const double ax = q.x - p.x, ay = q.y - p.y, a = std::sqrt(ax * ax + ay * ay);
        const double bx = r.x - q.x, by_ = r.y - q.y, b = std::sqrt(bx * bx + by_ * by_);
        if (a < 1.e-12 || b < 1.e-12) { moved.push_back(q); continue; }
        const Point from{p.x + -ay / a * by, p.y + ax / a * by}, to{q.x + -by_ / b * by, q.y + bx / b * by};
        const double across = ax * by_ - ay * bx;
        if (std::abs(across) < 1.e-18) { moved.push_back(to); continue; }
        const double t = ((to.x - from.x) * by_ - (to.y - from.y) * bx) / across;
        moved.push_back({from.x + ax * t, from.y + ay * t});
    }
    return moved;
}

// Whether every edge kept its direction and the outline still bends one way.
inline bool Sound(const Outline& outer, const Outline& inner) {
    const std::size_t n = outer.size();
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t j = (i + 1) % n;
        const double x = inner[j].x - inner[i].x, y = inner[j].y - inner[i].y;
        if ((outer[j].x - outer[i].x) * x + (outer[j].y - outer[i].y) * y <= 1.e-14) return false;
        const Point next = inner[(i + 2) % n];
        if (x * (next.y - inner[j].y) - y * (next.x - inner[j].x) <= 0.) return false;
    }
    return true;
}

class Mesher final {
public:
    // The two keys choose the pane's grime, so that it stays the same through every blow.
    Mesher(const Pattern& pattern, float keyA, float keyB) : pattern(pattern), keyA(keyA), keyB(keyB) {}

    Stages Build() {
        Fins();
        Crater();
        std::vector<std::uint16_t> toothFaces;
        for (int index = 0; index < static_cast<int>(pattern.pieces.size()); ++index) {
            const Piece& piece = pattern.pieces[index];
            if (piece.kind == Piece::Kind::Core) continue;
            const std::size_t side = sides.size(), face = faces.size();
            Prism(piece, index);
            if (piece.kind == Piece::Kind::Tooth) {
                out.teeth.insert(out.teeth.end(), sides.begin() + static_cast<std::ptrdiff_t>(side), sides.end());
                toothFaces.insert(toothFaces.end(), faces.begin() + static_cast<std::ptrdiff_t>(face), faces.end());
                continue;
            }
            const Outline outline = Inset(piece.outline, Gap);
            out.shards.push_back({index, static_cast<int>(side), static_cast<int>(sides.size() - side), static_cast<int>(face),
                static_cast<int>(faces.size() - face), static_cast<int>(out.hulls.size()), static_cast<int>(2 * outline.size()),
                Single(Posed(pattern, index, {piece.centre.x, piece.centre.y, 0.}))});
            for (const double z : {Half, -Half})
                for (const Point p : outline) out.hulls.push_back(Single(Posed(pattern, index, {p.x, p.y, z})));
        }
        for (Shard& shard : out.shards) shard.faceStart += static_cast<int>(sides.size());
        out.teeth.insert(out.teeth.end(), toothFaces.begin(), toothFaces.end());
        out.pane.indices = std::move(sides);
        out.pane.indices.insert(out.pane.indices.end(), faces.begin(), faces.end());
        return std::move(out);
    }

private:
    static constexpr double Half = Glass::Thickness * .5, Gap = .00004;

    struct Look final { Face face; int ring = 0; std::uint8_t roll = 0; };
    struct Pose final { Solid at, x, y, z; };

    const Pattern& pattern;
    float keyA, keyB;
    Stages out;
    std::vector<std::uint16_t> sides, faces;

    double Roll(unsigned salt, std::size_t a, std::size_t b = 0) const {
        return GlassRoll(pattern.seed, salt, static_cast<unsigned>(a), static_cast<unsigned>(b));
    }
    std::uint8_t EdgeRoll(unsigned salt, std::size_t a, std::size_t b) const {
        return static_cast<std::uint8_t>(40 + static_cast<int>(215 * Roll(salt, a, b)));
    }
    static std::array<float, 3> Single(Solid p) { return {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)}; }

    void Add(Mesh& mesh, Solid p, Solid normal, Look look, const Pose* pose) const {
        const float depth = static_cast<float>((p.z + Half) / (2 * Half)) * 255.f;
        Vertex& vertex = mesh.vertices.emplace_back();
        vertex.color = {static_cast<std::uint8_t>(look.face == Face::Pane ? 0 : 255), look.roll,
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(NearestEven(depth), 0, 255)), 255};
        vertex.rest = {static_cast<float>(p.x), static_cast<float>(p.y)};
        vertex.key = {keyA, keyB, static_cast<float>(look.ring), static_cast<float>(look.face)};
        const auto turned = [pose](Solid v) {
            return Solid{pose->x.x * v.x + pose->y.x * v.y + pose->z.x * v.z, pose->x.y * v.x + pose->y.y * v.y + pose->z.y * v.z,
                pose->x.z * v.x + pose->y.z * v.y + pose->z.z * v.z};
        };
        if (pose) {
            p = {pose->at.x + pose->x.x * p.x + pose->y.x * p.y + pose->z.x * p.z,
                pose->at.y + pose->x.y * p.x + pose->y.y * p.y + pose->z.y * p.z,
                pose->at.z + pose->x.z * p.x + pose->y.z * p.y + pose->z.z * p.z};
            normal = Unit(turned(normal));
        }
        vertex.position = Single(p);
        vertex.normal = Single(normal);
    }

    // Corners after the first are turned over where they would face the wrong way.
    static void Fan(std::vector<std::uint16_t>& indices, std::size_t first, std::size_t corners, bool front) {
        for (std::size_t k = 1; k + 1 < corners; ++k)
            for (const std::size_t corner : {std::size_t{0}, front ? k : k + 1, front ? k + 1 : k})
                indices.push_back(static_cast<std::uint16_t>(first + corner));
    }
    void Quad(Mesh& mesh, std::vector<std::uint16_t>& indices, const std::array<Solid, 4>& p, Solid normal, Look look, const Pose* pose) const {
        const std::size_t first = mesh.vertices.size();
        for (const Solid corner : p) Add(mesh, corner, normal, look, pose);
        Fan(indices, first, 4, Dot(Cross(p[1] - p[0], p[2] - p[0]), normal) >= 0.);
    }
    void Triangle(Mesh& mesh, std::vector<std::uint16_t>& indices, const std::array<Solid, 3>& p, Solid outward, Look look, const Pose* pose) const {
        const std::size_t first = mesh.vertices.size();
        Solid normal = Unit(Cross(p[1] - p[0], p[2] - p[0]));
        const bool front = Dot(normal, outward) >= 0.;
        if (!front) normal = {-normal.x, -normal.y, -normal.z};
        for (const Solid corner : p) Add(mesh, corner, normal, look, pose);
        Fan(indices, first, 3, front);
    }

    // The first cracks: gaps of 0.04 mm through the glass, each run of them leaning a few degrees.
    void Fins() {
        constexpr double HalfGap = .00002, Depth = Half * .996, LeanMin = 3., LeanMax = 9., Flip = .25, Overlap = .0001;
        for (std::size_t c = 0; c < pattern.firstCracks.size(); ++c) {
            const Outline& crack = pattern.firstCracks[c];
            double sign = Roll(11, c) < .5 ? 1. : -1.;
            for (std::size_t i = 0; i + 1 < crack.size(); ++i) {
                const Point a = crack[i], b = crack[i + 1];
                const double ex = b.x - a.x, ey = b.y - a.y, length = std::sqrt(ex * ex + ey * ey);
                if (length < 1.e-5) continue;
                if (Roll(12, c, i) < Flip) sign = -sign;
                const double shear = std::tan(sign * (LeanMin + (LeanMax - LeanMin) * Roll(13, c, i)) * Pi / 180.);
                const double dx = ex / length, dy = ey / length, nx = -dy, ny = dx, ux = dx * Overlap, uy = dy * Overlap;
                const Look look{Face::Fracture, 0, EdgeRoll(14, c, i)};
                for (const int wall : {-1, 1}) {
                    const double off = wall * HalfGap, low = off - shear * Depth, high = off + shear * Depth;
                    Quad(out.cracks, out.cracks.indices, {{{a.x - ux + nx * low, a.y - uy + ny * low, -Depth},
                        {b.x + ux + nx * low, b.y + uy + ny * low, -Depth}, {b.x + ux + nx * high, b.y + uy + ny * high, Depth},
                        {a.x - ux + nx * high, a.y - uy + ny * high, Depth}}}, Unit({nx * wall, ny * wall, -shear * wall}), look, nullptr);
                }
            }
        }
    }

    // The crushed pit on the struck face.
    void Crater() {
        constexpr double Lift = .00003, MiddleMin = .0004, MiddleMax = .0012, Deepest = .0016;
        constexpr int Parts = 3;
        const double ix = pattern.impact.x, iy = pattern.impact.y, away = pattern.away, struck = -away * Half;
        std::vector<Solid> rim, middle;
        const std::size_t n = pattern.crater.size();
        for (std::size_t i = 0; i < n; ++i) {
            const Point p = pattern.crater[i], q = pattern.crater[(i + 1) % n];
            for (int j = 0; j < Parts; ++j) {
                const double t = j / static_cast<double>(Parts), k = .72 + (1.04 - .72) * Roll(21, i, static_cast<std::size_t>(j));
                const double x = p.x + (q.x - p.x) * t, y = p.y + (q.y - p.y) * t;
                rim.push_back({ix + (x - ix) * k, iy + (y - iy) * k, struck - away * Lift});
            }
        }
        for (std::size_t i = 0; i < rim.size(); ++i) {
            const double k = .3 + .35 * Roll(22, i), depth = MiddleMin + (MiddleMax - MiddleMin) * Roll(23, i);
            middle.push_back({ix + (rim[i].x - ix) * k, iy + (rim[i].y - iy) * k, struck + away * depth});
        }
        const Solid deepest{ix, iy, struck + away * Deepest}, outward{0., 0., -away};
        const Look look{Face::Crushed, 0, 128};
        for (std::size_t i = 0; i < rim.size(); ++i) {
            const std::size_t j = (i + 1) % rim.size();
            Triangle(out.cracks, out.cracks.indices, {rim[i], rim[j], middle[j]}, outward, look, nullptr);
            Triangle(out.cracks, out.cracks.indices, {rim[i], middle[j], middle[i]}, outward, look, nullptr);
            Triangle(out.cracks, out.cracks.indices, {middle[i], middle[j], deepest}, outward, look, nullptr);
        }
    }

    static bool OnEdge(Point a, Point b) {
        constexpr double X = Glass::Width / 2., Y = Glass::Height / 2., Near = 1.e-6;
        return (std::abs(a.x - X) < Near && std::abs(b.x - X) < Near) || (std::abs(a.x + X) < Near && std::abs(b.x + X) < Near) ||
            (std::abs(a.y - Y) < Near && std::abs(b.y - Y) < Near) || (std::abs(a.y + Y) < Near && std::abs(b.y + Y) < Near);
    }

    void Prism(const Piece& piece, int index) {
        Outline outer = Inset(piece.outline, Gap);
        if (!Sound(piece.outline, outer)) outer = piece.outline;
        const std::size_t n = outer.size();
        double bevel = Glass::Bevel;
        for (std::size_t i = 0; i < n; ++i) {
            const Point a = outer[i], b = outer[(i + 1) % n];
            bevel = std::min(bevel, .4 * std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)));
        }
        Outline inner = Inset(outer, bevel);
        for (int halved = 0; halved < 6 && !Sound(outer, inner); ++halved) inner = Inset(outer, bevel *= .5);
        if (!Sound(outer, inner)) { bevel = 0.; inner = outer; }

        Pose placed;
        const Pose* pose = nullptr;
        if (piece.kind == Piece::Kind::Shard) {
            placed.at = Posed(pattern, index, {});
            placed.x = Posed(pattern, index, {1., 0., 0.}) - placed.at;
            placed.y = Posed(pattern, index, {0., 1., 0.}) - placed.at;
            placed.z = Posed(pattern, index, {0., 0., 1.}) - placed.at;
            pose = &placed;
        }
        for (const double side : {1., -1.}) {
            const std::size_t first = out.pane.vertices.size();
            for (const Point p : inner) Add(out.pane, {p.x, p.y, side * Half}, {0., 0., side}, {Face::Pane, piece.ring}, pose);
            Fan(faces, first, n, side > 0.);
        }
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t j = (i + 1) % n, k = (j + 1) % n;
            const Point a = outer[i], b = outer[j], c = outer[k];
            const double ex = b.x - a.x, ey = b.y - a.y, length = std::sqrt(ex * ex + ey * ey), dx = ex / length, dy = ey / length;
            const bool edge = OnEdge(piece.outline[i], piece.outline[j]);
            const Look look{edge ? Face::Edge : Face::Fracture, piece.ring, EdgeRoll(31, static_cast<std::size_t>(index), i)};
            const Point from{a.x + dx * bevel, a.y + dy * bevel}, to{b.x - dx * bevel, b.y - dy * bevel};
            const Solid outward{dy, -dx, 0.};
            const double top = Half - bevel, bottom = -Half + bevel;
            const auto quad = [&](const std::array<Solid, 4>& p, Solid normal, Look with) { Quad(out.pane, sides, p, normal, with, pose); };
            quad({{{from.x, from.y, bottom}, {to.x, to.y, bottom}, {to.x, to.y, top}, {from.x, from.y, top}}}, outward, look);
            if (bevel <= 0.) continue;
            for (const double side : {1., -1.})
                quad({{{inner[i].x, inner[i].y, side * Half}, {inner[j].x, inner[j].y, side * Half}, {to.x, to.y, side * top},
                    {from.x, from.y, side * top}}}, Unit({outward.x, outward.y, side}), look);
            // The corner to the next side: a strip and two small triangles.
            const double fx = c.x - b.x, fy = c.y - b.y, next = std::sqrt(fx * fx + fy * fy), gx = fx / next, gy = fy / next;
            const Point start{b.x + gx * bevel, b.y + gy * bevel};
            const Solid between = Unit({outward.x + gy, outward.y + -gx, 0.});
            Look corner = look;
            corner.face = edge && OnEdge(piece.outline[j], piece.outline[k]) ? Face::Edge : Face::Fracture;
            quad({{{to.x, to.y, bottom}, {start.x, start.y, bottom}, {start.x, start.y, top}, {to.x, to.y, top}}}, between, corner);
            for (const double side : {1., -1.})
                Triangle(out.pane, sides, {{{inner[j].x, inner[j].y, side * Half}, {to.x, to.y, side * top}, {start.x, start.y, side * top}}},
                    Unit({between.x, between.y, side * 1.2}), corner, pose);
        }
    }
};

}  // namespace frontrooms::migration::glass_fracture

#pragma float_control(pop)
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
