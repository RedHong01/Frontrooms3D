#pragma once

#include "FrontRoomsTouchGameplay.hpp"

#include <algorithm>
#include <string_view>

namespace frontrooms::migration::landingTranscript
{
    constexpr float GlowGate = .15f;
    constexpr float PanelShare = .36f;
    constexpr float ChipHit = 44.f;
    constexpr float ChipWidth = 48.f;
    constexpr float ChipHeight = 26.f;

    enum class LineKind { Body, Heading, Phosphor };

    inline bool ShowsPhosphor(float Lamp, bool InStartArea)
    {
        return (Lamp >= 0.f ? Lamp : InStartArea ? 1.f : 0.f) < GlowGate;
    }

    // The source B1 heading keys are ASCII. The caller localizes complete rows after stripping markup.
    template<class Char>
    std::basic_string_view<Char> TrimHeading(std::basic_string_view<Char> Value)
    {
        const auto Space = [](Char C) { return C == ' ' || C == '\t' || C == '\r' || C == '\n'; };
        while (!Value.empty() && Space(Value.front())) Value.remove_prefix(1);
        while (!Value.empty() && Space(Value.back())) Value.remove_suffix(1);
        return Value;
    }

    template<class Char>
    bool SameHeading(std::basic_string_view<Char> A, std::basic_string_view<Char> B)
    {
        A = TrimHeading(A);
        B = TrimHeading(B);
        const auto Fold = [](Char C) { return C >= 'a' && C <= 'z' ? C - 'a' + 'A' : C; };
        return std::equal(A.begin(), A.end(), B.begin(), B.end(),
            [&](Char L, Char R) { return Fold(L) == Fold(R); });
    }

    template<class Char, class Range, class Output>
    void VisitLines(const Range& Lines, bool Phosphor, Output Emit)
    {
        std::basic_string_view<Char> PreviousHeading;
        for (std::basic_string_view<Char> Raw : Lines)
        {
            if (Raw.empty()) continue;
            const bool Head = Raw.front() == 2;
            const bool Glow = Raw.front() == 1;
            if (Glow && !Phosphor) continue;
            const auto Text = Head || Glow ? Raw.substr(1) : Raw;
            if (!Head && !Glow && !PreviousHeading.empty() && SameHeading(PreviousHeading, Text))
            {
                PreviousHeading = {};
                continue;
            }
            PreviousHeading = Head ? Text : std::basic_string_view<Char>{};
            Emit(Head ? LineKind::Heading : Glow ? LineKind::Phosphor : LineKind::Body, Text);
        }
    }

    using touchGameplay::DisplayShape;
    using touchGameplay::Layout;
    using touchGameplay::Point;
    using touchGameplay::Rect;

    // Unity places the TEXT block down first from rounded corners, then pushes it sideways.
    inline Point ClearChip(const DisplayShape& Display, Point Centre)
    {
        constexpr float CornerGap = 16.f, CutoutGap = 12.f;
        Rect Chip{Centre.x - ChipWidth * .5f, Centre.y - ChipHeight * .5f,
            Centre.x + ChipWidth * .5f, Centre.y + ChipHeight * .5f};
        const auto PushY = [&](float Delta) { Chip.bottom += Delta; Chip.top += Delta; };
        const auto PushX = [&](float Delta) { Chip.left += Delta; Chip.right += Delta; };

        const auto Overlap = [&](std::size_t Index)
        {
            const float Round = Display.corners[Index];
            const bool Left = Index == 0 || Index == 2, Bottom = Index < 2;
            return Point{Left ? Round - Chip.left : Chip.right - (Display.frame.x - Round),
                Bottom ? Round - Chip.bottom : Chip.top - (Display.frame.y - Round)};
        };
        float Up = 0.f, Down = 0.f;
        for (std::size_t Index = 0; Index < Display.corners.size(); ++Index)
        {
            const float Round = Display.corners[Index], Room = Round - CornerGap;
            const auto Near = Overlap(Index);
            if (Room <= 0.f || Near.x <= 0.f || Near.y <= 0.f || touchGameplay::LengthSquared(Near) <= Room*Room)
                continue;
            const bool Bottom = Index < 2;
            const float Edge = Bottom ? Chip.bottom : Display.frame.y - Chip.top;
            float Move = std::max(0.f, Round - Room / std::sqrt(2.f) - Edge);
            if (Near.x < Room) Move = std::min(Move, Near.y - std::sqrt(Room*Room - Near.x*Near.x));
            auto& Offset = Bottom ? Up : Down;
            Offset = std::max(Offset, Move);
        }
        PushY(Up - Down);
        float Right = 0.f, Left = 0.f;
        for (std::size_t Index = 0; Index < Display.corners.size(); ++Index)
        {
            const float Room = Display.corners[Index] - CornerGap;
            const auto Near = Overlap(Index);
            if (Room <= 0.f || Near.x <= 0.f || Near.y <= 0.f || touchGameplay::LengthSquared(Near) <= Room*Room)
                continue;
            const float Move = Near.y >= Room ? Near.x : Near.x - std::sqrt(Room*Room - Near.y*Near.y);
            auto& Offset = Index == 0 || Index == 2 ? Right : Left;
            Offset = std::max(Offset, Move);
        }
        PushX(Right - Left);
        for (const auto& Cut : Display.cutouts)
        {
            const Rect Keep{Cut.left-CutoutGap,Cut.bottom-CutoutGap,Cut.right+CutoutGap,Cut.top+CutoutGap};
            if (Keep.left >= Chip.right || Keep.right <= Chip.left || Keep.bottom >= Chip.top || Keep.top <= Chip.bottom)
                continue;
            PushX(Keep.left + Keep.right >= Chip.left + Chip.right ? Keep.left - Chip.right : Keep.right - Chip.left);
        }
        return {(Chip.left + Chip.right) * .5f, (Chip.bottom + Chip.top) * .5f};
    }

    struct ViewLayout
    {
        Point Chip;
        Rect Panel;
    };

    inline ViewLayout Arrange(const DisplayShape& Bleed, const Layout& Touch)
    {
        const auto& Area = Bleed.safe;
        const Point Chip = ClearChip(Bleed, {Area.right - 34.f, Area.top - 28.f});
        return {Chip, {Area.left + (Area.right - Area.left) * (1.f - PanelShare),
            Touch.InspectBackCentre().y + Touch.UseHitRadius() + 13.f, Area.right,
            std::min(Area.top - 64.f, Chip.y - ChipHeight * .5f - 12.f)}};
    }
}
