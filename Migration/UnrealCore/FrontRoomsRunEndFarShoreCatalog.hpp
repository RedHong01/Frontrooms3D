#pragma once

#include "FrontRoomsRunEndFarShore.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace frontrooms::migration::run_recede::far_shore
{
    inline constexpr float RawHalf = 1.47f, RawBack = 1.67f, RawFloor = -.025f;
    inline constexpr float RawSoffit = 3.375f, RawEnd = 42.1f, Inner = 1.42f;
    inline constexpr float LiningOut = 1.46f, RoofTop = 3.f, Soffit = 2.9f;
    inline constexpr float BlockLength = .4f, BlockCourse = .2f, BlockJoint = .01f, MortarBack = .008f;
    inline constexpr float CollarStart = 17.60f, CollarEnd = 17.92f, CollarProud = .006f;

    enum class Attachment { Fixed, Island };
    enum class Part { RawShell, FixedCollar, MovingCollar, IslandPlate };
    enum class Shape { Box, Quad };
    enum class Finish { Mortar, Block0, Block1, Block2, Slab, Deck, Steel, Galvanised, Chalk, DarkSteel, Wool };

    struct Piece
    {
        Part part;
        Shape shape;
        Attachment attachment;
        Finish finish;
        std::array<Point, 4> vertices;
        Point normal;
    };

    // These recipes create only render geometry. Production retains the parent Run
    // dress colliders, including its continuous surface at y=0. FD2 colliders move
    // because FireFrame(1) is reparented. The goal head has its own transform.
    inline constexpr Point BaseFloorMin{-Inner, -.02f, 0.f};
    inline constexpr Point BaseFloorMax{Inner, 0.f, Length};
    inline constexpr std::array<int, 3> CarriedCellObjects{6, 7, 8};
    inline constexpr std::array<int, 4> CandidateCarriedDressCells{5, 6, 7, 8};
    inline Point Transform(Point point, Attachment attachment, float displacement)
    {
        if (attachment == Attachment::Island) point.z += displacement;
        return point;
    }

    inline std::uint32_t BlockHash(std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        auto hash = (a * 73856093u) ^ (b * 19349663u) ^ (c * 83492791u);
        hash ^= hash >> 13;
        hash *= 0x5bd1e995u;
        hash ^= hash >> 15;
        return hash & 0x7fffffffu;
    }

    inline Finish BlockFinish(int brick, int course, int side)
    {
        return static_cast<Finish>(static_cast<unsigned>(Finish::Block0) + BlockHash(brick, course, side) % 3);
    }

    inline float Hash01(int a, int b) { return static_cast<float>(BlockHash(a, b, 5) % 10007u) / 10007.f; }

    inline std::vector<Piece> BuildGeometry()
    {
        std::vector<Piece> pieces;
        pieces.reserve(2200);
        Part part = Part::RawShell;
        Attachment attachment = Attachment::Fixed;
        const auto box = [&](float xa, float ya, float za, float xb, float yb, float zb, Finish finish)
        {
            pieces.push_back({part, Shape::Box, attachment, finish, {{{xa, ya, za}, {xb, yb, zb}, {}, {}}}, {}});
        };
        const auto span = [&](float xa, float xb, float ya, float yb, float za, float zb, Finish finish)
        {
            box(std::min(xa, xb), std::min(ya, yb), std::min(za, zb),
                std::max(xa, xb), std::max(ya, yb), std::max(za, zb), finish);
        };
        const auto bolt = [&](Point c, Point size)
        {
            box(c.x-size.x*.5f, c.y-size.y*.5f, c.z-size.z*.5f,
                c.x+size.x*.5f, c.y+size.y*.5f, c.z+size.z*.5f, Finish::Steel);
        };
        const auto quad = [&](Point a, Point b, Point c, Point d, Point normal, Finish finish)
        {
            pieces.push_back({part, Shape::Quad, attachment, finish, {a, b, c, d}, normal});
        };

        constexpr int courses = 17;
        for (float s : {-1.f, 1.f})
        {
            const float xf = s * RawHalf, xm = s * (RawHalf + MortarBack);
            const Point normal{-s, 0.f, 0.f};
            quad({xm, RawFloor, Joint}, {xm, RawSoffit, Joint}, {xm, RawSoffit, RawEnd}, {xm, RawFloor, RawEnd}, normal, Finish::Mortar);
            for (int k = 0; k < courses; ++k)
            {
                const float y0 = RawFloor + k * BlockCourse;
                const float y1 = std::min(RawSoffit - BlockJoint * .5f, y0 + BlockCourse - BlockJoint);
                const float off = (k & 1) == 0 ? 0.f : BlockLength * .5f;
                for (int j = 0; j < 200; ++j)
                {
                    const float z0 = Joint - off + j * BlockLength;
                    if (z0 >= RawEnd) break;
                    const float za = std::max(Joint, z0), zb = std::min(RawEnd, z0 + BlockLength - BlockJoint);
                    if (zb - za < .03f) continue;
                    quad({xf, y0, za}, {xf, y1, za}, {xf, y1, zb}, {xf, y0, zb}, normal, BlockFinish(j, k, s > 0.f ? 7 : 3));
                }
            }
            span(s * (RawHalf + MortarBack + .002f), s * RawBack, RawFloor - .2f, RawSoffit + .2f, Joint, RawEnd, Finish::Mortar);
        }
        constexpr Point front{0.f, 0.f, 1.f};
        quad({-RawHalf, RoofTop, Joint-MortarBack}, {RawHalf, RoofTop, Joint-MortarBack},
             {RawHalf, RawSoffit, Joint-MortarBack}, {-RawHalf, RawSoffit, Joint-MortarBack}, front, Finish::Mortar);
        for (int k = 0; k < courses; ++k)
        {
            const float y0 = RawFloor + k * BlockCourse;
            const float y1 = std::min(RawSoffit - BlockJoint * .5f, y0 + BlockCourse - BlockJoint);
            if (y1 <= RoofTop + .02f) continue;
            const float ya = std::max(y0, RoofTop);
            const float off = (k & 1) == 0 ? 0.f : BlockLength * .5f;
            for (int j = 0; j < 20; ++j)
            {
                const float x0 = -RawHalf - off + j * BlockLength;
                if (x0 >= RawHalf) break;
                const float xa = std::max(-RawHalf, x0), xb = std::min(RawHalf, x0 + BlockLength - BlockJoint);
                if (xb - xa < .03f) continue;
                quad({xa, ya, Joint}, {xa, y1, Joint}, {xb, y1, Joint}, {xb, ya, Joint}, front, BlockFinish(j, k, 11));
            }
        }

        box(-RawBack, RoofTop, Joint-.1f, RawBack, RawSoffit+.2f, Joint-MortarBack-.002f, Finish::Mortar);
        box(-RawHalf, RawFloor-.2f, Joint, RawHalf, RawFloor, RawEnd, Finish::Slab);
        box(-RawBack, RawSoffit, Joint-.1f, RawBack, RawSoffit+.2f, RawEnd, Finish::Deck);
        for (float s : {-1.f, 1.f})
        {
            box(s*.95f-.025f, RawFloor-.01f, Joint, s*.95f+.025f, RawFloor+.0015f, RawEnd-.05f, Finish::Steel);
            for (float z = Joint + .75f; z < RawEnd - .2f; z += 1.5f)
                box(s*.95f-.07f, RawFloor, z-.03f, s*.95f+.07f, RawFloor+.004f, z+.03f, Finish::Galvanised);
        }
        for (float s : {-1.f, 1.f})
            span(s*(RawHalf-.0006f), s*RawHalf, 1.197f, 1.203f, Joint+.15f, RawEnd-.2f, Finish::Chalk);
        box(-.004f, RawFloor, Joint+.25f, .004f, RawFloor+.0006f, RawEnd-.2f, Finish::Chalk);
        for (float z = 21.f; z < RawEnd - .1f; z += 3.f)
            box(-.25f, RawFloor, z-.004f, .25f, RawFloor+.0006f, z+.004f, Finish::Chalk);

        part = Part::FixedCollar;
        for (float s : {-1.f, 1.f})
        {
            span(s*Inner, s*(Inner-CollarProud), 0.f, Soffit, CollarStart, Joint, Finish::Galvanised);
            span(s*(Inner-CollarProud), s*RawHalf, RawFloor, RoofTop, Joint-.006f, Joint, Finish::Galvanised);
            for (float y = .25f; y < Soffit - .1f; y += .45f)
                bolt({s*(Inner-CollarProud-.004f), y, CollarStart+.1f}, {.008f,.022f,.022f});
            span(s*(Inner-CollarProud), s*(Inner-.028f), 1.515f, 1.545f, 17.665f, 17.715f, Finish::DarkSteel);
            span(s*(Inner-.012f), s*(Inner-.002f), .01f, Soffit-.01f, Joint-.004f, Joint+.004f, Finish::Wool);
        }
        box(-Inner, Soffit-CollarProud, CollarStart, Inner, Soffit, Joint, Finish::Galvanised);
        box(-RawHalf, Soffit-CollarProud, Joint-.006f, RawHalf, RoofTop+.005f, Joint, Finish::Galvanised);
        for (float x = -1.2f; x < 1.25f; x += .45f)
            bolt({x, Soffit-CollarProud-.004f, CollarStart+.1f}, {.022f,.008f,.022f});
        box(-Inner, RawFloor, Joint-.04f, Inner, .002f, Joint, Finish::Galvanised);
        box(-Inner+.004f, Soffit-.012f, Joint-.004f, Inner-.004f, Soffit-.002f, Joint+.004f, Finish::Wool);

        part = Part::MovingCollar;
        attachment = Attachment::Island;
        for (float s : {-1.f, 1.f})
        {
            span(s*Inner, s*(Inner-CollarProud), 0.f, Soffit, Joint, CollarEnd, Finish::Galvanised);
            span(s*(Inner-CollarProud), s*(LiningOut+.005f), RawFloor, RoofTop+.005f, Joint, Joint+.006f, Finish::Galvanised);
            for (float y = .25f; y < Soffit - .1f; y += .45f)
                bolt({s*(Inner-CollarProud-.004f), y, (Joint+CollarEnd)*.5f}, {.008f,.022f,.022f});
            span(s*(Inner-.004f), s*Inner, 1.865f, 1.935f, 17.04f, CollarEnd, Finish::DarkSteel);
        }
        box(-Inner, Soffit-CollarProud, Joint, Inner, Soffit, CollarEnd, Finish::Galvanised);
        box(-LiningOut-.005f, Soffit-CollarProud, Joint, LiningOut+.005f, RoofTop+.005f, Joint+.006f, Finish::Galvanised);
        box(-1.40f, 0.f, Joint-.10f, 1.40f, .006f, Joint+.10f, Finish::Galvanised);
        for (float x = -1.25f; x < 1.3f; x += .5f)
            bolt({x, .007f, Joint+.06f}, {.02f,.004f,.02f});
        part = Part::IslandPlate;
        box(-LiningOut, RawFloor, Joint, LiningOut, -.02f, Rest, Finish::Galvanised);
        return pieces;
    }

    struct Spot
    {
        Point origin;
        Point direction;
        float fullOuterDegrees, fullInnerDegrees, intensity, range;
        Point rgb;
    };

    inline constexpr Point WorkHook(int index)
    {
        return {index % 2 == 0 ? .10f : -.06f, RawSoffit-.02f, Joint+1.5f+3.f*index};
    }

    inline constexpr Spot WorkLamp(int index)
    {
        auto bulb = WorkHook(index);
        bulb.y = 3.10f;
        return {bulb, {0.f,-1.f,0.f}, 140.f, 100.f, 8.5f, 5.5f, {1.f,.70f,.40f}};
    }

    inline constexpr Spot BounceLamp(int index)
    {
        return {{0.f,.3f,Joint+4.5f+6.f*index}, {0.f,1.f,0.f}, 165.f,120.f,1.8f,6.f,{1.f,.78f,.55f}};
    }

    inline float WorkLampUncover(float mouth, float lampZ)
    {
        return Smooth((mouth - (lampZ - .2f)) / .8f);
    }
}
