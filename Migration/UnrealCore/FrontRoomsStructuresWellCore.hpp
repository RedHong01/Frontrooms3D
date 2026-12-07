#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace frontrooms::migration::structures_well
{
    enum class Finish : std::uint8_t { PoolTile, PoolNosing, Concrete, StairBand, RunUpper, OfficeWall, Level0Paper };

    struct Point
    {
        float east, up, north;
    };

    struct Door
    {
        float from, to, bottom, top;
    };

    struct Wall
    {
        int axis;
        float at, from, to, bottom, top, thickness;
        Finish finish;
        std::span<const Door> openings;
    };

    struct Flight
    {
        Point foot;
        int northSign;
        float width;
        int risers;
        float rise, tread;
        Finish top, nosing;
    };

    struct Landing
    {
        float x0, z0, x1, z1, top;
        Finish finish;
    };

    struct Scissor
    {
        float east, fromNorth, toNorth, bottom, top, thickness;
        Finish finish;
    };

    struct Guard
    {
        float fromEast, toEast, north, bottom;
    };

    constexpr std::array<float,5> CoreLevels{0.f, 4.5f, 9.f, 12.9f, 16.8f};
    constexpr std::array<float,4> CoreWallTops{9.f, 12.9f, 16.8f, 19.7f + .16f};
    constexpr float CoreEast0 = 21.1f;
    constexpr float CoreEast1 = 23.9f;
    constexpr float CoreNorth0 = 9.1f;
    constexpr float CoreNorth1 = 17.9f;
    constexpr float CoreStartDepth = 2.8f;
    constexpr float CoreCourse = .15f;
    constexpr float CoreTread = .3f;
    constexpr float CoreSlabThickness = .2f;
    constexpr float CoreGuardHeight = 1.07f;

    template<class Emit>
    void EmitCore(Emit&& Out)
    {
        constexpr std::array<Finish,4> WallFinishes{Finish::PoolTile, Finish::RunUpper, Finish::OfficeWall, Finish::Level0Paper};
        constexpr std::array<float,4> BandFloors{0.f, 9.f, 12.9f, 16.8f};
        for (std::size_t b = 0; b < BandFloors.size(); ++b)
        {
            std::array<Door,5> Openings{};
            std::size_t Count = 0;
            for (float Level : CoreLevels)
                if (Level >= BandFloors[b] - 1e-3f && Level < CoreWallTops[b] - .5f)
                    Openings[Count++] = {9.6f, 11.4f, Level, Level + 2.2f};
            const auto Mat = WallFinishes[b];
            const float Bottom = BandFloors[b], Top = CoreWallTops[b];
            Out(Wall{0, 21.f, 8.9f, 18.1f, Bottom, Top, .2f, Mat, std::span(Openings.data(), Count)});
            Out(Wall{0, 24.f, 8.9f, 18.1f, Bottom, Top, .2f, Mat, {}});
            Out(Wall{1, 9.f, CoreEast0, CoreEast1, Bottom, Top, .2f, Mat, {}});
            Out(Wall{1, 18.f, CoreEast0, CoreEast1, Bottom, Top, .2f, Mat, {}});
        }

        const float Middle = (CoreEast0 + CoreEast1) * .5f;
        const float FlightWidth = (CoreEast1 - CoreEast0) * .5f - .05f;
        const float FootNorth = CoreNorth0 + CoreStartDepth;
        for (std::size_t k = 0; k + 1 < CoreLevels.size(); ++k)
        {
            const float Low = CoreLevels[k], High = CoreLevels[k + 1], Half = (High - Low) * .5f;
            const int Count = std::max(2, static_cast<int>(std::nearbyint(Half / CoreCourse)));
            const float Riser = Half / Count;
            const float FarNorth = FootNorth + (Count - 1) * CoreTread;
            const bool bPool = k < 2;
            const bool bTopStorey = k + 2 == CoreLevels.size();
            const auto Tread = bPool ? Finish::PoolTile : Finish::Concrete;
            const auto Nosing = bPool ? Finish::PoolNosing : Finish::StairBand;
            const auto Divider = bPool ? Finish::PoolTile : bTopStorey ? Finish::OfficeWall : Finish::RunUpper;

            Out(Flight{{(CoreEast0 + Middle) * .5f, Low, FootNorth}, 1, FlightWidth, Count, Riser, CoreTread, Tread, Nosing});
            Out(Landing{CoreEast0, FarNorth, CoreEast1, CoreNorth1, Low + Half, Tread});
            Out(Flight{{(Middle + CoreEast1) * .5f, Low + Half, FarNorth}, -1, FlightWidth, Count, Riser, CoreTread, Tread, Nosing});
            Out(Scissor{Middle, FootNorth, FarNorth, Low, bTopStorey ? High + CoreGuardHeight : High - CoreSlabThickness, .1f, Divider});
            Out(Landing{CoreEast0, CoreNorth0, CoreEast1, FootNorth, High, Tread});
            if (bTopStorey) Out(Guard{CoreEast0, Middle, FootNorth, High});
        }
    }
}
