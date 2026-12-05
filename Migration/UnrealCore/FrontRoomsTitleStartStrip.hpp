#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace frontrooms::title_start_strip
{
    using migration::CellRect;
    using migration::EdgeKind;
    using migration::GridCoord;

    // The source keeps the area while any built chunk touches its one-cell ring.
    inline bool TouchesChunk(CellRect area, GridCoord loadedChunk)
    {
        if (area.w <= 0 || area.h <= 0) return false;
        constexpr std::int64_t size = migration::MapConstants::ChunkCells;
        const std::int64_t x = static_cast<std::int64_t>(loadedChunk.x) * size;
        const std::int64_t y = static_cast<std::int64_t>(loadedChunk.y) * size;
        return x <= static_cast<std::int64_t>(area.x) + area.w && static_cast<std::int64_t>(area.x) - 1 < x + size &&
            y <= static_cast<std::int64_t>(area.y) + area.h && static_cast<std::int64_t>(area.y) - 1 < y + size;
    }

    struct EdgeResult
    {
        EdgeKind kind;
        std::optional<GridCoord> outside;
    };

    // Pass an empty area after release. The real stream facade owns the north boundary while borrowed.
    inline EdgeResult Edge(CellRect area, GridCoord a, GridCoord b, EdgeKind raw)
    {
        if (b.x < a.x || b.y < a.y) std::swap(a, b);
        const bool inA = area.Contains(a.x, a.y);
        const bool inB = area.Contains(b.x, b.y);
        if (!inA && !inB) return {raw, {}};
        if (inA && (inB || b.y > a.y)) return {EdgeKind::Open, {}};
        return {EdgeKind::Wall, inA ? b : a};
    }

    enum class Event { None, FadeStarted, FadeFinished, ReturnArea };

    class Retirement
    {
    public:
        static constexpr float FadeSeconds = 1.2f;

        float LampGain() const { return fade < 0.f ? 1.f : 1.f - fade; }
        bool IsBorrowed() const { return borrowed; }

        // DisposeOne returns true if it released anything this frame. It must keep
        // the terminal room. AreaBuilt is queried only when that work is exhausted.
        template <typename DisposeOne, typename AreaBuilt>
        Event Tick(bool terminalDoorShut, float seconds, DisposeOne&& disposeOne, AreaBuilt&& areaBuilt)
        {
            if (!borrowed || !std::isfinite(seconds) || seconds < 0.f) return Event::None;
            if (fade < 0.f)
            {
                if (!terminalDoorShut) return Event::None;
                fade = 0.f;
                return Event::FadeStarted;
            }
            if (fade < 1.f)
            {
                fade = std::min(1.f, fade + seconds / FadeSeconds);
                return fade == 1.f ? Event::FadeFinished : Event::None;
            }
            if (disposeOne() || areaBuilt()) return Event::None;
            borrowed = false;
            return Event::ReturnArea;
        }

    private:
        float fade = -1.f;
        bool borrowed = true;
    };
}
