#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace frontrooms::migration::phone_hint_layout
{
    inline constexpr std::size_t MaxRows = 3;
    inline constexpr float Band = 24.f, Pitch = 36.f, VerbGap = 12.f;
    inline constexpr float ChipHandheld = 11.f / 13.f;
    inline constexpr float BodyGap = 12.f, BodyGapTight = 4.f;
    inline constexpr float ScaleFloor = .9f, ScaleStep = .005f;

    struct Point { float x = 0.f, y = 0.f; };
    struct Rect
    {
        float left = 0.f, bottom = 0.f, right = 0.f, top = 0.f;
        float Width() const { return right - left; }
        float Height() const { return top - bottom; }
        float MidX() const { return (left + right) * .5f; }
        float MidY() const { return (bottom + top) * .5f; }

        bool Overlaps(Rect const& other) const
        {
            return right > other.left && left < other.right && top > other.bottom && bottom < other.top;
        }

        Rect Shift(float x, float y) const
        {
            return {left + x, bottom + y, right + x, top + y};
        }
    };

    struct View
    {
        // Design units with a bottom-left origin, and a physical-pixel density in pixels per design unit.
        Point size;
        Rect body, glass, safe;
        std::array<float, 4> corners{}; // BL, BR, TL, TR
        std::span<const Rect> cutouts{};
        float density = 1.f;
        bool handheld = false;
        bool tablet = false;
        bool slid = true;
    };

    struct Column
    {
        Rect flash;
        float limit;
        float foot;
        bool inner;
        bool large;
    };

    inline Column PlaceColumn(const View& view)
    {
        Rect flash;
        if (view.handheld)
        {
            const float width = std::min(410.f, view.safe.Width() - 32.f);
            const float x = std::clamp(view.size.x * .5f, view.safe.left, view.safe.right);
            flash = {x - width * .5f, view.safe.bottom + 8.f, x + width * .5f, view.safe.bottom + 60.f};
        }
        else
        {
            flash = {view.safe.Width() * .5f - 460.f, 72.f, view.safe.Width() * .5f + 460.f, 192.f};
        }

        const bool inner = view.handheld || view.slid;
        const bool large = view.handheld && view.tablet;
        const float margin = view.handheld ? 16.f : 72.f;
        float foot = large ? flash.top + 12.f : view.handheld
            ? std::max(view.glass.bottom, view.safe.bottom + 16.f) : std::max(view.glass.bottom, flash.top + 12.f);
        if (!view.handheld)
        {
            constexpr float columnTallest = 3.f * Pitch - (Pitch - Band);
            foot = std::max(flash.top + 12.f, std::min(foot, view.safe.MidY() - 95.f - 4.f - columnTallest));
        }
        return {flash, inner ? view.safe.left + margin : view.safe.right - margin, foot, inner, large};
    }

    struct Edge { float x, room; };

    inline Edge ColumnEdge(const View& view, const Column& column, float gap)
    {
        if (!column.inner)
            return {view.body.right + gap, column.limit - (view.body.right + gap)};
        const float body = view.body.left - gap;
        const float x = view.handheld && !column.large ? std::min(body, column.flash.left - gap) : body;
        return {x, x - column.limit};
    }

    inline Rect ColumnBox(const Column& column, float edge, float foot, float width, float height)
    {
        const float left = column.inner ? edge - width : edge;
        return {left, foot, left + width, foot + height};
    }

    inline float RoundEven(float value)
    {
        const float floor = std::floor(value);
        const float fraction = value - floor;
        const bool add = fraction > .5f || (fraction == .5f && std::fmod(floor, 2.f) != 0.f);
        return floor + (add ? 1.f : 0.f);
    }

    inline float Snap(float value, float pixelsPerUnit)
    {
        return RoundEven(value * pixelsPerUnit) / pixelsPerUnit;
    }

    inline Rect ClearHandheldBlock(const View& view, Rect box, float cornerGap = 6.f)
    {
        constexpr float cutoutGap = 12.f;
        const auto depth = [&](std::size_t corner, float radius, Rect rect)
        {
            const bool left = corner == 0 || corner == 2;
            const bool bottom = corner < 2;
            return Point{left ? radius - rect.left : rect.right - (view.size.x - radius),
                         bottom ? radius - rect.bottom : rect.top - (view.size.y - radius)};
        };
        const auto needsSpace = [](float room, Point pen)
        {
            return room > 0.f && pen.x > 0.f && pen.y > 0.f && pen.x * pen.x + pen.y * pen.y > room * room;
        };

        // Give way vertically to the diagonal first, then move sideways around any remaining corner arc.
        std::array<float, 2> vertical{}, horizontal{};
        for (std::size_t i = 0; i < view.corners.size(); ++i)
        {
            const float radius = view.corners[i], room = radius - cornerGap;
            const auto pen = depth(i, radius, box);
            if (!needsSpace(room, pen)) continue;
            const bool bottom = i < 2;
            const float edgeGap = bottom ? box.bottom : view.size.y - box.top;
            float move = std::max(0.f, radius - room / std::sqrt(2.f) - edgeGap);
            if (pen.x < room) move = std::min(move, pen.y - std::sqrt(room * room - pen.x * pen.x));
            auto& side = vertical[bottom ? 0 : 1];
            side = std::max(side, move);
        }
        box = box.Shift(0.f, vertical[0] - vertical[1]);
        for (std::size_t i = 0; i < view.corners.size(); ++i)
        {
            const float radius = view.corners[i], room = radius - cornerGap;
            const auto pen = depth(i, radius, box);
            if (!needsSpace(room, pen)) continue;
            const float need = pen.y >= room ? pen.x : pen.x - std::sqrt(room * room - pen.y * pen.y);
            auto& side = horizontal[i == 0 || i == 2 ? 0 : 1];
            side = std::max(side, need);
        }
        box = box.Shift(horizontal[0] - horizontal[1], 0.f);
        for (const Rect& cut : view.cutouts)
        {
            const Rect keep{cut.left - cutoutGap, cut.bottom - cutoutGap, cut.right + cutoutGap, cut.top + cutoutGap};
            if (keep.Overlaps(box))
                box = box.Shift(keep.MidX() >= box.MidX() ? keep.left - box.right : keep.right - box.left, 0.f);
        }
        return box;
    }

    struct Widths { float single = 0.f, wrapped = 0.f; };
    using Measurements = std::array<Widths, MaxRows>;

    struct Row
    {
        float x = 0.f, foot = 0.f, width = 0.f;
        bool wrapped = false;
    };

    struct Layout
    {
        std::array<Row, MaxRows> rows{};
        Rect bounds;
        float scale = 1.f, band = Band, pitch = Pitch, gap = BodyGap, edge = 0.f, available = 0.f;
        int step = 0;
    };

    template <class Measure>
    Layout Fit(const View& view, std::size_t count, Measure&& measure)
    {
        Layout result;
        count = std::min(count, MaxRows);
        if (count == 0) return result;
        const auto place = PlaceColumn(view);
        const float tolerance = .5f / view.density;
        const auto widestSingle = [count](const Measurements& widths)
        {
            float widest = 0.f;
            for (std::size_t i = 0; i < count; ++i) widest = std::max(widest, widths[i].single);
            return widest;
        };

        float widest = 0.f;
        for (int step = 0; step < 5; ++step)
        {
            result.step = step;
            result.gap = step == 0 ? BodyGap : BodyGapTight;
            const auto edge = ColumnEdge(view, place, result.gap);
            result.edge = edge.x;
            result.available = edge.room;
            result.scale = step == 2 || step == 4 ? ScaleFloor : 1.f;

            Measurements widths;
            if (step == 2)
            {
                const float fullWidth = widestSingle(measure(1.f));
                result.scale = std::clamp(std::floor(edge.room / std::max(1.f, fullWidth) / ScaleStep) * ScaleStep +
                    ScaleStep, ScaleFloor, 1.f);
                for (;;)
                {
                    widths = measure(result.scale);
                    if (widestSingle(widths) <= edge.room + tolerance || result.scale <= ScaleFloor + .0001f) break;
                    result.scale = std::max(ScaleFloor, result.scale - ScaleStep);
                }
            }
            else widths = measure(result.scale);

            widest = 0.f;
            for (std::size_t i = 0; i < count; ++i)
            {
                auto& row = result.rows[i];
                row.wrapped = step >= 3 && widths[i].single > edge.room + tolerance;
                row.width = row.wrapped ? widths[i].wrapped : widths[i].single;
                widest = std::max(widest, row.width);
            }
            if (widest <= edge.room + tolerance) break;
        }

        const float chipScale = (view.handheld ? ChipHandheld : 1.f) * result.scale;
        result.band = Band * chipScale;
        result.pitch = Pitch * chipScale;
        float height = result.band - result.pitch;
        for (std::size_t i = 0; i < count; ++i)
            height += result.pitch + (result.rows[i].wrapped ? result.band : 0.f);
        const Rect initial = ColumnBox(place, result.edge, place.foot, widest, height);
        result.bounds = view.handheld ? ClearHandheldBlock(view, initial) : initial;
        result.edge += result.bounds.left - initial.left;

        float foot = result.bounds.bottom;
        for (std::size_t i = count; i-- > 0;)
        {
            auto& row = result.rows[i];
            row.x = Snap(place.inner ? result.edge - row.width : result.edge, view.density);
            row.foot = Snap(foot, view.density);
            foot += result.pitch + (row.wrapped ? result.band : 0.f);
        }
        return result;
    }

    // The lowered phone's line ends at the edge that the phone went behind, on the middle height of the raised glass.
    inline constexpr float BackMargin = 24.f, BackMarginHandheld = 16.f;
    // The original runs three chevrons in behind the word, once. Their room is always kept, so the words stand where they do there.
    inline constexpr float ChevronGap = 12.f, ChevronSpan = 28.6f / 17.f;

    inline Layout PlaceBack(const View& view, float words, float wordSize)
    {
        Layout result;
        const float chipScale = view.handheld ? ChipHandheld : 1.f;
        result.band = Band * chipScale;
        result.pitch = Pitch * chipScale;
        result.edge = view.handheld ? view.safe.right - BackMarginHandheld : view.size.x - BackMargin;
        auto& row = result.rows[0];
        row.width = words + ChevronGap + ChevronSpan * wordSize;
        row.x = Snap(result.edge - row.width, view.density);
        row.foot = Snap(view.glass.MidY() - result.band * .5f, view.density);
        result.bounds = {row.x, row.foot, row.x + row.width, row.foot + result.band};
        return result;
    }
}
