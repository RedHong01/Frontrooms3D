#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration::stair_plates
{
    enum class Plate { ExitDoor, IdSign, IdSignFar, FarDoor, NotAnExit, LetterA };
    enum class Shell { Walkable, Vestibule };
    struct Vec3 { float x, y, z; };
    struct Size { float width, height; };

    constexpr Size Dimensions(Plate kind)
    {
        constexpr float In = .0254f;
        switch (kind)
        {
        case Plate::ExitDoor:
        case Plate::FarDoor: return {11 * In, 5 * In};
        case Plate::IdSign:
        case Plate::IdSignFar: return {12 * In, 14 * In};
        case Plate::NotAnExit: return {12 * In, 3 * In};
        case Plate::LetterA: return {6 * In, 6 * In};
        }
        return {};
    }

    struct Hanging
    {
        Plate kind;
        Vec3 origin, outward;
        bool ownLights;
    };

    // Hinge-local Unity metres: x is the face, y up, z from hinge to latch.
    constexpr std::array<Hanging, 2> FixedFarDoor(Shell shell)
    {
        constexpr float Face = .025f, PlateOut = .001f, SignY = 1.524f;
        const bool walkable = shell == Shell::Walkable;
        const float along = walkable ? (1.f - .02f) * .5f : .5f;
        return {{
            {Plate::FarDoor, {Face + PlateOut, SignY, along}, {1, 0, 0}, true},
            {Plate::NotAnExit, {-Face - (walkable ? PlateOut : 0.f), SignY, along}, {-1, 0, 0}, false},
        }};
    }

    // The two authored ID anchors in shell-local Unity metres. The caller's map root
    // may rebase after a floor change. The lower display is k+1 on that same shell.
    constexpr std::array<Hanging, 2> LandingIds(Shell shell)
    {
        constexpr float Wall = .08f + .02f + .01f + .06f;
        constexpr float Inner = 1.5f - Wall;
        constexpr float Side = .88f, Height = 1.524f;
        if (shell == Shell::Walkable)
            return {{
                {Plate::IdSign, {Side, Height, Wall}, {0, 0, 1}, true},
                {Plate::IdSignFar, {-Side, -3.5f + Height, Wall}, {0, 0, 1}, true},
            }};
        return {{
            {Plate::IdSign, {Side, Height, -Inner}, {0, 0, 1}, true},
            {Plate::IdSignFar, {Side, Height, Inner}, {0, 0, -1}, true},
        }};
    }

    struct Vertex
    {
        Vec3 position, normal, tangent;
        float u, v, binormalSign;
    };
    inline constexpr float Thickness = .0016f, Radius = .0032f;
    inline constexpr int ArcSegments = 4, Contour = 4 * (ArcSegments + 1);

    // Same front fan and open-backed rounded edge as FrontRoomsStairKit.PlateSlab.
    // Emits Unreal-local metres (+x front, -y viewer right, +z up) and top-down UV0.
    template<class EmitVertex, class EmitTriangle>
    void Slab(Plate kind, EmitVertex emitVertex, EmitTriangle emitTriangle)
    {
        struct Vec2 { float x, y; };
        const auto [width, height] = Dimensions(kind);
        const std::array<Vec2, 4> corners{{
            {width - Radius, Radius}, {width - Radius, height - Radius},
            {Radius, height - Radius}, {Radius, Radius},
        }};
        std::array<Vec2, Contour> contour;
        for (int c = 0; c != 4; ++c)
            for (int i = 0; i <= ArcSegments; ++i)
            {
                constexpr float HalfPi = 1.5707963267948966f;
                const float a = (c - 1) * HalfPi + i * HalfPi / ArcSegments;
                contour[c * (ArcSegments + 1) + i] = {
                    corners[c].x + std::cos(a) * Radius, corners[c].y + std::sin(a) * Radius};
            }

        const auto vertex = [&](Vec2 p, float depth, Vec2 uv, Vec3 n, Vec3 t, float hand)
        {
            emitVertex(Vertex{{depth, width * .5f - p.x, p.y - height * .5f},
                n, t, uv.x / width, 1.f - uv.y / height, hand});
        };
        constexpr Vec3 Front{1, 0, 0}, Right{0, -1, 0};
        const Vec2 center{width * .5f, height * .5f};
        vertex(center, Thickness, center, Front, Right, 1.f);
        for (const auto p : contour) vertex(p, Thickness, p, Front, Right, 1.f);
        for (int i = 0; i != Contour; ++i)
            emitTriangle(0, 1 + i, 1 + (i + 1) % Contour);

        for (int i = 0; i != Contour; ++i)
        {
            const Vec2 p = contour[i], next = contour[(i + 1) % Contour];
            const float dx = next.x - p.x, dy = next.y - p.y;
            const float invLength = 1.f / std::sqrt(dx * dx + dy * dy);
            const Vec3 side{0, -dy * invLength, -dx * invLength};
            const Vec3 along{0, -dx * invLength, dy * invLength};
            vertex(p, 0, p, side, along, 1.f);
            vertex(next, 0, next, side, along, 1.f);
            vertex(next, Thickness, {next.x, next.y + Thickness}, side, along, 1.f);
            vertex(p, Thickness, {p.x, p.y + Thickness}, side, along, 1.f);
            const int base = 1 + Contour + i * 4;
            emitTriangle(base, base + 1, base + 2);
            emitTriangle(base, base + 2, base + 3);
        }
    }
}
