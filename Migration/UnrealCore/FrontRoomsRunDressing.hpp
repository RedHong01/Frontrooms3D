#pragma once

#include "FrontRoomsRunAlarm.hpp"

namespace frontrooms::migration::run_rooms
{
    enum class Surface : std::uint8_t { Field, Lane, Accent, Wax, BlockLower, BlockUpper, Soffit, Cove, Count };

    struct DressSlab
    {
        Surface surface;
        AlarmPoint centre, size;
        GridCoord forward{0, 1};
        bool shadow = false;
    };

    struct DressRail
    {
        AlarmPoint position;
        GridCoord forward;
    };

    struct SideDoor
    {
        enum class Plate : std::uint8_t { Electrical, Staff, NotExit };
        float travel;
        int side;
        Plate plate;
    };

    struct PlainDressing
    {
        std::vector<DressSlab> slabs;
        std::vector<DressRail> rails;
        std::vector<SideDoor> doors;
    };

    namespace dress_detail
    {
        constexpr float Face = 1.42f, WallHalf = .08f, Height = 2.90f, LowerTop = 1.20f, CoveHeight = .102f;
        constexpr float Tile = .30f, Wax = .15f, FloorThickness = .02f, FloorTop = .001f;
        constexpr float ArchHalf = .70f, DoorHalf = .50f, ArchTop = 2.20f, DoorTop = 2.10f;

        struct Gap { float from, to, top; };
        struct Wall
        {
            AlarmPoint start;
            GridCoord along, normal;
            float length;
        };

        inline AlarmPoint At(const Wall& wall, float travel, float up, float proud)
        {
            return {wall.start.x + wall.along.x * travel + wall.normal.x * proud, up,
                    wall.start.z + wall.along.y * travel + wall.normal.y * proud};
        }

        template<class Sink>
        void Spans(float length, std::vector<Gap> cuts, Sink&& span)
        {
            std::sort(cuts.begin(), cuts.end(), [](const Gap& a, const Gap& b) { return a.from < b.from; });
            float at = 0.f;
            for (const auto& cut : cuts)
            {
                if (cut.from > at + .001f) span(at, cut.from);
                at = std::max(at, cut.to);
            }
            if (length > at + .001f) span(at, length);
        }

        inline void Floors(PlainDressing& output, float length, float originX)
        {
            const auto slab = [&](Surface material, float x0, float x1, float z0, float z1)
            {
                output.slabs.push_back({material, {(x0+x1)*.5f, FloorTop-FloorThickness*.5f, (z0+z1)*.5f},
                    {x1-x0, FloorThickness, z1-z0}, {0,1}, true});
            };
            slab(Surface::Wax, -Face, -Face+Wax, 0.f, length);
            slab(Surface::Wax, Face-Wax, Face, 0.f, length);
            slab(Surface::Wax, -Face+Wax, Face-Wax, 0.f, Wax);
            slab(Surface::Wax, -Face+Wax, Face-Wax, length-Wax, length);

            const float ix0 = -Face + Wax, ix1 = Face - Wax;
            const auto snap = [&](float local) { return std::floor((originX+local)/Tile+.5f)*Tile-originX; };
            const auto centre = [&](float local) { return (std::floor((originX+local)/Tile)+.5f)*Tile-originX; };
            const float lane0 = snap(-.45f), lane1 = snap(.45f), half = Tile*.5f;
            const float accents[] = {centre(-.6f), centre(.6f)};
            std::array cuts{ix0, ix1, lane0, lane1, accents[0]-half, accents[0]+half, accents[1]-half, accents[1]+half};
            std::sort(cuts.begin(), cuts.end());
            float runStart = ix0;
            Surface runSurface = Surface::Field;
            bool first = true;
            for (std::size_t i = 0; i+1 < cuts.size(); ++i)
            {
                const float a = std::clamp(cuts[i], ix0, ix1), b = std::clamp(cuts[i+1], ix0, ix1);
                if (b-a < .001f) continue;
                const float mid = (a+b)*.5f;
                Surface surface = mid > lane0 && mid < lane1 ? Surface::Lane : Surface::Field;
                for (float accent : accents)
                    if (std::abs(mid-accent) < half) surface = Surface::Accent;
                if (first)
                {
                    runStart = a;
                    runSurface = surface;
                    first = false;
                }
                else if (surface != runSurface)
                {
                    slab(runSurface, runStart, a, Wax, length-Wax);
                    runStart = a;
                    runSurface = surface;
                }
            }
            if (!first) slab(runSurface, runStart, ix1, Wax, length-Wax);
        }

        inline void Reveal(PlainDressing& output, const Wall& face, const Gap& opening)
        {
            constexpr float t = .002f, depth = WallHalf+t, mid = depth*.5f-WallHalf;
            for (int index : {0, 1})
            {
                const int into = index == 0 ? 1 : -1;
                const float edge = index == 0 ? opening.from : opening.to;
                const float jamb = edge + into*t*.5f;
                const GridCoord facing{face.along.x*into, face.along.y*into};
                output.slabs.push_back({Surface::BlockLower, At(face,jamb,LowerTop*.5f,mid), {depth,LowerTop,t}, facing});
                output.slabs.push_back({Surface::Cove, At(face,jamb+into*.0005f,CoveHeight*.5f,mid), {depth,CoveHeight,.003f}, facing});
                output.slabs.push_back({Surface::BlockUpper, At(face,jamb,(LowerTop+opening.top)*.5f,mid), {depth,opening.top-LowerTop,t}, facing});
            }
            output.slabs.push_back({Surface::BlockUpper, At(face,(opening.from+opening.to)*.5f,opening.top-t*.5f,mid),
                {opening.to-opening.from,t,depth}, face.normal});
        }
    }

    inline PlainDressing DressPlainRoom(int cells, float worldOriginX)
    {
        using namespace dress_detail;
        PlainDressing output;
        const float length = cells * MapConstants::CellSizeMeters;
        Floors(output, length, worldOriginX);
        output.slabs.push_back({Surface::Soffit, {0.f,Height-.001f,length*.5f}, {Face*2.f,.002f,length}});

        const float stencil = (cells-2)*3.f+2.f, staff = 5.f*3.f+2.f;
        output.doors.push_back({5.f,1,SideDoor::Plate::Electrical});
        if (staff <= stencil-3.f) output.doors.push_back({staff,-1,SideDoor::Plate::Staff});
        output.doors.push_back({stencil,1,SideDoor::Plate::NotExit});

        const Wall walls[] = {
            {{-Face,0.f,0.f}, {0,1}, {1,0}, length},
            {{Face,0.f,0.f}, {0,1}, {-1,0}, length},
            {{-Face,0.f,WallHalf}, {1,0}, {0,1}, Face*2.f},
            {{-Face,0.f,length-WallHalf}, {1,0}, {0,-1}, Face*2.f}
        };
        for (int index = 0; index < 4; ++index)
        {
            const Wall& wall = walls[index];
            const bool longFace = index < 2;
            std::vector<Gap> openings;
            if (longFace)
            {
                for (const auto& door : output.doors)
                    if (door.side == -wall.normal.x) openings.push_back({door.travel-.545f,door.travel+.545f,2.12f});
            }
            else
            {
                const float half = index == 2 ? ArchHalf : DoorHalf;
                openings.push_back({Face-half,Face+half,index == 2 ? ArchTop : DoorTop});
            }

            const auto layer = [&](Surface material, float from, float to, float bottom, float top, float thickness)
            {
                output.slabs.push_back({material, At(wall,(from+to)*.5f,(bottom+top)*.5f,thickness*.5f),
                    {to-from,top-bottom,thickness}, wall.normal});
            };
            Spans(wall.length, openings, [&](float from, float to)
            {
                layer(Surface::BlockUpper,from,to,LowerTop,Height,.002f);
                layer(Surface::BlockLower,from,to,0.f,LowerTop,.002f);
                layer(Surface::Cove,from,to,0.f,CoveHeight,.003f);
            });
            for (const auto& cut : openings)
                layer(Surface::BlockUpper,cut.from,cut.to,cut.top,Height,.002f);

            if (index == 2) Reveal(output, wall, openings.front());
            if (!longFace) continue;

            // Rail skips the side door and semi-recessed cabinet projections. Skin below keeps the cabinet's gap filled.
            if (index == 0)
                for (float cabinet = 10.2f; ; cabinet += 21.f)
                {
                    openings.push_back({cabinet-.16f,cabinet+.16f,0.f});
                    if (cabinet+22.86f >= length) break;
                }
            Spans(wall.length, openings, [&](float from, float to)
            {
                const int count = static_cast<int>(std::floor((to-from-.02f)/1.2f));
                const float start = from + ((to-from)-count*1.2f)*.5f;
                for (int i = 0; i < count; ++i)
                    output.rails.push_back({At(wall,start+.6f+1.2f*i,.9f,0.f),wall.normal});
            });
        }
        return output;
    }

    struct PlanarFace
    {
        std::array<AlarmPoint, 4> corners;
        AlarmPoint normal;
        float u, v;
    };

    // FrontRoomsFilmMesh.GetPlanarBox uses six hard faces and non-normalized UVs,
    // with a 10 mm dimension floor but the original authored centre maintained.
    inline std::array<PlanarFace, 6> PlanarBox(AlarmPoint size)
    {
        size.x = std::max(.01f,size.x);
        size.y = std::max(.01f,size.y);
        size.z = std::max(.01f,size.z);
        const float x = size.x*.5f, y = size.y*.5f, z = size.z*.5f;
        using P = AlarmPoint;
        return {{
            {{P{-x,-y,z},P{x,-y,z},P{x,y,z},P{-x,y,z}}, {0.f,0.f,1.f}, size.x,size.y},
            {{P{x,-y,-z},P{-x,-y,-z},P{-x,y,-z},P{x,y,-z}}, {0.f,0.f,-1.f}, size.x,size.y},
            {{P{-x,-y,-z},P{-x,-y,z},P{-x,y,z},P{-x,y,-z}}, {-1.f,0.f,0.f}, size.z,size.y},
            {{P{x,-y,z},P{x,-y,-z},P{x,y,-z},P{x,y,z}}, {1.f,0.f,0.f}, size.z,size.y},
            {{P{-x,y,z},P{x,y,z},P{x,y,-z},P{-x,y,-z}}, {0.f,1.f,0.f}, size.x,size.z},
            {{P{-x,-y,-z},P{x,-y,-z},P{x,-y,z},P{-x,-y,z}}, {0.f,-1.f,0.f}, size.x,size.z}
        }};
    }
}
