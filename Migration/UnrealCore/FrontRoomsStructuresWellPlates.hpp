#pragma once

#include <array>
#include <cstdint>

namespace frontrooms::migration::structures_well
{
    constexpr int Width = 8;
    constexpr int Depth = 7;
    constexpr float CellSize = 3.f;
    constexpr float TrofferOffset = .3f;
    constexpr float LidThickness = .16f;

    enum class Kind : std::uint8_t { Outside, Floor, Void, Held };
    enum class Level : std::uint8_t { Service = 1, Office = 2, Level0 = 3 };
    enum class Surface : std::uint8_t { Floor, Lid, Lamp };

    struct Cell
    {
        Kind kind = Kind::Outside;
        float floor = 0.f;
        float ceiling = 0.f;
        int room = 0;
        bool noLid = false;
    };

    struct Plate
    {
        float elevation;
        float floorThickness;
        bool troffers;
        std::array<Cell, Width * Depth> cells{};

        constexpr Cell& At(int i, int j) { return cells[i + j * Width]; }
        constexpr const Cell& At(int i, int j) const { return cells[i + j * Width]; }

        constexpr void Fill(int i0, int j0, int i1, int j1, Kind kind, float floor, float ceiling, int room)
        {
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i)
                    At(i,j) = {kind, floor, ceiling, room, false};
        }
    };

    constexpr Plate ServicePlate()
    {
        Plate p{9.f, .14f, false};
        p.Fill(5, 3, 6, 5, Kind::Floor, 0.f, 2.9f, 1);
        p.Fill(0, 6, 7, 6, Kind::Floor, 0.f, 2.9f, 1);
        p.Fill(1, 2, 1, 5, Kind::Floor, 0.f, 2.9f, 2);
        p.Fill(2, 2, 4, 2, Kind::Floor, 0.f, 2.9f, 3);
        p.Fill(2, 3, 4, 5, Kind::Void, 0.f, 0.f, -1);
        return p;
    }

    constexpr Plate OfficePlate()
    {
        Plate p{12.9f, .05f, true};
        p.Fill(1, 3, 1, 6, Kind::Floor, 0.f, 2.9f, 1);
        p.Fill(2, 6, 4, 6, Kind::Floor, 0.f, 2.9f, 1);
        p.Fill(3, 6, 3, 6, Kind::Floor, -.3f, 2.9f, 1);
        p.Fill(5, 1, 6, 6, Kind::Floor, 0.f, 2.9f, 2);
        p.Fill(2, 1, 4, 2, Kind::Floor, 0.f, 2.9f, 3);
        p.Fill(2, 3, 4, 5, Kind::Void, 0.f, 0.f, -1);
        p.At(4, 2).noLid = true;
        p.At(5, 4).noLid = true;
        p.At(5, 5).noLid = true;
        return p;
    }

    constexpr Plate Level0Plate()
    {
        Plate p{16.8f, .05f, true};
        p.Fill(2, 3, 4, 5, Kind::Void, 0.f, 0.f, -1);
        p.Fill(4, 2, 4, 2, Kind::Void, 0.f, 0.f, -1);
        constexpr std::array<std::array<int, 2>, 8> Gallery{{
            {2,2}, {3,2}, {3,1}, {4,1}, {5,1}, {5,2}, {5,3}, {6,3}
        }};
        for (const auto& Cell : Gallery)
            p.Fill(Cell[0], Cell[1], Cell[0], Cell[1], Kind::Floor, 0.f, 2.9f, 1);
        p.Fill(5, 4, 5, 5, Kind::Held, 0.f, 2.9f, 1);
        p.Fill(0, 3, 1, 4, Kind::Floor, 0.f, 2.9f, 2);
        p.Fill(0, 5, 1, 5, Kind::Floor, 0.f, 2.9f, 3);
        p.Fill(0, 6, 1, 6, Kind::Floor, 0.f, 2.9f, 4);
        p.Fill(2, 6, 4, 6, Kind::Floor, 0.f, 2.9f, 5);
        p.Fill(5, 6, 7, 6, Kind::Floor, 0.f, 2.9f, 6);
        p.Fill(0, 0, 1, 2, Kind::Floor, 0.f, 2.9f, 7);
        p.Fill(2, 0, 2, 1, Kind::Floor, 0.f, 2.9f, 8);
        p.Fill(3, 0, 5, 0, Kind::Floor, 0.f, 2.9f, 9);
        p.Fill(6, 0, 7, 2, Kind::Floor, 0.f, 2.9f, 10);
        p.Fill(6, 4, 6, 5, Kind::Floor, 0.f, 2.9f, 11);
        return p;
    }

    struct Storey
    {
        Level level;
        Plate plate;
    };

    inline constexpr std::array<Storey,3> Storeys{{
        {Level::Service, ServicePlate()}, {Level::Office, OfficePlate()}, {Level::Level0, Level0Plate()}
    }};

    struct Element
    {
        Surface surface;
        float minEast, low, minNorth, maxEast, high, maxNorth;
    };

    template<class Emit>
    void EmitPlate(const Plate& P, Emit&& Output)
    {
        for (int j = 0; j < Depth; ++j)
        {
            for (int i = 0; i < Width; ++i)
            {
                const Cell& Cell = P.At(i, j);
                if (Cell.kind != Kind::Floor) continue;
                const float East = i * CellSize, North = j * CellSize;
                const float Floor = P.elevation + Cell.floor;
                Output(Element{Surface::Floor, East, Floor - P.floorThickness, North, East + CellSize, Floor, North + CellSize});
                if (Cell.noLid || Cell.ceiling <= Cell.floor + .5f) continue;
                const float Ceiling = P.elevation + Cell.ceiling;
                Output(Element{Surface::Lid, East, Ceiling, North, East + CellSize, Ceiling + LidThickness, North + CellSize});
                if (P.troffers)
                {
                    const float LampEast = East + CellSize * .5f;
                    const float LampNorth = North + CellSize * .5f + TrofferOffset;
                    Output(Element{Surface::Lamp, LampEast, Ceiling, LampNorth, LampEast, Ceiling, LampNorth});
                }
            }
        }
    }
}
