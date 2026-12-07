#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace frontrooms::migration::handheld_settings
{
    inline constexpr float SheetTop = 10.f, Side = 24.f, ListTop = 52.f, Footer = 44.f;
    inline constexpr float ListClipGutter = 16.f;
    inline constexpr float RowHeight = 44.f, OpenRowHeight = 88.f, LanguageHeight = 64.f;
    inline constexpr float LargeLanguageHeight = 70.f, SectionHeight = 30.f;
    inline constexpr float TabSize = 17.f, TabHeight = 22.f, TabMidY = 27.f, TabRuleHeight = 2.f;
    inline constexpr float ButtonHeight = 40.f, ButtonY = 8.f, ButtonGap = 12.f;

    // All geometry here uses top-left-origin handheld points.
    struct Rect { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };

    struct Display
    {
        float width = 0.f, height = 0.f, safeTop = 0.f, safeBottom = 0.f;
        std::array<float, 4> corners{}; // Lower left, lower right, upper left, upper right.
        std::span<const Rect> cutouts{};
    };

    struct Layout
    {
        Rect sheet, heading, endRun, resume, list, preview, prompt;
        std::array<Rect, 4> tabs;
        float listBottomPadding = 0.f;
        bool showsHeading = true;
    };

    inline Rect ClearHeader(const Display& display, Rect rect)
    {
        constexpr float CornerGap = 16.f, CutoutGap = 12.f;
        float fromLeft = 0.f, fromRight = 0.f;
        for (std::size_t i = 0; i < display.corners.size(); ++i)
        {
            const float radius = display.corners[i];
            if (radius <= CornerGap) continue;
            const bool left = i % 2 == 0;
            const float dx = left ? radius - rect.x : rect.x + rect.w - (display.width - radius);
            const float dy = i < 2 ? rect.y + rect.h - (display.height - radius) : radius - rect.y;
            const float room = radius - CornerGap;
            if (dx <= 0.f || dy <= 0.f || dx * dx + dy * dy <= room * room) continue;
            const float need = dy >= room ? dx : dx - std::sqrt(std::max(0.f, room * room - dy * dy));
            if (left) fromLeft = std::max(fromLeft, need);
            else fromRight = std::max(fromRight, need);
        }
        rect.x += fromLeft - fromRight;
        for (const auto& cut : display.cutouts)
        {
            const float left = cut.x - CutoutGap, top = cut.y - CutoutGap;
            const float right = cut.x + cut.w + CutoutGap, bottom = cut.y + cut.h + CutoutGap;
            if (left >= rect.x + rect.w || right <= rect.x || top >= rect.y + rect.h || bottom <= rect.y) continue;
            rect.x = cut.x + cut.w * .5f >= rect.x + rect.w * .5f ? left - rect.w : right;
        }
        return rect;
    }

    inline Layout Arrange(const Display& display, float settingLabel, const std::array<float, 4>& tabWidths,
        float endWidth, float resumeWidth, bool externalInput, bool hasPicture)
    {
        Layout view;
        const bool large = std::min(display.width, display.height) >= 600.f;
        const auto width = std::min(large ? 1100.f : 742.f, std::max(1.f, display.width - 16.f));
        const auto height = std::max(1.f, display.height - display.safeTop - SheetTop);
        const auto left = (display.width - width) * .5f;
        const auto top = display.height - height;
        view.sheet = {left, top, width, height};
        view.resume = ClearHeader(display, {left + width - Side - resumeWidth, top + ButtonY, resumeWidth, ButtonHeight});
        view.endRun = ClearHeader(display, {view.resume.x - ButtonGap - endWidth, view.resume.y, endWidth, ButtonHeight});
        view.endRun.x = std::min(view.endRun.x, view.resume.x - ButtonGap - endWidth);
        for (const auto& cut : display.cutouts)
        {
            const float leftKeep = cut.x - 12.f;
            if (view.endRun.x + view.endRun.w > leftKeep && view.endRun.x < cut.x + cut.w + 12.f &&
                view.endRun.y + view.endRun.h > cut.y - 12.f && view.endRun.y < cut.y + cut.h + 12.f)
                view.endRun.x = leftKeep - endWidth;
        }

        float tabsWidth = 0.f;
        for (const float tab : tabWidths) tabsWidth += tab;
        const float originalX = left + Side;
        const float room = view.endRun.x - ButtonGap - originalX;
        float gap = std::clamp((room - settingLabel - 28.f - tabsWidth) / 3.f, 10.f, 18.f);
        view.showsHeading = settingLabel + 28.f + tabsWidth + gap * 3.f <= room;
        if (!view.showsHeading) gap = std::clamp((room - tabsWidth) / 3.f, 6.f, 18.f);
        const float lead = view.showsHeading ? settingLabel + 28.f : 0.f;
        const Rect strip = ClearHeader(display, {originalX, top + TabMidY - TabHeight * .5f,
            lead + tabsWidth + gap * 3.f, TabHeight});
        view.heading = {strip.x, strip.y, settingLabel + 4.f, strip.h};
        float x = strip.x + lead;
        for (std::size_t i = 0; i < tabWidths.size(); ++i)
        {
            view.tabs[i] = {x, strip.y, tabWidths[i], TabHeight};
            x += tabWidths[i] + gap;
        }

        const float reserved = externalInput ? display.safeBottom + Footer : 0.f;
        const float preview = large && width >= 700.f && hasPicture
            ? std::max(std::round((742.f - 68.f) * .38f), width - 68.f - 694.f) : 0.f;
        const float listWidth = std::max(1.f, width - Side * 2.f - (preview > 0.f ? preview + 20.f : 0.f));
        view.list = {left + Side, top + ListTop, listWidth, std::max(1.f, height - ListTop - reserved)};
        view.preview = {view.list.x + listWidth + 20.f, view.list.y, preview, view.list.h};
        view.prompt = {left + Side, display.height - display.safeBottom - Footer, width - Side * 2.f, Footer};
        view.listBottomPadding = externalInput ? 8.f : display.safeBottom + 8.f;
        return view;
    }
}
