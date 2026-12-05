#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace frontrooms::migration::air
{
    inline constexpr std::size_t DesktopLampSlots = 96;
    inline constexpr std::size_t DesktopVisibleCandidateCap = 256;
    inline constexpr std::size_t PortableLampSlots = 32;
    inline constexpr std::size_t LampsPerCameraCell = 16;
    inline constexpr std::uint64_t NoFixture = std::numeric_limits<std::uint64_t>::max();

    struct VisibleAirLamp
    {
        std::uint64_t Fixture = NoFixture;
        double SquaredDistance = 0.;
        std::size_t SourceIndex = 0;
    };

    // The caller supplies view-culled, authored fixtures in renderer order.
    // Range/camera clipping and dynamic intensity belong to the runtime's light inputs.
    class DesktopAirSlots
    {
    public:
        struct Resolved
        {
            std::size_t Slot;
            std::size_t SourceIndex;
        };

        DesktopAirSlots() { Fixtures.fill(NoFixture); }

        std::vector<Resolved> Assign(std::span<const VisibleAirLamp> Visible, std::size_t Capacity)
        {
            Capacity = std::min(Capacity, Fixtures.size());
            std::vector<VisibleAirLamp> Nearest;
            Nearest.reserve(std::min(Visible.size(), DesktopVisibleCandidateCap));
            for (const auto& Lamp : Visible.first(std::min(Visible.size(), DesktopVisibleCandidateCap)))
            {
                if (Lamp.Fixture == NoFixture || Lamp.SquaredDistance < 0.) continue;
                Nearest.push_back(Lamp);
            }
            if (Nearest.size() > Capacity)
            {
                std::stable_sort(Nearest.begin(), Nearest.end(), [](const auto& a, const auto& b)
                {
                    return a.SquaredDistance < b.SquaredDistance;
                });
                Nearest.resize(Capacity);
            }

            // Every fixture that still makes the budget keeps its previous row.
            for (std::size_t slot = 0; slot < Fixtures.size(); ++slot)
            {
                const auto Found = std::find_if(Nearest.begin(), Nearest.end(), [&](const auto& Light)
                {
                    return Light.Fixture == Fixtures[slot];
                });
                if (slot >= Capacity || Found == Nearest.end()) Fixtures[slot] = NoFixture;
            }

            // New arrivals use an immediately available row, even when the previous table was full.
            std::vector<Resolved> Bound;
            Bound.reserve(Nearest.size());
            for (const auto& Light : Nearest)
            {
                const auto end = Fixtures.begin() + static_cast<std::ptrdiff_t>(Capacity);
                auto at = std::find(Fixtures.begin(), end, Light.Fixture);
                if (at == end) at = std::find(Fixtures.begin(), end, NoFixture);
                if (at == end) continue;
                *at = Light.Fixture;
                Bound.push_back({static_cast<std::size_t>(at - Fixtures.begin()), Light.SourceIndex});
            }
            return Bound;
        }

        const std::array<std::uint64_t, DesktopLampSlots>& RowIds() const { return Fixtures; }

    private:
        std::array<std::uint64_t, DesktopLampSlots> Fixtures{};
    };
}