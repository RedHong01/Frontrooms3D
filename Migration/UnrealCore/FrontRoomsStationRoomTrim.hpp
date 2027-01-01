#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace frontrooms::station_room_trim
{
    struct Point
    {
        float x, y, z;
        Point operator+(Point b) const { return {x + b.x, y + b.y, z + b.z}; }
        Point operator-(Point b) const { return {x - b.x, y - b.y, z - b.z}; }
        Point operator*(float k) const { return {x * k, y * k, z * k}; }
        Point operator/(float k) const { return {x / k, y / k, z / k}; }
        float Dot(Point b) const { return x * b.x + y * b.y + z * b.z; }
        Point Cross(Point b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
        float Length() const { return std::sqrt(Dot(*this)); }
        Point Unit() const { const float n = Length(); return n > 1.e-5f ? *this / n : Point{}; }
    };

    struct UV { float u, v; };
    struct Vertex { Point position, normal; UV uv; };
    using Triangle = std::array<std::int32_t, 3>;

    struct Mesh
    {
        std::vector<Vertex> vertices;
        std::vector<Triangle> triangles;
    };

    // The gallery's window in the west or the east wall (c6fbf18f): that wall's inner face, and the window's middle along it.
    struct Glass { float face, middle; };
    inline constexpr float GlassCasingHalf = .775f;

    struct Room
    {
        float west, east, south, north;
        float riserX, riserZ;
        float d0, d1, e1x0, e1x1, e2z0, e2z1;
        float wallHalf;
        bool doors;
        std::optional<Glass> glass{};
        bool oneDoor = false; // The west opening is a wall: its rail and base run on. (Unity's trim still stops at the door that was there.)
    };

    struct Trim { Mesh rail, base, border; };

    struct Liner { float ceiling, facadeFace, proud; };
    struct Panel { Point center, size; };
    struct LinerPlan
    {
        float innerFace;
        std::array<Panel, 2> panels;
    };

    inline std::optional<LinerPlan> PlanLiner(const Room& room, const Liner& liner)
    {
        const float west = room.west + room.wallHalf, east = room.east - room.wallHalf;
        if (liner.ceiling <= 0.f || liner.proud <= 0.f || west >= room.d0 || room.d1 >= east) return {};
        const float center = room.south + liner.facadeFace + liner.proud * .5f;
        const auto panel = [&](float left, float right)
        {
            return Panel{{(left + right) * .5f, liner.ceiling * .5f, center}, {right - left, liner.ceiling, liner.proud}};
        };
        return LinerPlan{room.south + liner.facadeFace + liner.proud, {panel(west, room.d0), panel(room.d1, east)}};
    }

    struct Entrance
    {
        float axis, width, headerBottom;
        float leafWidth, leafHeight, leafDepth;
        float trimFace, trimProud;
    };

    enum class EntrancePart { Leaf, Jamb, Head };
    struct EntrancePanel { Panel panel; EntrancePart part; };

    inline std::array<EntrancePanel, 5> PlanEntrance(const Room& room, const Entrance& entry)
    {
        const float face = room.south + room.wallHalf;
        const auto leaf = [&](float side)
        {
            return EntrancePanel{{
                {entry.axis + side * (entry.width * .5f - entry.leafWidth * .5f - .04f),
                    entry.leafHeight * .5f, face + entry.leafDepth * .5f},
                {entry.leafWidth, entry.leafHeight, entry.leafDepth}}, EntrancePart::Leaf};
        };
        const auto jamb = [&](float side)
        {
            return EntrancePanel{{
                {entry.axis + side * (entry.width * .5f + entry.trimFace * .5f),
                    entry.headerBottom * .5f, face + entry.trimProud * .5f},
                {entry.trimFace, entry.headerBottom, entry.trimProud}}, EntrancePart::Jamb};
        };
        const EntrancePanel head{{
            {entry.axis, entry.headerBottom + entry.trimFace * .5f, face + entry.trimProud * .5f},
            {entry.width + entry.trimFace * 2.f, entry.trimFace, entry.trimProud}}, EntrancePart::Head};
        return {leaf(-1.f), jamb(-1.f), leaf(1.f), jamb(1.f), head};
    }

    inline constexpr float RailProud = .028f;
    inline constexpr float BaseProud = .006f;
    inline constexpr float BorderWidth = .305f;
    inline constexpr float BorderLift = .004f;
    inline constexpr float DoorStop = .05f;

    inline UV Planar(Point p, Point normal)
    {
        const float x = std::abs(normal.x), y = std::abs(normal.y), z = std::abs(normal.z);
        if (y >= x && y >= z) return {p.x, p.z};
        if (x >= z) return {p.z * (normal.x >= 0.f ? 1.f : -1.f), p.y};
        return {-p.x * (normal.z >= 0.f ? 1.f : -1.f), p.y};
    }

    inline void Quad(Mesh& mesh, Point a, Point b, Point c, Point d)
    {
        const Point normal = (b - a).Cross(c - a).Unit();
        const auto i = static_cast<std::int32_t>(mesh.vertices.size());
        for (Point p : {a, b, c, d}) mesh.vertices.push_back({p, normal, Planar(p, normal)});
        mesh.triangles.push_back({i, i + 1, i + 2});
        mesh.triangles.push_back({i, i + 2, i + 3});
    }

    inline void CapTriangle(Mesh& mesh, Point a, Point b, Point c, Point facing)
    {
        if ((b - a).Cross(c - a).Dot(facing) < 0.f) std::swap(b, c);
        const auto i = static_cast<std::int32_t>(mesh.vertices.size());
        const Point normal = facing.Unit();
        for (Point p : {a, b, c}) mesh.vertices.push_back({p, normal, Planar(p, facing)});
        mesh.triangles.push_back({i, i + 1, i + 2});
    }

    struct Run { Point start, end, outward; };

    inline std::array<Run, 9> Runs(const Room& r, float southFace, float proud)
    {
        const float w = r.west + r.wallHalf, e = r.east - r.wallHalf, n = r.north - r.wallHalf;
        const float casing = r.doors ? .0488f : .05f;
        const float westEnd = r.oneDoor ? n : r.e2z0 - casing, westStart = r.oneDoor ? n : r.e2z1 + casing;
        return {{
            {{w, 0.f, southFace}, {r.d0 - DoorStop, 0.f, southFace}, {0.f, 0.f, 1.f}},
            {{r.d1 + DoorStop, 0.f, southFace}, {e, 0.f, southFace}, {0.f, 0.f, 1.f}},
            {{w, 0.f, southFace + proud}, {w, 0.f, westEnd}, {1.f, 0.f, 0.f}},
            {{w, 0.f, westStart}, {w, 0.f, n}, {1.f, 0.f, 0.f}},
            {{w + proud, 0.f, n}, {r.e1x0 - casing, 0.f, n}, {0.f, 0.f, -1.f}},
            {{r.e1x1 + casing, 0.f, n}, {r.riserX - proud, 0.f, n}, {0.f, 0.f, -1.f}},
            {{r.riserX, 0.f, r.riserZ - proud}, {r.riserX, 0.f, n}, {-1.f, 0.f, 0.f}},
            {{r.riserX, 0.f, r.riserZ}, {e, 0.f, r.riserZ}, {0.f, 0.f, -1.f}},
            {{e, 0.f, southFace + proud}, {e, 0.f, r.riserZ - proud}, {-1.f, 0.f, 0.f}}
        }};
    }

    struct SectionPoint { float out, height; };
    inline constexpr std::array<SectionPoint, 6> RailProfile{{
        {0.f, .78f}, {RailProud - .010f, .78f}, {RailProud, .78f + .010f},
        {RailProud, .93f - .010f}, {RailProud - .010f, .93f}, {0.f, .93f}
    }};
    inline constexpr std::array<SectionPoint, 5> BaseProfile{{
        {0.f, 0.f}, {BaseProud, 0.f}, {BaseProud, .10f - .003f}, {BaseProud - .003f, .10f}, {0.f, .10f}
    }};

    template <std::size_t Count>
    void AddRun(Mesh& mesh, const Run& run, const std::array<SectionPoint, Count>& profile)
    {
        constexpr Point up{0.f, 1.f, 0.f};
        const Point offset = run.end - run.start;
        const float length = offset.Length();
        if (length < .01f) return;
        const Point along = offset / length, end = run.start + along * length;
        const auto at = [&](Point origin, SectionPoint p) { return origin + run.outward * p.out + up * p.height; };
        for (std::size_t i = 0; i + 1 < Count; ++i)
        {
            const SectionPoint p = profile[i], q = profile[i + 1];
            const Point a = at(run.start, p), b = at(run.start, q), c = at(end, q), d = at(end, p);
            const Point normal = run.outward * (q.height - p.height) - up * (q.out - p.out);
            if ((b - a).Cross(c - a).Dot(normal) < 0.f) Quad(mesh, d, c, b, a);
            else Quad(mesh, a, b, c, d);
        }
        for (std::size_t i = 1; i + 1 < Count; ++i)
        {
            CapTriangle(mesh, at(run.start, profile[0]), at(run.start, profile[i]), at(run.start, profile[i + 1]), along * -1.f);
            CapTriangle(mesh, at(end, profile[0]), at(end, profile[i]), at(end, profile[i + 1]), along);
        }
    }

    // The rail stops at the window's casing on both sides; the base runs on below its sill. Both walls' runs go north.
    inline void AddRail(Mesh& mesh, const Run& run, const std::optional<Glass>& glass)
    {
        if (!glass || std::abs(run.start.x - glass->face) >= .01f || std::abs(run.end.x - glass->face) >= .01f)
            return AddRun(mesh, run, RailProfile);
        Run south = run, north = run;
        south.end.z = std::min(run.end.z, glass->middle - GlassCasingHalf);
        north.start.z = std::max(run.start.z, glass->middle + GlassCasingHalf);
        if (south.end.z > run.start.z) AddRun(mesh, south, RailProfile);
        if (north.start.z < run.end.z) AddRun(mesh, north, RailProfile);
    }

    struct Rect { float x0, z0, x1, z1; };

    inline std::array<Rect, 7> Border(const Room& r, float southFace)
    {
        constexpr float a = BorderWidth;
        const float w = r.west + r.wallHalf, e = r.east - r.wallHalf, n = r.north - r.wallHalf;
        const float s = southFace, rx = r.riserX, rz = r.riserZ;
        return {{
            {w, s, r.d0, s + a},
            {r.d1, s, e, s + a},
            {w, s + a, w + a, n},
            {w + a, n - a, rx, n},
            {e - a, s + a, e, rz},
            {rx - a, rz - a, e - a, rz},
            {rx - a, rz, rx, n - a}
        }};
    }

    inline Trim Build(const Room& room, float southFace)
    {
        Trim result;
        for (const auto& run : Runs(room, southFace, RailProud)) AddRail(result.rail, run, room.glass);
        for (const auto& run : Runs(room, southFace, BaseProud)) AddRun(result.base, run, BaseProfile);
        for (const auto& rect : Border(room, southFace))
            if (rect.x1 - rect.x0 >= .001f && rect.z1 - rect.z0 >= .001f)
                Quad(result.border, {rect.x0, BorderLift, rect.z0}, {rect.x0, BorderLift, rect.z1},
                    {rect.x1, BorderLift, rect.z1}, {rect.x1, BorderLift, rect.z0});
        return result;
    }
}
