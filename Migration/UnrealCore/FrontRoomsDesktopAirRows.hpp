#pragma once

#include "FrontRoomsDesktopAirSlots.hpp"

#include <algorithm>
#include <optional>

namespace frontrooms::migration::air
{
    inline constexpr std::size_t AirWallRowBins = 512;
    inline constexpr std::size_t AirWallRowChannels = 4;
    inline constexpr std::size_t AirWallRowWords = AirWallRowBins * AirWallRowChannels;
    inline constexpr std::size_t NativeRowsPerBake = 32;

    template<typename RowType>
    struct DesktopAirWallRow
    {
        std::size_t Slot;
        RowType Row;
    };

    template<typename RowType, typename BakeRows>
    std::optional<std::vector<std::uint16_t>> BakeDesktopAirWalls(
        std::span<const DesktopAirWallRow<RowType>> Bindings, BakeRows Bake)
    {
        // All rows are scattered into a new texture. Render publication must pair this buffer with
        // the same fixture-to-slot assignment and must wait until the complete bake is available.
        std::vector<std::uint16_t> complete(DesktopLampSlots * AirWallRowWords);
        std::vector<std::uint16_t> batch(NativeRowsPerBake * AirWallRowWords);
        std::array<RowType, NativeRowsPerBake> args{};
        std::array<bool, DesktopLampSlots> filled{};
        for (std::size_t start = 0; start < Bindings.size(); start += NativeRowsPerBake)
        {
            const auto count = std::min(NativeRowsPerBake, Bindings.size() - start);
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto slot = Bindings[start + i].Slot;
                if (slot >= DesktopLampSlots || filled[slot]) return {};
                filled[slot] = true;
                args[i] = Bindings[start + i].Row;
            }
            auto wordSpan = std::span(batch).first(count * AirWallRowWords);
            if (!Bake(std::span<const RowType>(args).first(count), wordSpan)) return {};
            for (std::size_t i = 0; i < count; ++i)
                std::copy_n(batch.data() + i * AirWallRowWords, AirWallRowWords,
                    complete.data() + Bindings[start + i].Slot * AirWallRowWords);
        }
        return complete;
    }
}