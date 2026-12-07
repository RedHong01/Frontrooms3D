#pragma once

#include "FrontRoomsCampaignRunStats.hpp"
#include "FrontRoomsTitlePrompt.hpp"
#include "FrontRoomsTouchHud.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

namespace frontrooms::migration::caughtHandheld
{
    using titlePrompt::View;
    using touchHud::Point;
    using campaign_stats::Summary;

    inline constexpr std::string_view Title = "CAUGHT", Subtitle = "OCCUPANT ACCOUNTED FOR",
        Retry = "TRY AGAIN", SecondsFormat = "{0} s", LocationFormat = "Caught in {0}.";
    inline constexpr std::array<std::string_view, 4> StatLabels{
        "SURVIVED", "ZONES CROSSED", "KEYS TAKEN", "DOORS IT BROKE"};
    inline constexpr float RetryDelay = .6f, LeftOfChipGap = 10.f, KeycapScale = 11.f / 13.f;
    inline constexpr float TitlePoints = 48.f, SubtitlePoints = 17.f, StatPoints = 26.f, StatLabelPoints = 17.f,
        LocationPoints = 20.f, RetryPoints = 17.f, MinTitlePoints = 36.f, MinLabelPoints = 14.f;
    inline constexpr touchHud::Color WashPaper{.93f, .92f, .88f, 1.f};
    inline constexpr float RuleAlpha = .2f;

    struct Box
    {
        Point centre, size;

        bool Contains(Point at) const
        {
            return std::abs(at.x - centre.x) <= size.x * .5f && std::abs(at.y - centre.y) <= size.y * .5f;
        }
    };

    struct Cutout { float left, top, right, bottom; };

    struct Shape
    {
        // Display corners in the same order as FrontRoomsTouchDisplay: BL, BR, TL, TR.
        std::array<float, 4> cornerRadii{};
        std::span<const Cutout> cutouts{};
    };

    struct Card
    {
        bool compact;
        Box title, subtitle;
        std::array<Box, 4> numbers, labels;
        Box rule, location, retry, retryBegin, retryKeep;
        Point retryGlyphRight;
    };

    // Positions and cutouts are top-left-origin points. The engine converts its native bottom-up
    // cutout bounds once when constructing Shape.
    inline Box ClearRetry(Box chip, const View& view, const Shape& shape)
    {
        const Point half{chip.size.x * .5f, chip.size.y * .5f};
        float fromLeft = 0.f, fromRight = 0.f;
        for (std::size_t i = 0; i < shape.cornerRadii.size(); ++i)
        {
            constexpr float cornerGap = 6.f;
            const float radius = shape.cornerRadii[i];
            if (radius <= cornerGap) continue;
            const bool left = i % 2 == 0, bottom = i < 2;
            const float dx = left ? radius - (chip.centre.x - half.x) : chip.centre.x + half.x - (view.width - radius);
            const float dy = bottom ? radius - (view.height - chip.centre.y - half.y) : radius - (chip.centre.y - half.y);
            const float room = radius - cornerGap;
            if (dx <= 0.f || dy <= 0.f || dx * dx + dy * dy <= room * room) continue;
            const float needed = dy >= room ? dx : dx - std::sqrt(room * room - dy * dy);
            auto& shift = left ? fromLeft : fromRight;
            shift = std::max(shift, needed);
        }
        chip.centre.x += fromLeft - fromRight;
        for (const auto& cut : shape.cutouts)
        {
            constexpr float gap = 12.f;
            const float left = cut.left - gap, top = cut.top - gap, right = cut.right + gap, bottom = cut.bottom + gap;
            const float chipLeft = chip.centre.x - half.x, chipRight = chip.centre.x + half.x;
            if (chipLeft >= right || chipRight <= left || chip.centre.y - half.y >= bottom || chip.centre.y + half.y <= top)
                continue;
            chip.centre.x += (left + right) * .5f >= chip.centre.x ? left - chipRight : right - chipLeft;
        }
        return chip;
    }

    // translatedRetryWidth is the measured word in its own language's label face.
    // English always retains the authored width, regardless of the measurement.
    inline Card Place(const View& view, const Shape& shape = {}, float translatedRetryWidth = 0.f, bool english = true)
    {
        const float menuWidth = titlePrompt::MenuWidth(view);
        const bool compact = menuWidth < 700.f;
        const float safeHeight = view.height - view.top - view.bottom;
        const float scale = std::clamp((safeHeight - 24.f) / (compact ? 384.f : 344.f), .01f, 1.f);
        const float minimum = view.top + 171.f * scale;
        const float maximum = view.height - view.bottom - 173.f * scale;
        const float centre = minimum <= maximum ? std::clamp(view.height * .5f, minimum, maximum) : (minimum + maximum) * .5f;
        const auto Master = [&](float x, float y, float width, float height)
        {
            return Box{{view.width * .5f + x - 437.f, centre + (y - 201.f) * scale}, {width, height}};
        };

        Card card{};
        card.compact = compact;
        card.title = Master(437.f, 64.f, std::min(600.f, menuWidth), 48.f);
        card.subtitle = Master(437.f, 97.f, std::min(600.f, menuWidth), 22.f);
        const std::size_t columns = compact ? 2 : 4;
        const float columnWidth = menuWidth / float(columns);
        for (std::size_t i = 0; i < StatLabels.size(); ++i)
        {
            const float x = 437.f - menuWidth * .5f + columnWidth * (float(i % columns) + .5f);
            const float rowOffset = float(i / columns) * 60.f;
            card.numbers[i] = Master(x, 135.f + rowOffset, columnWidth - 8.f, 30.f);
            card.labels[i] = Master(x, 164.f + rowOffset, columnWidth - 8.f, 20.f);
        }
        card.rule = Master(437.f, compact ? 256.f : 196.f, std::min(718.f, menuWidth - 16.f), 1.f);
        card.location = Master(437.f, compact ? 288.f : 235.f, std::min(700.f, menuWidth - 16.f), compact ? 48.f : 24.f);
        const float chipWidth = english ? 91.f : std::max(91.f, translatedRetryWidth + 26.f);
        card.retry = ClearRetry(Master(437.f, compact ? 338.f : 300.f, chipWidth, 40.f), view, shape);
        card.retryBegin = {card.retry.centre, {chipWidth + 12.f, 44.f}};
        card.retryKeep = {card.retry.centre, {chipWidth + 30.f, 70.f}};
        card.retryGlyphRight = {card.retry.centre.x - chipWidth * .5f - LeftOfChipGap, card.retry.centre.y};
        return card;
    }

    struct Item
    {
        float alpha, offsetX;
    };

    inline float Duration(float seconds, bool reduced) { return reduced ? std::min(seconds, .12f) * .9f : seconds; }
    inline float OutCubic(float value) { return touchHud::Curve(touchHud::Ease::CubicOut, value); }
    inline float PaintAlpha(float seen) { return std::pow(touchHud::Unit(seen), 2.2f); }
    inline constexpr float GlassDuration = .32f;
    inline float WashIn(float elapsed, float initialWash)
    {
        return touchHud::Mix(initialWash, 1.f, OutCubic(elapsed / GlassDuration));
    }

    class CurtainLift
    {
    public:
        explicit CurtainLift(double now = 0.) : lastAt(now) {}

        void Advance(double now, bool crossedWorld)
        {
            // A synchronous OpenLevel can span more than the lift. Resume from the last
            // visible progress when the retry map reaches the same viewport.
            if (!crossedWorld) age += static_cast<float>(std::max(0., now - lastAt));
            lastAt = now;
        }

        float Alpha(float from) const { return from * std::pow(1.f - touchHud::Unit(age / GlassDuration), 2.5f); }
        bool IsFinished() const { return age >= GlassDuration; }

    private:
        double lastAt;
        float age = 0.f;
    };

    inline Item Deal(float elapsed, bool reduced, float menuWidth)
    {
        if (reduced)
            return {PaintAlpha(OutCubic((elapsed - .02f) / .10f)), 0.f};
        const float remaining = 1.f - touchHud::Unit(elapsed / .14f);
        const float square = remaining * remaining;
        return {OutCubic(elapsed / .10f), menuWidth * (24.f / 1026.f) * square * square};
    }

    inline Item RetryCard(float age, bool reduced, float menuWidth)
    {
        // The authored retry beat is later than any slot in the primary wave.
        return Deal(age - RetryDelay, reduced, menuWidth);
    }

    inline bool RetryReady(float age) { return age >= RetryDelay; }
    inline bool BeginRetryTouch(const Card& card, Point at, float age)
    {
        return RetryReady(age) && card.retryBegin.Contains(at);
    }

    struct Motion
    {
        Item title, subtitle, rule, location, retry;
        std::array<Item, 4> number, label;
        std::array<int, 4> value;
        float wash;
    };

    // Unity A87, FrontRoomsTouchControlsView (37b356f8): one glass and frame clock,
    // four stat/label cards and one rule/location card. Stats count on the unshifted catch clock.
    inline Motion Sample(float age, float entryLead, bool reduced, Summary stats, float initialWash, float menuWidth)
    {
        Motion out{};
        constexpr float dealStep = .014f;
        const float elapsed = age + entryLead;
        const float frameSeen = reduced ? OutCubic((elapsed - .02f) / .10f) : OutCubic((elapsed - .03f) / .09f);
        out.title = out.subtitle = {PaintAlpha(frameSeen), 0.f};
        const auto CardAt = [&](std::size_t slot)
        {
            return Deal(elapsed - (reduced ? 0.f : .04f + static_cast<float>(slot) * dealStep), reduced, menuWidth);
        };

        out.rule = out.location = CardAt(out.number.size());
        out.retry = RetryCard(age, reduced, menuWidth);
        out.wash = WashIn(elapsed, initialWash);
        const std::array targets{stats.Seconds, stats.ZonesVisited, stats.KeysTaken, stats.DoorsBroken};
        const float count = reduced ? 1.f : OutCubic((age - .2f) / .6f);
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            out.number[i] = out.label[i] = CardAt(i);
            out.value[i] = static_cast<int>(std::nearbyint(float(targets[i]) * count));
        }
        return out;
    }

    class RetryPress
    {
    public:
        float Step(float now, bool pressed, bool reduced)
        {
            scale.Retarget(now, pressed ? .94f : 1.f, Duration(pressed ? .07f : .16f, reduced),
                pressed ? touchHud::Ease::CubicOut : touchHud::Ease::BackSoft);
            return scale.At(now);
        }
    private:
        touchHud::Tween scale{1.f};
    };

    enum class Backdrop { FrozenCamera, NoCamera, WarmPass };
    inline float FrostVeilAlpha(Backdrop mode)
    {
        return mode == Backdrop::FrozenCamera ? .30f : mode == Backdrop::WarmPass ? 1.f : .98f;
    }

    enum class Device { Touch, Keyboard, Xbox, PlayStation, Nintendo };
    enum class ConfirmGlyph { None, Enter, XboxA, PlayStationCross, NintendoA };
    enum class ConfirmControl { Tap, KeyboardConfirm, PadSouth, PadEast };

    struct RetryInput
    {
        ConfirmGlyph glyph;
        ConfirmControl control;
        float glyphAlpha;
        bool ready;
    };

    inline RetryInput RetryFor(Device device, float age)
    {
        const bool ready = RetryReady(age);
        const float dim = ready ? 1.f : .4f;
        switch (device)
        {
        case Device::Touch: return {ConfirmGlyph::None, ConfirmControl::Tap, 0.f, ready};
        case Device::Keyboard: return {ConfirmGlyph::Enter, ConfirmControl::KeyboardConfirm, dim, ready};
        case Device::Xbox: return {ConfirmGlyph::XboxA, ConfirmControl::PadSouth, dim, ready};
        case Device::PlayStation: return {ConfirmGlyph::PlayStationCross, ConfirmControl::PadSouth, dim, ready};
        case Device::Nintendo: return {ConfirmGlyph::NintendoA, ConfirmControl::PadEast, dim, ready};
        }
        return {ConfirmGlyph::None, ConfirmControl::Tap, 0.f, ready};
    }

    // UI-facing tokens for the project's existing language table. The call site snapshots the
    // authoritative floor and map identity on catch and uses these with FrontRoomsPhoneText.
    inline constexpr std::string_view FrontRooms = "FRONT ROOMS", Office = "LEVEL 4 / OFFICE",
        LowRooms = "{0} / LOW ROOMS", TallHalls = "{0} / TALL HALLS", Maze = "{0} / THE MAZE";

    inline std::string_view ZoneFormat(bool frontRooms, ZoneTheme theme, ZoneHeight height)
    {
        if (frontRooms) return FrontRooms;
        if (theme == ZoneTheme::Office) return Office;
        switch (height)
        {
        case ZoneHeight::Low: return LowRooms;
        case ZoneHeight::Tall: return TallHalls;
        default: return Maze;
        }
    }

    // The authored names are ASCII. Unity applies this rule to English only.
    inline std::string EnglishLocation(std::string_view text)
    {
        std::string out(text);
        bool start = true;
        for (char& character : out)
        {
            if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
            if (start && character >= 'a' && character <= 'z')
            {
                character -= 'a' - 'A';
                start = false;
            }
            if (character == '/') start = true;
        }
        for (std::size_t first = 0, end; first < text.size(); first = end + 1)
        {
            end = text.find(' ', first);
            if (end == std::string_view::npos) end = text.size();
            const auto word = text.substr(first, end - first);
            if (word.find_first_of("0123456789") != std::string_view::npos)
                out.replace(first, word.size(), word);
        }
        if (const auto found = out.find("Front rooms"); found != std::string::npos)
            out[found + 6] = 'R';
        return out;
    }
}
