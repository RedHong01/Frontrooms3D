#pragma once

#include "FrontRoomsSP1Slide.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace frontrooms::migration::sp1_slide {

enum class FlumeMaterial { Ivory, Track, TealBand, Cap, Milky, MilkyRib, Steel, Seal, Rubber };
constexpr std::array<std::string_view, 9> FlumeMaterialNames{
    "Prop_Gelcoat_Ivory", "Prop_Gelcoat_Track", "Prop_Gelcoat_TealBand", "Prop_Gelcoat_SLC_Cap",
    "Prop_Gelcoat_SLA_Milky", "Prop_Gelcoat_SLA_Flange", "Prop_StainlessSatin", "Prop_LaminateGrey", "Prop_Rubber"
};
constexpr std::array<float, 3> ShellScreenHeights{.30f, .09f, .012f};
constexpr std::array<float, 3> JointScreenHeights{.10f, .02f, .004f};

struct FlumeVertex { Vec3 position, normal; Vec2 metreUv; };

struct FlumeMesh {
    std::vector<FlumeVertex> vertices;
    std::array<std::vector<std::uint32_t>, FlumeMaterialNames.size()> indices;
};

struct FlumeShellCluster {
    Zone zone;
    int firstPiece, lastPiece;
    std::array<FlumeMesh, 3> lods;
};

namespace flume_detail {

using enum FlumeMaterial;
constexpr float T = .008f;
constexpr float RB = .45f, CB = .45f;
constexpr float Top = .65f, LipOut = .52f, LipT = .012f;
constexpr float RA = .60f, CapR = .46f;
constexpr float LaneHalf = .32f, BandLo = .38f, BandHi = .63f;

constexpr Vec2 Add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
constexpr Vec2 Subtract(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
constexpr Vec2 Scale(Vec2 a, float s) { return {a.x * s, a.y * s}; }
constexpr float Dot2(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float Distance(Vec2 a, Vec2 b) { const Vec2 d = Subtract(a, b); return std::sqrt(Dot2(d, d)); }
inline Vec2 Unit(Vec2 a)
{
    const float length = std::sqrt(Dot2(a, a));
    return length > 1e-5f ? Vec2{a.x / length, a.y / length} : Vec2{};
}

// Each point stores the material and part of the edge arriving at it.
struct Outline {
    struct Point { Vec2 p; FlumeMaterial mat; int part; };
    std::vector<Point> points;
    std::vector<float> v;
    float length{};

    int Count() const { return static_cast<int>(points.size()); }
    const Point& Next(int k) const { return points[(k + 1) % Count()]; }

    void Add(Vec2 p, FlumeMaterial m, int part)
    {
        if (!points.empty())
        {
            const Vec2 diff = Subtract(points.back().p, p);
            if (Dot2(diff, diff) < 1e-12f)
            {
                points.back().mat = m;
                points.back().part = part;
                return;
            }
        }
        points.push_back({p, m, part});
    }

    void Close()
    {
        const Vec2 diff = Subtract(points.back().p, points.front().p);
        if (Count() > 2 && Dot2(diff, diff) < 1e-12f)
        {
            points.front().mat = points.back().mat;
            points.front().part = points.back().part;
            points.pop_back();
        }
        v.resize(points.size());
        for (int k = 1; k < Count(); ++k) v[k] = v[k - 1] + Distance(points[k - 1].p, points[k].p);
        length = v.back() + Distance(points.back().p, points.front().p);
    }

    Vec2 Normal(int k) const
    {
        const Vec2 d = Subtract(Next(k).p, points[k].p);
        const Vec2 n{d.y, -d.x};
        return Dot2(n, n) > 1e-14f ? Unit(n) : Vec2{0.f, 1.f};
    }

    float VEnd(int k) const { return k + 1 < Count() ? v[k + 1] : length; }
};

inline void Arc(Outline& o, Vec2 centre, float r, float a0, float a1, int n, FlumeMaterial mat, int part, bool skipFirst = false)
{
    n = std::max(1, n);
    for (int k = skipFirst ? 1 : 0; k <= n; ++k)
    {
        const float a = Lerp(a0, a1, k / static_cast<float>(n)) * Deg2Rad;
        o.Add(Add(centre, Scale({std::cos(a), std::sin(a)}, r)), mat, part);
    }
}

inline int BottomSteps(int lod) { return lod == 0 ? 8 : lod == 1 ? 5 : 3; }
inline int RoundSteps(int lod) { return lod == 0 ? 3 : lod == 1 ? 1 : 0; }

inline Outline Channel(int lod, Style style, bool fine)
{
    const FlumeMaterial inner = style == Style::SLC ? Cap : Ivory;
    const int nb = fine && lod == 0 ? 16 : BottomSteps(lod);
    const int nr = RoundSteps(lod);
    constexpr float rIn = .010f, rNose = LipT * .5f, rFil = .008f, ro = RB + T;
    Outline half;
    Arc(half, {0.f, CB}, RB, -90.f, -180.f, nb, inner, 0);
    if (nr > 0)
    {
        half.Add({-RB, Top - rIn}, inner, 0);
        Arc(half, {-RB - rIn, Top - rIn}, rIn, 0.f, 90.f, nr, inner, 0, true);
        half.Add({-LipOut + rNose, Top}, Ivory, 1);
        Arc(half, {-LipOut + rNose, Top - rNose}, rNose, 90.f, 270.f, nr + 1, Ivory, 1, true);
        half.Add({-ro - rFil, Top - LipT}, Ivory, 1);
        Arc(half, {-ro - rFil, Top - LipT - rFil}, rFil, 90.f, 0.f, nr, Ivory, 2, true);
    }
    else
    {
        half.Add({-RB, Top}, inner, 0);
        half.Add({-LipOut, Top}, Ivory, 1);
        half.Add({-LipOut, Top - LipT}, Ivory, 1);
        half.Add({-ro, Top - LipT}, Ivory, 1);
    }
    half.Add({-ro, CB}, Ivory, 2);
    Arc(half, {0.f, CB}, ro, 180.f, 270.f, nb, Ivory, 2, true);

    Outline o;
    o.Add(half.points.front().p, half.points[1].mat, half.points[1].part);
    const int last = half.Count() - 1;
    for (int k = 1; k <= last; ++k) o.Add(half.points[k].p, half.points[k].mat, half.points[k].part);
    for (int k = last - 1; k >= 1; --k)
        o.Add({-half.points[k].p.x, half.points[k].p.y}, half.points[k + 1].mat, half.points[k + 1].part);
    o.Close();

    if (style == Style::SLB)
    {
        for (int k = 0; k < o.Count(); ++k)
        {
            auto& b = o.points[(k + 1) % o.Count()];
            const float vMid = (o.v[k] + o.VEnd(k)) * .5f;
            const float across = std::min(vMid, o.length - vMid);
            if (b.part == 0 && across <= LaneHalf + 1e-4f) b.mat = Track;
            const float yMid = (o.points[k].p.y + b.p.y) * .5f;
            if (b.part == 2 && yMid >= BandLo && yMid <= BandHi) b.mat = TealBand;
        }
    }
    return o;
}

inline Outline Tube(int lod, bool outerSkin, bool fine)
{
    Outline o;
    const int n = lod == 0 ? (fine ? 64 : 48) : lod == 1 ? 24 : 12;
    const float r = outerSkin ? RA + T : RA;
    for (int k = 0; k < n; ++k)
    {
        const float angle = (-90.f + (outerSkin ? 1.f : -1.f) * k * 360.f / n) * Deg2Rad;
        o.Add({std::cos(angle) * r, RA + std::sin(angle) * r}, Milky, outerSkin ? 2 : 0);
    }
    o.Close();
    return o;
}

inline Outline LidOutline(int lod, bool fine)
{
    Outline o;
    const int n = lod == 0 ? (fine ? 32 : 24) : lod == 1 ? 12 : 6;
    const int nr = RoundSteps(lod);
    constexpr float ro = CapR + T, yF = Top, yT = Top + LipT;
    constexpr float rr = .004f;
    constexpr Vec2 c{0.f, Top};
    Arc(o, c, CapR, 90.f, 0.f, n, Cap, 0);
    o.Add({LipOut - (nr > 0 ? rr : 0.f), yF}, Cap, 1);
    if (nr > 0)
    {
        Arc(o, {LipOut - rr, yF + rr}, rr, -90.f, 0.f, nr, Cap, 1, true);
        o.Add({LipOut, yT - rr}, Cap, 1);
        Arc(o, {LipOut - rr, yT - rr}, rr, 0.f, 90.f, nr, Cap, 1, true);
    }
    else
    {
        o.Add({LipOut, yF}, Cap, 1);
        o.Add({LipOut, yT}, Cap, 1);
    }
    const float a0 = std::asin(LipT / ro) * Rad2Deg;
    o.Add({std::cos(a0 * Deg2Rad) * ro, yT}, Cap, 1);
    Arc(o, c, ro, a0, 180.f - a0, n, Cap, 2, true);
    o.Add({-LipOut + (nr > 0 ? rr : 0.f), yT}, Cap, 1);
    if (nr > 0)
    {
        Arc(o, {-LipOut + rr, yT - rr}, rr, 90.f, 180.f, nr, Cap, 1, true);
        o.Add({-LipOut, yF + rr}, Cap, 1);
        Arc(o, {-LipOut + rr, yF + rr}, rr, 180.f, 270.f, nr, Cap, 1, true);
    }
    else o.Add({-LipOut, yF}, Cap, 1);
    o.Add({-CapR, yF}, Cap, 1);
    Arc(o, c, CapR, 180.f, 90.f, n, Cap, 0, true);
    o.Close();
    return o;
}

struct Ring { Vec3 p, right, up, tangent; float metres; };

inline int RoundEven(float n)
{
    const int base = static_cast<int>(std::floor(n));
    const float tail = n - base;
    return base + (tail > .5f || (tail == .5f && base % 2 != 0));
}

inline std::vector<Ring> Rings(const Path& path, const Piece& p, int lod)
{
    const auto& frames = path.Frames();
    const int requested = p.arc ? (lod == 0 ? (p.Near() ? 12 : 8) : lod == 1 ? 5 : 3) : 1;
    const int count = std::min(requested, std::max(1, p.last - p.first));
    const int last = static_cast<int>(frames.size()) - 1;
    std::vector<Ring> result;
    for (int k = 0; k <= count; ++k)
    {
        const int i = p.first + RoundEven((p.last - p.first) * (k / static_cast<float>(count)));
        const Frame& f = frames[i];
        const Vec3 a = frames[std::max(0, i - 1)].point;
        const Vec3 b = frames[std::min(last, i + 1)].point;
        Vec3 tangent = Normalize(Cross(f.right, f.up));
        if (Dot(tangent, b - a) < 0.f) tangent = -tangent;
        result.push_back({f.point, f.right, f.up, tangent, f.metres});
    }
    return result;
}

inline Vec3 Place(const Ring& ring, Vec2 p) { return ring.p + ring.right * p.x + ring.up * p.y; }
inline Vec3 Direction(const Ring& ring, Vec2 p) { return Normalize(ring.right * p.x + ring.up * p.y); }
inline Vec2 PointNormal(const Outline& o, int k, int edge)
{
    const Vec2 own = o.Normal(edge);
    const Vec2 other = o.Normal(edge == k ? (k - 1 + o.Count()) % o.Count() : (k + 1) % o.Count());
    const float denom = std::sqrt(Dot2(own, own) * Dot2(other, other));
    const float angle = denom < 1e-15f ? 0.f : std::acos(std::clamp(Dot2(own, other) / denom, -1.f, 1.f)) * Rad2Deg;
    return angle < 35.f ? Unit(Add(own, other)) : own;
}

inline float V(const Outline& o, int k, int end, FlumeMaterial mat, float vScale)
{
    const float v = end == 0 ? o.v[k] : o.VEnd(k);
    if (mat == Track) return (v <= o.length * .5f ? -v : o.length - v) + LaneHalf;
    return v * vScale;
}
inline float SeamScale(const Outline& o)
{
    return static_cast<float>(std::max(1, RoundEven(o.length / .6f))) * .6f / o.length;
}

inline std::uint32_t Vert(FlumeMesh& mesh, Vec3 p, Vec3 normal, Vec2 uv)
{
    mesh.vertices.push_back({p, normal, uv});
    return static_cast<std::uint32_t>(mesh.vertices.size() - 1);
}

inline void Tri(FlumeMesh& mesh, FlumeMaterial mat, std::uint32_t a, std::uint32_t b, std::uint32_t c, Vec3 outward)
{
    const Vec3 f = Cross(mesh.vertices[b].position - mesh.vertices[a].position, mesh.vertices[c].position - mesh.vertices[a].position);
    if (Dot(f, f) < 1e-16f) return;
    if (Dot(f, outward) < 0.f) std::swap(b, c);
    auto& indices = mesh.indices[static_cast<size_t>(mat)];
    indices.insert(indices.end(), {a, b, c});
}

inline void Quad(FlumeMesh& mesh, FlumeMaterial mat, std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d, Vec3 outward)
{
    Tri(mesh, mat, a, b, c, outward);
    Tri(mesh, mat, a, c, d, outward);
}

inline void Sweep(FlumeMesh& mesh, const Outline& o, const std::vector<Ring>& rings, float scale)
{
    for (int k = 0; k < o.Count(); ++k)
    {
        const int k1 = (k + 1) % o.Count();
        const FlumeMaterial mat = o.points[k1].mat;
        const Vec2 na = PointNormal(o, k, k);
        const Vec2 nb = PointNormal(o, k1, k);
        const float va = V(o, k, 0, mat, scale);
        const float vb = V(o, k, 1, mat, scale);
        std::uint32_t prevA = 0, prevB = 0;
        for (size_t j = 0; j < rings.size(); ++j)
        {
            const Ring& r = rings[j];
            const auto a = Vert(mesh, Place(r, o.points[k].p), Direction(r, na), {r.metres, va});
            const auto b = Vert(mesh, Place(r, o.points[k1].p), Direction(r, nb), {r.metres, vb});
            if (j > 0) Quad(mesh, mat, prevA, prevB, b, a, Direction(r, o.Normal(k)));
            prevA = a;
            prevB = b;
        }
    }
}

inline bool InTriangle(Vec2 p, Vec2 a, Vec2 b, Vec2 c)
{
    const float d1 = (p.x - b.x) * (a.y - b.y) - (a.x - b.x) * (p.y - b.y);
    const float d2 = (p.x - c.x) * (b.y - c.y) - (b.x - c.x) * (p.y - c.y);
    const float d3 = (p.x - a.x) * (c.y - a.y) - (c.x - a.x) * (p.y - a.y);
    const bool neg = d1 < 0.f || d2 < 0.f || d3 < 0.f;
    const bool pos = d1 > 0.f || d2 > 0.f || d3 > 0.f;
    return !(neg && pos);
}

inline void EndFace(FlumeMesh& mesh, const Outline& o, const Ring& ring, Vec3 outward, FlumeMaterial mat)
{
    // FrontRoomsStructureProfiles.EarClip, using the outline XY before placing the vertices.
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    const int n = o.Count();
    std::vector<int> indices;
    float area = 0.f;
    for (int k = 0; k < n; ++k)
    {
        const Vec2 q = o.points[k].p;
        const Vec2 next = o.Next(k).p;
        area += q.x * next.y - next.x * q.y;
        indices.push_back(k);
        Vert(mesh, Place(ring, q), outward, q);
    }
    const bool ccw = area > 0.f;
    for (int guard = 0; indices.size() > 3 && guard < 4 * n; ++guard)
    {
        bool clipped = false;
        const auto count = indices.size();
        for (size_t i = 0; i < count; ++i)
        {
            const int ia = indices[(i - 1 + count) % count];
            const int ib = indices[i];
            const int ic = indices[(i + 1) % count];
            const Vec2 a = o.points[ia].p, b = o.points[ib].p, c = o.points[ic].p;
            const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (ccw ? cross <= 1e-12f : cross >= -1e-12f) continue;
            bool inside = false;
            for (const int q : indices)
            {
                if (q == ia || q == ib || q == ic) continue;
                if (InTriangle(o.points[q].p, a, b, c)) { inside = true; break; }
            }
            if (inside) continue;
            Tri(mesh, mat, first + ia, first + ib, first + ic, outward);
            indices.erase(indices.begin() + i);
            clipped = true;
            break;
        }
        if (!clipped) break;
    }
    if (indices.size() == 3) Tri(mesh, mat, first + indices[0], first + indices[1], first + indices[2], outward);
}

inline void EndAnnulus(FlumeMesh& mesh, const Outline& outer, const Outline& inner, const Ring& ring, Vec3 outward)
{
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    const int n = outer.Count();
    for (int k = 0; k < n; ++k)
    {
        const Vec2 a = outer.points[k].p;
        const Vec2 b = inner.points[(n - k) % n].p;
        Vert(mesh, Place(ring, a), outward, a);
        Vert(mesh, Place(ring, b), outward, b);
    }
    for (int k = 0; k < n; ++k)
    {
        const auto a = first + 2 * k;
        const auto b = first + 2 * ((k + 1) % n);
        Quad(mesh, Milky, a, b, b + 1, a + 1, outward);
    }
}

inline Outline Inset(const Outline& o, float d)
{
    Outline q;
    for (int k = 0; k < o.Count(); ++k)
    {
        const auto& p = o.points[k];
        const Vec2 next = o.Normal(k);
        const Vec2 n = Unit(Add(o.Normal((k - 1 + o.Count()) % o.Count()), next));
        q.Add(Subtract(p.p, Scale(n, d / std::max(.35f, Dot2(n, next)))), p.mat, p.part);
    }
    q.Close();
    q.v = o.v;
    q.length = o.length;
    return q;
}

inline Vec3 SlerpNormal(Vec3 a, Vec3 b, float t)
{
    if (t <= 0.f) return Normalize(a);
    if (t >= 1.f) return Normalize(b);
    const float angle = std::acos(std::clamp(Dot(a, b), -1.f, 1.f));
    const float sinAngle = std::sin(angle);
    if (sinAngle < 1e-6f) return Normalize(Lerp(a, b, t));
    return Normalize(a * (std::sin(angle * (1.f - t)) / sinAngle) + b * (std::sin(angle * t) / sinAngle));
}

inline Ring Ahead(Ring ring, float distance)
{
    ring.p = ring.p + ring.tangent * distance;
    ring.metres += distance;
    return ring;
}

inline void ExitLip(FlumeMesh& mesh, const Outline& o, const Ring& end, int lod)
{
    constexpr float run = .06f, radius = T * .5f;
    const int steps = lod == 0 ? 3 : lod == 1 ? 2 : 1;
    std::vector<Ring> rings{end, Ahead(end, run - radius)};
    std::vector<Outline> outlines{o, o};
    for (int k = 1; k <= steps; ++k)
    {
        const float phi = (75.f * k / steps) * Deg2Rad;
        rings.push_back(Ahead(end, run - radius + radius * std::sin(phi)));
        outlines.push_back(Inset(o, radius * (1.f - std::cos(phi))));
    }
    for (int k = 0; k < o.Count(); ++k)
    {
        const int k1 = (k + 1) % o.Count();
        const FlumeMaterial mat = o.points[k1].mat;
        const float va = V(o, k, 0, mat, 1.f);
        const float vb = V(o, k, 1, mat, 1.f);
        std::uint32_t prevA = 0, prevB = 0;
        for (size_t j = 0; j < rings.size(); ++j)
        {
            const Ring& ring = rings[j];
            const Outline& current = outlines[j];
            const float turn = static_cast<float>(j) / (rings.size() - 1);
            const Vec3 na = SlerpNormal(Direction(ring, PointNormal(current, k, k)), ring.tangent, turn * turn);
            const Vec3 nb = SlerpNormal(Direction(ring, PointNormal(current, k1, k)), ring.tangent, turn * turn);
            const auto a = Vert(mesh, Place(ring, current.points[k].p), na, {ring.metres, va});
            const auto b = Vert(mesh, Place(ring, current.points[k1].p), nb, {ring.metres, vb});
            if (j > 0) Quad(mesh, mat, prevA, prevB, b, a, SlerpNormal(Direction(ring, o.Normal(k)), ring.tangent, turn));
            prevA = a;
            prevB = b;
        }
    }
    EndFace(mesh, outlines.back(), rings.back(), rings.back().tangent, Ivory);
}

inline void ShellPiece(FlumeMesh& mesh, const Path& path, int k, int lod)
{
    const auto& pieces = path.Pieces();
    const Piece& p = pieces[k];
    const auto rings = Rings(path, p, lod);
    const Ring& first = rings.front();
    const Ring& last = rings.back();
    const bool startFace = pieces[k - 1].style != p.style;
    const bool isLast = k == static_cast<int>(pieces.size()) - 1;
    const bool endFace = !isLast && pieces[k + 1].style != p.style;
    if (p.style == Style::SLA)
    {
        const Outline outer = Tube(lod, true, p.Near());
        const Outline inner = Tube(lod, false, p.Near());
        Sweep(mesh, outer, rings, SeamScale(outer));
        Sweep(mesh, inner, rings, SeamScale(inner));
        if (startFace) EndAnnulus(mesh, outer, inner, first, -first.tangent);
        if (endFace || isLast) EndAnnulus(mesh, outer, inner, last, last.tangent);
        return;
    }

    const auto channel = Channel(lod, p.style, p.Near());
    const auto cutMaterial = p.style == Style::SLC ? Cap : Ivory;
    Sweep(mesh, channel, rings, 1.f);
    if (startFace) EndFace(mesh, channel, first, -first.tangent, cutMaterial);
    if (endFace) EndFace(mesh, channel, last, last.tangent, cutMaterial);
    if (isLast) ExitLip(mesh, channel, last, lod);
    if (p.style == Style::SLC)
    {
        const auto cap = LidOutline(lod, p.Near());
        Sweep(mesh, cap, rings, SeamScale(cap));
        if (startFace) EndFace(mesh, cap, first, -first.tangent, Cap);
        if (endFace || isLast) EndFace(mesh, cap, last, last.tangent, Cap);
    }
}

} // namespace flume_detail

// FrontRoomsStructureFlume's NEW laminate shells, style junction end faces and rolled exit lip.
// The shell stream excludes the separate flange assemblies, bolts, water film and support structure.
inline std::vector<FlumeShellCluster> BuildFlumeShells(const Path& path)
{
    const auto& frames = path.Frames();
    const auto& pieces = path.Pieces();
    std::vector<FlumeShellCluster> clusters;
    float length = 0.f;
    for (int k = 1; k < static_cast<int>(pieces.size()); ++k)
    {
        const Piece& p = pieces[k];
        const float along = frames[p.last].metres - frames[p.first].metres;
        if (clusters.empty() || p.zone != clusters.back().zone || length + along > 9.2f)
        {
            clusters.push_back({p.zone, k, k, {}});
            length = 0.f;
        }
        length += along;
        auto& cluster = clusters.back();
        cluster.lastPiece = k;
        for (int lod = 0; lod < static_cast<int>(cluster.lods.size()); ++lod)
            flume_detail::ShellPiece(cluster.lods[lod], path, k, lod);
    }
    return clusters;
}

} // namespace frontrooms::migration::sp1_slide
