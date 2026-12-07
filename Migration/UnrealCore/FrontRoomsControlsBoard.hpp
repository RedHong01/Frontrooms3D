#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace frontrooms::migration::controls_board
{
    using Text = std::string_view;

    inline constexpr float Width = 1176.f;
    inline constexpr float Height = 716.f;
    inline constexpr float KeyboardUnitsTall = 460.f;
    inline constexpr float PadUnitsTall = 510.f;
    inline constexpr float DesktopScale = 1.45f;
    inline constexpr float KeyPitch = 40.f;
    inline constexpr float KeySize = 35.f;
    inline constexpr float KeyX = 228.f;
    inline constexpr float ActionFontPoints = 22.f;
    inline constexpr float NoteFontPoints = 13.f;
    inline constexpr float LegendFontPoints = 13.f;
    inline constexpr std::array<float, 6> KeyY{176.f, 232.f, 272.f, 312.f, 352.f, 392.f};

    enum class Deck { KeyboardMouse, Controller };
    enum class Pad { Xbox, PlayStation, Nintendo };
    enum class Keyboard { PC, Apple };
    enum class Shape { Keycap, Rounded, PadBody };
    enum class Ink { Paper, Media, Accent };
    enum class PadFace { None, South, East, West, North, Menu, LeftShoulder, RightShoulder, LeftTrigger, RightTrigger };
    enum class Glyph { None, Cross, Circle, Square, Triangle };

    // Source FrontRoomsInput.Bind order and integral identities. A fixed row has no Bind.
    enum class Action
    {
        Forward, Back, Left, Right, Sprint, Use, Restart, Zoom, Slow, PadUse, PadSprint, PadBack, PadZoom
    };

    enum class Row
    {
        Move, Use, EndRun, Settings, Slow, Sprint, Start, Arrows, Zoom, ZoomStep, Look, Back
    };

    struct Point { float x, y; };
    struct Rect
    {
        float x, y, width, height;
        constexpr float Right() const { return x + width; }
        constexpr float Bottom() const { return y + height; }
        constexpr Point Centre() const { return {x + width * .5f, y + height * .5f}; }
    };
    struct Leader { Point from, to; };

    struct Part
    {
        Shape shape;
        Rect bounds;
        Text control; // Canonical source input path; empty for drawing-only parts.
        Text alternate; // A stick press belongs to the same physical cap as its stick.
        Text label;
        std::array<float, 4> radii{}; // Top left, top right, bottom right, bottom left.
        PadFace face = PadFace::None;
        bool outline = false;
        Ink ink = Ink::Paper;
    };

    struct Callout
    {
        Row row;
        Text actionText, note, explain, fixedNote;
        Point label;
        bool labelOnRight; // Left-aligned text to the right of its control.
        Leader leader;
        Text authoredTarget;
        std::array<Action, 4> actions{};
        std::size_t actionCount = 0;
        std::array<Text, 4> authoredFixed{};
    };

    // Borrowed views. A host owns these strings at least until any resolved rows are consumed.
    // No source default silently stands in for a missing native action; the input owner supplies the effective
    // and optional current-default binding, active fixed controls, and OS keycap legends independently.
    struct Binding { Action action; Text effective, defaultControl; };
    struct KeyCaption { Text control, label; };
    struct InputView
    {
        std::span<const Binding> actions;
        std::span<const Text> fixedInUse;
        std::span<const KeyCaption> keyCaptions;
    };

    struct PlacedCallout
    {
        const Callout* content;
        const Callout* slot;
        Text target;
        std::array<Text, 8> active{};
        std::size_t activeCount = 0;
        bool changed = false;
        bool HasInput() const { return activeCount != 0; }
        bool NeedsReroute() const;
        std::optional<Leader> StraightLeader() const;
    };

    struct Legend { Text text; Glyph glyph = Glyph::None; };

    struct Typography
    {
        Rect action, note, bar, marker;
    };

    struct Reveal { float keylines, fills, leaders, callouts; };

    constexpr bool SameControl(Text a, Text b)
    {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
            if (lower(a[i]) != lower(b[i])) return false;
        }
        return true;
    }
    inline bool PlacedCallout::NeedsReroute() const
    {
        return !target.empty() && !SameControl(target, slot->authoredTarget);
    }
    inline std::optional<Leader> PlacedCallout::StraightLeader() const
    {
        if (target.empty() || NeedsReroute()) return {};
        return slot->leader;
    }

    std::span<const Part> Parts(Deck deck);
    std::span<const Callout> Callouts(Deck deck);
    bool IsPhoneReservation(Text control);
    Text PadName(Pad device, PadFace button);
    PadFace ConfirmButton(Pad device);
    PadFace BackButton(Pad device);
    Legend KeyLegend(const Part& part, Pad device, Keyboard keyboard, InputView input);
    bool IsInUse(const Part& part, InputView input);
    bool IsChosen(const Part& part, const PlacedCallout& selection);
    std::vector<PlacedCallout> PlaceCallouts(Deck deck, Keyboard keyboard, InputView input);
    Text NoteKey(const Callout& callout, bool tapToBreak, bool bodyDoors);
    Typography PlaceLabel(const Callout& slot, float scale, float actionWidth, float noteWidth, bool showNotes);
    Rect PlacePart(Rect bounds, float scale);
    Reveal BoardReveal(float time, bool reduced);

    inline constexpr std::array<Rect, 4> PadlockStrokes{
        Rect{1.f, 0.f, 5.f, 1.f}, Rect{1.f, 0.f, 1.f, 4.f},
        Rect{5.f, 0.f, 1.f, 4.f}, Rect{0.f, 4.f, 7.f, 5.f}};

    // Signed distance in map units from the authored part. Use EdgeAlpha for rounded or body masks; keycaps use four 1-pixel Slate lines.
    float PartDistance(const Part& part, Point at);
    float FillAlpha(const Part& part, float distance);
    float EdgeAlpha(const Part& part, float distance);
    float GlyphAlpha(Glyph glyph, Point in13UnitGlyph);
}
