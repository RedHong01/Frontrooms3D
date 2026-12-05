#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace frontrooms::migration::exitChain
{
    // Authored metre coordinates: +X push face, +Y up, +Z from hinge to latch.
    inline constexpr float Pi = 3.14159265358979323846f;

    struct Vector
    {
        float x = 0, y = 0, z = 0;
        constexpr Vector operator+(Vector rhs) const { return {x + rhs.x, y + rhs.y, z + rhs.z}; }
        constexpr Vector operator-(Vector rhs) const { return {x - rhs.x, y - rhs.y, z - rhs.z}; }
        constexpr Vector operator-() const { return {-x, -y, -z}; }
        constexpr Vector operator*(float s) const { return {x * s, y * s, z * s}; }
    };

    inline constexpr Vector Right{1, 0, 0};
    inline constexpr Vector Up{0, 1, 0};
    inline constexpr Vector Forward{0, 0, 1};

    constexpr float Dot(Vector a, Vector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    constexpr Vector Cross(Vector a, Vector b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    inline float Length(Vector value) { return std::sqrt(Dot(value, value)); }
    inline Vector Unit(Vector value)
    {
        const float length = Length(value);
        return length > 1.e-5f ? value * (1.f / length) : Vector{};
    }
    constexpr Vector Project(Vector v, Vector normal) { return v - normal * Dot(v, normal); }
    constexpr Vector Lerp(Vector a, Vector b, float t) { return a + (b - a) * t; }

    struct Rotation
    {
        Vector xyz;
        float w = 1.f;
    };

    inline Rotation AngleAxis(float degrees, Vector axis)
    {
        const float half = degrees * (Pi / 360.f);
        return {axis * std::sin(half), std::cos(half)};
    }

    constexpr Rotation Compose(Rotation a, Rotation b)
    {
        return {a.xyz * b.w + b.xyz * a.w + Cross(a.xyz, b.xyz), a.w * b.w - Dot(a.xyz, b.xyz)};
    }

    constexpr Vector Rotate(Rotation rotation, Vector value)
    {
        const Vector twice = Cross(rotation.xyz, value) * 2.f;
        return value + twice * rotation.w + Cross(rotation.xyz, twice);
    }

    struct Pose
    {
        Vector position;
        Rotation rotation;
        constexpr Vector Point(Vector local) const { return position + Rotate(rotation, local); }
    };

    // FrontRoomsExitChainKit, standard EXIT crossbar and push face.
    inline constexpr float WireDiameter = .0095f;
    inline constexpr float LinkLength = .054f;
    inline constexpr float LinkWidth = .034f;
    inline constexpr float LinkPitch = .034f;
    inline constexpr float FloorLinkHeight = .0175f;
    inline constexpr float WrapIn = .10f, WrapOut = .155f, WrapRadius = .031f;
    inline constexpr Vector BarLatch{.095f, 1.f, .89f};
    inline constexpr Vector StapleAnchor{.08f, 1.f, 1.14f};
    inline constexpr Vector StapleApex = StapleAnchor + Right * .03765f;
    inline constexpr float PopTravel = .011f, Swivel = -110.f;
    inline constexpr float ShackleHalf = .017f, ShackleBowCentre = .0128f;
    inline constexpr float HeelPin = 35.f, ToePin = -35.f;
    inline constexpr Vector PlugPoint{0.f, -.046f, 0.f};

    inline Pose LockedBody()
    {
        return {{.152f, .938f, .903f}, Compose(AngleAxis(100.f, Up), AngleAxis(-6.f, Right))};
    }

    inline Pose ReleasedBody()
    {
        // Saved rest of the Unity fall against the standard EXIT, including its 10 degree crack.
        return {{.116617285f, .9367019f, 1.1125466f},
            {{-.09163472f, .76459795f, -.07485393f}, .6335535f}};
    }

    inline Pose Shackle(float pop, float swivel)
    {
        return {{-ShackleHalf, pop, 0.f}, AngleAxis(swivel, Up)};
    }

    struct Link
    {
        Vector centre, tangent, width;
    };

    inline Link BowPin(Pose body, Pose shackle, float angle)
    {
        constexpr float hook = LinkLength * .5f - WireDiameter - .0048f - .0003f;
        const float a = angle * (Pi / 180.f);
        const Vector radial{-std::sin(a), std::cos(a), 0.f};
        const Vector centre = Vector{ShackleHalf, ShackleBowCentre, 0.f} + radial * (ShackleHalf + hook);
        const Rotation rotation = Compose(body.rotation, shackle.rotation);
        return {body.Point(shackle.Point(centre)), Unit(Rotate(rotation, radial)), Unit(Rotate(rotation, Forward))};
    }

    inline constexpr Link StaplePin{StapleApex, Forward, Right};

    struct LockedLine
    {
        std::vector<Vector> raw;
        int staple = 0, wrapStart = 0, wrapEnd = 0;
        float length = 0.f;
    };

    inline float LengthTo(std::span<const Vector> line, int inclusive)
    {
        float length = 0.f;
        for (int i = 1; i <= inclusive; ++i)
            length += Length(line[i] - line[i - 1]);
        return length;
    }

    inline float PathLength(std::span<const Vector> line)
    {
        return LengthTo(line, static_cast<int>(line.size()) - 1);
    }

    inline Vector PointAt(std::span<const Vector> line, float at)
    {
        float covered = 0.f;
        for (std::size_t i = 1; i < line.size(); ++i)
        {
            const float length = Length(line[i] - line[i - 1]);
            if (covered + length >= at || i + 1 == line.size())
                return Lerp(line[i - 1], line[i], length > 1.e-7f ? std::clamp((at - covered) / length, 0.f, 1.f) : 0.f);
            covered += length;
        }
        return line.back();
    }

    inline LockedLine MakeLockedLine()
    {
        const Pose body = LockedBody();
        const Pose shackle = Shackle(0.f, 0.f);
        const Link heel = BowPin(body, shackle, HeelPin);
        const Link toe = BowPin(body, shackle, ToePin);
        LockedLine result;
        auto& line = result.raw;
        line = {heel.centre, heel.centre + heel.tangent * LinkPitch,
            {.158f, .997f, .99f}, {.140f, .998f, 1.03f}, {.128f, .999f, 1.075f}, {.121f, 1.f, 1.108f}};
        result.staple = static_cast<int>(line.size());
        line.insert(line.end(), {StapleApex, StapleApex + Vector{.0015f, -.003f, .032f},
            {.128f, 1.016f, 1.21f}, {.137f, 1.050f, 1.215f}, {.142f, 1.070f, 1.18f},
            {.144f, 1.072f, 1.12f}, {.147f, 1.066f, 1.06f}, {.152f, 1.060f, 1.00f},
            {.156f, 1.055f, .94f}, {.150f, 1.049f, .88f}, {.135f, 1.045f, .835f}, {.114f, 1.040f, .805f}});
        result.wrapStart = static_cast<int>(line.size());
        for (int i = 0; i <= 24; ++i)
        {
            const float share = i / 24.f;
            const float a = -.25f * Pi + share * 2.f * Pi;
            line.push_back(BarLatch + Vector{-WrapRadius * std::sin(a), WrapRadius * std::cos(a),
                -std::lerp(WrapIn, WrapOut, share)});
        }
        result.wrapEnd = static_cast<int>(line.size()) - 1;
        line.insert(line.end(), {{.132f, 1.004f, .762f}, {.150f, .990f, .815f},
            toe.centre + toe.tangent * LinkPitch, toe.centre});
        result.length = PathLength(line);
        return result;
    }

    inline constexpr std::array RestNodes{
        Vector{.11765121f, .98725003f, 1.1177634f}, Vector{.11765f, 1.f, 1.14f},
        Vector{.117653996f, .9872508f, 1.1623956f}, Vector{.117665775f, .95155025f, 1.1628281f},
        Vector{.11767808f, .91585004f, 1.1632882f}, Vector{.11769086f, .8802289f, 1.1637795f},
        Vector{.11770387f, .8446193f, 1.1643157f}, Vector{.117716745f, .809023f, 1.1648996f},
        Vector{.11772933f, .773441f, 1.1655403f}, Vector{.11774121f, .7378741f, 1.1662531f},
        Vector{.117752045f, .70232266f, 1.167049f}, Vector{.11776068f, .6667875f, 1.1679615f},
        Vector{.11776545f, .631269f, 1.1690139f}, Vector{.117765956f, .59576875f, 1.170264f},
        Vector{.117757395f, .5602895f, 1.1717813f}, Vector{.11773681f, .5248369f, 1.1736685f},
        Vector{.117701024f, .48941356f, 1.1759373f}, Vector{.11764893f, .45401946f, 1.1785587f},
        Vector{.11757965f, .41865176f, 1.1814747f}, Vector{.11749622f, .38330913f, 1.1846486f},
        Vector{.1173998f, .34798145f, 1.1880503f}, Vector{.11729073f, .3126685f, 1.1916485f},
        Vector{.117169425f, .2773732f, 1.1954519f}, Vector{.11703387f, .24210435f, 1.199493f},
        Vector{.11688006f, .20687315f, 1.2038356f}, Vector{.11670078f, .17171086f, 1.2086594f},
        Vector{.1164773f, .13667643f, 1.2142932f}, Vector{.11617047f, .10194703f, 1.2215285f},
        Vector{.11572096f, .067927524f, 1.231544f}, Vector{.11497526f, .03620504f, 1.2473607f},
        Vector{.113517016f, .017570253f, 1.2774535f}, Vector{.10998229f, .017500103f, 1.3127223f},
        Vector{.108299345f, .0175f, 1.3481845f}, Vector{.10734948f, .0175f, 1.3836174f},
        Vector{.10652478f, .0175f, 1.4190468f}
    };
    inline constexpr std::array RestTwist{
        0.f, -5.4f, -7.3f, -4.4f, -5.3f, -17.7f, -8.3f, 9.2f, -2.8f, -7.8f, -19.1f, -20.8f,
        -18.7f, -16.4f, -14.8f, -2.9f, .2f, .6f, -4.4f, -17.9f, 1.1f, 8.5f, 23.4f, 19.3f,
        20.6f, 8.f, -9.2f, 1.8f, 18.f, 16.1f, 29.2f, 38.f, 38.f, 18.2f, 31.2f
    };

    inline Vector CarryPlane(Vector preferred, Vector tangent)
    {
        Vector value = Project(preferred, tangent);
        if (Dot(value, value) < 1.e-10f) value = Project(Up, tangent);
        if (Dot(value, value) < 1.e-10f) value = Project(Forward, tangent);
        return Unit(value);
    }

    inline void LayLinks(std::span<Link> links, float wrap, float twist, std::span<const Link> pins,
        std::span<const float> pinWeights = {})
    {
        Vector carried{};
        for (std::size_t i = 0; i < links.size(); ++i)
        {
            auto& link = links[i];
            const Vector axis = link.tangent;
            const Vector firstPlane = std::abs(Dot(axis, Right)) > .9f ? Up : Right;
            carried = CarryPlane(i == 0 ? firstPlane : carried, axis);
            const bool crossed = (i & 1u) != 0;
            const float diagonal = crossed ? -45.f : 45.f;
            Vector width = crossed ? Unit(Cross(axis, carried)) : carried;
            if (twist > 0.f)
                width = Rotate(AngleAxis(twist * RestTwist[std::min(i, RestTwist.size() - 1)], axis), width);
            const Vector centre = link.centre;
            if (wrap > 0.f && centre.z > BarLatch.z - WrapOut - .03f && centre.z < BarLatch.z - WrapIn + .03f)
            {
                const Vector away = centre - Vector{BarLatch.x, BarLatch.y, centre.z};
                const Vector radial = Project(away, axis);
                if (Length(away) < WrapRadius + .02f && Dot(radial, radial) > 1.e-10f)
                    width = Lerp(width, Rotate(AngleAxis(diagonal, axis), Unit(radial)), wrap);
            }
            if (centre.y < FloorLinkHeight + .012f)
            {
                const Vector flat = Project(Up, axis);
                if (Dot(flat, flat) > 1.e-10f) width = Rotate(AngleAxis(diagonal, axis), Unit(flat));
            }
            link.width = width;
        }

        for (std::size_t i = 0; i < pins.size(); ++i)
        {
            const auto& pin = pins[i];
            const float weight = i < pinWeights.size() ? pinWeights[i] : 1.f;
            if (weight <= 0.f) continue;
            const auto best = std::min_element(links.begin(), links.end(), [&](const Link& a, const Link& b)
            {
                const Vector da = a.centre - pin.centre, db = b.centre - pin.centre;
                return Dot(da, da) < Dot(db, db);
            });
            const Vector along = Dot(best->tangent, pin.tangent) < 0.f ? -pin.tangent : pin.tangent;
            if (weight >= 1.f) *best = {pin.centre, along, pin.width};
            else *best = {Lerp(best->centre, pin.centre, weight),
                Unit(Lerp(best->tangent, along, weight)), Lerp(best->width, pin.width, weight)};
        }
        for (Link& link : links)
        {
            const Vector plane = Project(link.width, link.tangent);
            link.width = Dot(plane, plane) > 1.e-12f ? Unit(plane) : Unit(Project(Up, link.tangent));
        }
    }

    inline std::vector<Link> LockedLinks(const LockedLine& line)
    {
        const int count = std::max(2, static_cast<int>(std::floor(line.length / LinkPitch)) + 1);
        std::array<Vector, 64> path;
        for (std::size_t i = 0; i < path.size(); ++i)
            path[i] = PointAt(line.raw, line.length * static_cast<float>(i) / static_cast<float>(path.size() - 1));
        const float length = PathLength(path);
        std::vector<Link> links(count);
        for (int i = 0; i < count; ++i)
        {
            const float at = length * i / static_cast<float>(count - 1);
            const Vector tangent = PointAt(path, std::min(length, at + LinkLength * .5f))
                - PointAt(path, std::max(0.f, at - LinkLength * .5f));
            links[i] = {PointAt(path, at), Dot(tangent, tangent) > 1.e-12f ? Unit(tangent) : Forward, {}};
        }
        const Pose body = LockedBody(), shackle = Shackle(0, 0);
        const Link pins[]{BowPin(body, shackle, HeelPin), StaplePin, BowPin(body, shackle, ToePin)};
        LayLinks(links, 1.f, 0.f, pins);
        return links;
    }

    inline std::vector<Link> ReleasedLinks(std::size_t count)
    {
        std::vector<Vector> nodes(RestNodes.begin(), RestNodes.end());
        if (nodes.size() != count)
        {
            nodes.resize(count);
            const float length = PathLength(RestNodes);
            for (std::size_t i = 0; i < count; ++i)
                nodes[i] = PointAt(RestNodes, length * static_cast<float>(i) / static_cast<float>(count - 1));
        }
        std::vector<Link> links(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            const Vector tangent = nodes[std::min(i + 1, count - 1)] - nodes[i == 0 ? 0 : i - 1];
            links[i] = {nodes[i], Dot(tangent, tangent) > 1.e-12f ? Unit(tangent) : -Up, {}};
        }
        const Link pins[]{BowPin(ReleasedBody(), Shackle(PopTravel, Swivel), HeelPin), StaplePin};
        LayLinks(links, 0.f, 1.f, pins);
        return links;
    }

    struct Detail { int along, sides; };
    inline constexpr std::array Details{Detail{12, 6}, Detail{8, 4}, Detail{6, 3}};

    struct Vertex
    {
        Vector position, normal, tangent;
        float u, v;
    };

    template<class AddVertex, class AddTriangle>
    void Mesh(std::span<const Link> links, Detail detail, AddVertex addVertex, AddTriangle addTriangle)
    {
        const auto [along, sides] = detail;
        const float wire = WireDiameter * .5f * Pi / (sides * std::sin(Pi / sides));
        const float radius = (LinkWidth - WireDiameter) * .5f;
        const float halfStraight = (LinkLength - LinkWidth) * .5f;
        const int ring = sides + 1;
        int base = 0;
        for (const Link& link : links)
        {
            const Vector binormal = Unit(Cross(link.tangent, link.width));
            for (int i = 0; i <= along; ++i)
            {
                const float a = (i % along) * Pi * 2.f / along;
                const float x = std::cos(a), y = std::sin(a);
                const Vector point = link.centre + link.tangent * (x * radius + (x >= 0.f ? halfStraight : -halfStraight))
                    + link.width * (y * radius);
                const Vector tangent = Unit(link.tangent * -y + link.width * x);
                const Vector normal = Unit(Cross(tangent, binormal));
                const Vector side = Cross(tangent, normal);
                for (int j = 0; j <= sides; ++j)
                {
                    const float radial = j * Pi * 2.f / sides;
                    const Vector direction = normal * std::cos(radial) + side * std::sin(radial);
                    addVertex(Vertex{point + direction * wire, direction, tangent, i * .016f, j * Pi * 2.f * wire / sides});
                }
            }
            for (int i = 0; i < along; ++i)
                for (int j = 0; j < sides; ++j)
                {
                    const int a = base + i * ring + j, b = a + ring;
                    addTriangle(a, a + 1, b);
                    addTriangle(b, a + 1, b + 1);
                }
            base += (along + 1) * ring;
        }
    }
}
