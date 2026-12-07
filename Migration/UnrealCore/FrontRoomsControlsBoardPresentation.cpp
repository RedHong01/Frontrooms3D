#include "FrontRoomsControlsBoard.hpp"

namespace frontrooms::migration::controls_board
{
    namespace
    {
        constexpr bool Matches(const Part& part, Text control)
        {
            return !control.empty() && (SameControl(part.control, control) || SameControl(part.alternate, control));
        }

        bool Contains(std::span<const Text> active, Text control)
        {
            return !control.empty() && std::any_of(active.begin(), active.end(),
                [control](Text entry) { return SameControl(entry, control); });
        }

        const Binding* FindBinding(InputView input, Action action)
        {
            for (const auto& binding : input.actions)
                if (binding.action == action) return &binding;
            return nullptr;
        }

        float RoundEven(float value)
        {
            const float low = std::floor(value);
            const float fraction = value - low;
            return low + float(fraction > .5f || (fraction == .5f && std::fmod(std::abs(low), 2.f) == 1.f));
        }

        float Unit(float value) { return std::clamp(value, 0.f, 1.f); }

        float SegmentDistance(Point at, Point from, Point to)
        {
            const Point line{to.x - from.x, to.y - from.y};
            const Point point{at.x - from.x, at.y - from.y};
            const float t = Unit((point.x * line.x + point.y * line.y) / (line.x * line.x + line.y * line.y));
            return std::hypot(point.x - line.x * t, point.y - line.y * t);
        }

        float SquareDistance(Point delta, Point half, float radius)
        {
            const float x = std::abs(delta.x) - half.x + radius;
            const float y = std::abs(delta.y) - half.y + radius;
            return std::hypot(std::max(0.f, x), std::max(0.f, y)) + std::min(std::max(x, y), 0.f) - radius;
        }
    }

    bool IsPhoneReservation(Text control)
    {
        return SameControl(control, "<Keyboard>/tab") || SameControl(control, "<Gamepad>/rightShoulder") ||
            SameControl(control, "<Gamepad>/select");
    }

    Text PadName(Pad device, PadFace face)
    {
        static constexpr Text names[3][10] = {
            {{}, "A", "B", "X", "Y", "MENU", "LB", "RB", "LT", "RT"},
            {{}, "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "OPTIONS", "L1", "R1", "L2", "R2"},
            {{}, "B", "A", "Y", "X", "+", "L", "R", "ZL", "ZR"},
        };
        return names[static_cast<int>(device)][static_cast<int>(face)];
    }

    PadFace ConfirmButton(Pad device) { return device == Pad::Nintendo ? PadFace::East : PadFace::South; }
    PadFace BackButton(Pad device) { return device == Pad::Nintendo ? PadFace::South : PadFace::East; }

    Legend KeyLegend(const Part& part, Pad device, Keyboard keyboard, InputView input)
    {
        if (part.face != PadFace::None)
        {
            const Text text = PadName(device, part.face);
            const auto glyph = device == Pad::PlayStation && part.face <= PadFace::North
                ? static_cast<Glyph>(part.face) : Glyph::None;
            return {text, glyph};
        }
        if (keyboard == Keyboard::Apple)
        {
            if (Matches(part, "<Keyboard>/leftAlt") || Matches(part, "<Keyboard>/rightAlt")) return {"OPT"};
            if (Matches(part, "<Keyboard>/leftMeta") || Matches(part, "<Keyboard>/rightMeta")) return {"CMD"};
        }

        // Source letter legends follow the local physical layout, e.g. A printed on Q's physical key in AZERTY.
        if (part.label.size() == 1 && part.label[0] >= 'A' && part.label[0] <= 'Z')
            for (const auto& caption : input.keyCaptions)
                if (Matches(part, caption.control) && !caption.label.empty()) return {caption.label};
        return {part.label};
    }

    bool IsInUse(const Part& part, InputView input)
    {
        if (Contains(input.fixedInUse, part.control) || Contains(input.fixedInUse, part.alternate)) return true;
        for (const auto& binding : input.actions)
            if (Matches(part, binding.effective)) return true;
        return false;
    }

    bool IsChosen(const Part& part, const PlacedCallout& selection)
    {
        for (std::size_t index = 0; index < selection.activeCount; ++index)
            if (Matches(part, selection.active[index])) return true;
        return false;
    }

    std::vector<PlacedCallout> PlaceCallouts(Deck deck, Keyboard keyboard, InputView input)
    {
        const auto rows = Callouts(deck);
        std::vector<PlacedCallout> out;
        out.reserve(rows.size());
        for (const auto& row : rows)
        {
            auto& placed = out.emplace_back(PlacedCallout{&row, nullptr, {}});
            for (std::size_t index = 0; index < row.actionCount; ++index)
            {
                const auto* binding = FindBinding(input, row.actions[index]);
                if (!binding || binding->effective.empty()) continue;
                placed.active[placed.activeCount++] = binding->effective;
                if (index == 0) placed.target = binding->effective;
                placed.changed |= !binding->defaultControl.empty() &&
                    !SameControl(binding->effective, binding->defaultControl);
            }
            for (Text fixed : row.authoredFixed)
            {
                if (keyboard == Keyboard::Apple && SameControl(fixed, "<Keyboard>/rightCtrl"))
                    fixed = "<Keyboard>/rightAlt";
                if (!Contains(input.fixedInUse, fixed)) continue;
                placed.active[placed.activeCount++] = fixed;
                if (row.actionCount == 0 && SameControl(fixed, row.authoredTarget)) placed.target = fixed;
            }
        }

        std::vector<bool> used(rows.size(), false);
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            auto& placed = out[index];
            if (rows[index].actionCount == 0)
            {
                placed.slot = &rows[index];
                used[index] = true;
                continue;
            }
            if (placed.target.empty()) continue;
            for (std::size_t slot = 0; slot < rows.size(); ++slot)
            {
                if (used[slot] || rows[slot].actionCount == 0 || !SameControl(placed.target, rows[slot].authoredTarget)) continue;
                placed.slot = &rows[slot];
                used[slot] = true;
                break;
            }
        }
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            auto& placed = out[index];
            if (placed.slot) continue;
            if (!used[index])
            {
                placed.slot = &rows[index];
                used[index] = true;
                continue;
            }
            for (std::size_t slot = 0; slot < rows.size(); ++slot)
            {
                if (used[slot] || rows[slot].actionCount == 0) continue;
                placed.slot = &rows[slot];
                used[slot] = true;
                break;
            }
            if (!placed.slot) placed.slot = &rows[index];
        }
        return out;
    }

    Text NoteKey(const Callout& callout, bool tapToBreak, bool bodyDoors)
    {
        if (callout.row == Row::Use && tapToBreak) return "TAP AT GLASS: BREAK IT";
        if (callout.row == Row::Slow && bodyDoors) return "HOLD · QUIET STEPS";
        if (callout.row == Row::Move && callout.actionCount == 0 && bodyDoors) return "HALF TILT · QUIET STEPS";
        // The movable keyboard MOVE row has an empty note key: the host joins actual W, A, S, D-position labels in binding order.
        return callout.note;
    }

    Typography PlaceLabel(const Callout& slot, float scale, float actionWidth, float noteWidth, bool showNotes)
    {
        const float aw = actionWidth + 2.f;
        const float nw = showNotes ? noteWidth + 2.f : 0.f;
        const float w = std::max(aw, nw);
        const float x = RoundEven(slot.label.x * scale);
        const float y = RoundEven(slot.label.y * scale);
        const float ax = slot.labelOnRight ? x : x - aw;
        const float nx = slot.labelOnRight ? x : x - nw;
        const float left = slot.labelOnRight ? x : x - w;
        const bool fixed = slot.actionCount == 0;
        const float markX = slot.labelOnRight ? ax + aw + 8.f : ax - (fixed ? 13.f : 12.f);
        return {{ax, y, aw, 26.f}, {nx, y + 25.f, nw, 18.f},
            {left - 14.f, y - 4.f, w + 28.f, showNotes ? 53.f : 36.f},
            {markX, y + (fixed ? 6.f : 8.f), fixed ? 7.f : 6.f, fixed ? 9.f : 6.f}};
    }

    Rect PlacePart(Rect bounds, float scale)
    {
        const float x = RoundEven(bounds.x * scale);
        const float y = RoundEven(bounds.y * scale);
        return {x, y, RoundEven(bounds.Right() * scale) - x, RoundEven(bounds.Bottom() * scale) - y};
    }

    Reveal BoardReveal(float time, bool reduced)
    {
        if (reduced)
        {
            const float alpha = Unit(time / .12f);
            return {alpha, alpha, alpha, alpha};
        }
        const auto enter = [time](float at, float duration)
        {
            const float u = 1.f - Unit((time - at) / duration);
            return 1.f - u * u * u * u;
        };
        return {enter(.10f, .28f), enter(.22f, .26f), enter(.30f, .26f), enter(.36f, .26f)};
    }

    float PartDistance(const Part& part, Point at)
    {
        if (part.shape == Shape::PadBody)
        {
            const Point delta{at.x - 588.5f, at.y - 356.f};
            const float body = SquareDistance(delta, {212.5f, 120.f}, delta.y < 0.f ? 72.f : 96.f);
            const float grips = std::min(SegmentDistance(at, {452.f, 420.f}, {420.f, 540.f}),
                SegmentDistance(at, {724.f, 420.f}, {756.f, 540.f})) - 60.f;
            return std::min(body, grips);
        }
        const auto& rect = part.bounds;
        float distance = std::max({rect.x - at.x, at.x - rect.Right(), rect.y - at.y, at.y - rect.Bottom()});
        for (std::size_t index = 0; index < part.radii.size(); ++index)
        {
            const float radius = part.radii[index];
            const bool left = index == 0 || index == 3;
            const bool top = index < 2;
            const Point centre{left ? rect.x + radius : rect.Right() - radius,
                top ? rect.y + radius : rect.Bottom() - radius};
            const Point delta{at.x - centre.x, at.y - centre.y};
            if (radius > 0.f && (left ? delta.x < 0.f : delta.x > 0.f) &&
                (top ? delta.y < 0.f : delta.y > 0.f))
                distance = std::max(distance, std::hypot(delta.x, delta.y) - radius);
        }
        return distance;
    }

    float FillAlpha(const Part& part, float distance)
    {
        return Unit(.5f - distance * (part.shape == Shape::PadBody ? 2.f : 3.f));
    }

    float EdgeAlpha(const Part& part, float distance)
    {
        const float stroke = part.shape == Shape::PadBody ? 1.f : .7f;
        return FillAlpha(part, distance) - FillAlpha(part, distance + stroke);
    }

    float GlyphAlpha(Glyph glyph, Point at)
    {
        const Point delta{at.x - 6.5f, at.y - 6.5f};
        float distance = 1.f;
        switch (glyph)
        {
        case Glyph::None: return 0.f;
        case Glyph::Cross:
            distance = std::min(SegmentDistance(at, {2.5f, 2.5f}, {10.5f, 10.5f}),
                SegmentDistance(at, {10.5f, 2.5f}, {2.5f, 10.5f}));
            break;
        case Glyph::Circle:
            distance = std::abs(std::hypot(delta.x, delta.y) - 5.f);
            break;
        case Glyph::Square:
            distance = std::abs(SquareDistance(delta, {4.5f, 4.5f}, 0.f));
            break;
        case Glyph::Triangle:
            distance = std::min({SegmentDistance(at, {6.5f, 1.5f}, {11.5f, 10.5f}),
                SegmentDistance(at, {11.5f, 10.5f}, {1.5f, 10.5f}),
                SegmentDistance(at, {1.5f, 10.5f}, {6.5f, 1.5f})});
            break;
        }
        return Unit(.5f - (distance - .5f) * 3.f);
    }
}
