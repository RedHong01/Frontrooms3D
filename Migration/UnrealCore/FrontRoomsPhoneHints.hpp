#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace frontrooms::migration::phone_hints
{
    enum class Hint : std::uint8_t { Phone, Screens, Floor, Zoom, Stamp, Place, Pointer, Open, List, Back, Page, Count };
    enum class Device : std::uint8_t { None, Keyboard, Pad };
    enum class Sheet : std::uint8_t { Map, Notes, Documents, Reader };
    enum class Phase : std::uint8_t { Empty, In, On, Pressed, Out };

    using Mask = std::uint16_t;
    inline constexpr std::size_t HintCount = static_cast<std::size_t>(Hint::Count);
    inline constexpr std::size_t RowCount = 3;

    constexpr Mask Bit(Hint hint)
    {
        const auto index = static_cast<std::size_t>(hint);
        return index < HintCount ? static_cast<Mask>(1u << index) : Mask{};
    }

    inline constexpr Mask AllBits = static_cast<Mask>((1u << HintCount) - 1);
    inline constexpr Mask IOSKeyboardBits = Bit(Hint::Phone) | Bit(Hint::Screens) | Bit(Hint::Stamp) |
        Bit(Hint::Place) | Bit(Hint::Open) | Bit(Hint::Back);

    constexpr Mask DesktopBound(Device device)
    {
        return device == Device::None ? Mask{} :
            static_cast<Mask>(device == Device::Pad ? AllBits & ~Bit(Hint::Pointer) : AllBits);
    }

    constexpr bool Words(Hint hint, Device device)
    {
        return device == Device::Keyboard && (hint == Hint::Zoom || hint == Hint::List || hint == Hint::Pointer);
    }

    inline constexpr std::array MapOrder{Hint::Phone, Hint::Screens, Hint::Floor, Hint::Zoom, Hint::Stamp, Hint::Place, Hint::Pointer};
    inline constexpr std::array ListOrder{Hint::Phone, Hint::Screens, Hint::Open, Hint::List};
    inline constexpr std::array ReaderOrder{Hint::Back, Hint::Page};

    constexpr std::span<const Hint> Order(Sheet sheet)
    {
        switch (sheet)
        {
        case Sheet::Map: return MapOrder;
        case Sheet::Reader: return ReaderOrder;
        case Sheet::Notes:
        case Sheet::Documents: return ListOrder;
        }
        return {};
    }

    inline constexpr float Wait = .30f;
    inline constexpr float PressHold = .12f;
    inline constexpr float UsedOut = .10f;
    inline constexpr float Fade = .30f;
    inline constexpr float CalmFade = .60f;
    inline constexpr float DimAlpha = .40f;
    inline constexpr float RetireAfter = 60.f;

    struct LearnedMasks
    {
        Mask keyboard = 0;
        Mask pad = 0;
        constexpr bool operator==(const LearnedMasks&) const = default;
    };

    // Keep learning across run overlays. Save the masks using the owning player's settings lifecycle.
    class Learning
    {
    public:
        constexpr explicit Learning(LearnedMasks masks = {}) : Devices{{
            {static_cast<Mask>(masks.keyboard & AllBits)}, {static_cast<Mask>(masks.pad & AllBits)}
        }} {}

        constexpr LearnedMasks Masks() const { return {Devices[0].learned, Devices[1].learned}; }

        constexpr bool Taught(Device device, Hint hint) const
        {
            return device != Device::None && (Devices[Index(device)].learned & Bit(hint)) != 0;
        }

        constexpr Mask Unlearned(Device device, Mask bound = AllBits) const
        {
            if (device == Device::None) return 0;
            return static_cast<Mask>(DesktopBound(device) & bound & ~Devices[Index(device)].learned);
        }

        constexpr void SetTaught(Device device, Hint hint, bool taught)
        {
            const Mask bit = Bit(hint);
            if (device == Device::None || !bit) return;
            auto& value = Devices[Index(device)];
            if (taught) value.learned |= bit;
            else
            {
                value.learned = static_cast<Mask>(value.learned & ~bit);
                value.shown[static_cast<std::size_t>(hint)] = 0.f;
            }
        }

        constexpr void SetAll(bool taught)
        {
            for (auto& value : Devices)
            {
                value.learned = taught ? AllBits : Mask{};
                if (!taught) value.shown.fill(0.f);
            }
        }

        // Call only when an action succeeded, even if its hint was gated or had not appeared yet.
        constexpr void MarkUsed(Device device, Hint hint)
        {
            if (device == Device::None) return;
            Devices[Index(device)].used |= Bit(hint);
            SetTaught(device, hint, true);
        }

    private:
        friend class State;

        struct DeviceState
        {
            Mask learned = 0;
            Mask used = 0;
            std::array<float, HintCount> shown{};
        };

        static constexpr std::size_t Index(Device device) { return device == Device::Pad ? 1u : 0u; }

        constexpr LearnedMasks TakeUses()
        {
            const LearnedMasks used{Devices[0].used, Devices[1].used};
            for (auto& value : Devices) value.used = 0;
            return used;
        }

        constexpr bool Accumulate(Device device, Hint hint, float delta)
        {
            auto& elapsed = Devices[Index(device)].shown[static_cast<std::size_t>(hint)];
            elapsed += delta;
            if (elapsed < RetireAfter) return false;
            SetTaught(device, hint, true);
            return true;
        }

        std::array<DeviceState, 2> Devices;
    };

    struct Frame
    {
        float delta = 0.f; // Unscaled, including while the phone's own reader pauses the world.
        Device device = Device::None;
        Sheet sheet = Sheet::Map;
        bool raised = false;
        bool open = false; // Live handset, physical bounds and the run UI permit painting.
        bool changed = false; // Optional screen or reader event if the sampled sheet did not change.
        bool reduceFlashing = false;
        Mask bound = AllBits;
        Mask available = 0; // Current screen actions that can actually do something.
    };

    struct Row
    {
        Hint hint = Hint::Phone;
        Phase phase = Phase::Empty;
        Device device = Device::None;
        float alpha = 0.f;
        bool words = false;
        bool dimmed = false;
        bool reserved = false;

        constexpr bool Pressed() const { return phase == Phase::Pressed; }
    };

    using Rows = std::array<Row, RowCount>;

    class State
    {
    public:
        constexpr Rows Advance(const Frame& frame, Learning& learning)
        {
            const float delta = std::max(0.f, frame.delta);
            Clock += delta;
            const auto uses = learning.TakeUses();
            const bool triggered = (frame.raised && !WasRaised) || frame.changed || frame.sheet != LastSheet;
            WasRaised = frame.raised;
            LastSheet = frame.sheet;
            if (!frame.open || !frame.raised || frame.device == Device::None)
            {
                if (!Gated)
                {
                    Slots = {};
                    Waiting = false;
                }
                Gated = true;
                if (triggered) HaveSet = false;
                return {};
            }

            const float usedOut = frame.reduceFlashing ? Fade : UsedOut;
            if (!Gated)
            {
                const Mask used = SetDevice == Device::Pad ? uses.pad : uses.keyboard;
                for (std::size_t i = 0; i < ChosenCount; ++i)
                {
                    auto& slot = Slots[i];
                    if ((slot.phase != Phase::In && slot.phase != Phase::On) || !(used & Bit(slot.hint))) continue;
                    if (Words(slot.hint, SetDevice)) Leave(slot, usedOut);
                    else
                    {
                        slot.phase = Phase::Pressed;
                        slot.pressedAt = Clock;
                    }
                }
            }

            const bool fresh = triggered || !HaveSet || frame.device != SetDevice || frame.sheet != SetSheet;
            const bool started = Gated || fresh;
            if (started)
            {
                if (fresh) StartFresh(frame, !Gated && triggered && frame.device == SetDevice);
                else StartWait(ChosenCount > 0);
                Gated = false;
            }

            const Mask bound = static_cast<Mask>(frame.bound & DesktopBound(SetDevice));
            if (Waiting)
            {
                if (!started) WaitLeft -= delta;
                if (WaitLeft <= 0.f && !std::any_of(Slots.begin(), Slots.end(), Leaving))
                {
                    Waiting = false;
                    Choose(learning, bound, frame.available);
                }
            }

            Rows out{};
            for (std::size_t i = 0; i < Slots.size(); ++i)
            {
                auto& slot = Slots[i];
                TickSlot(slot, learning, delta, bound, frame.available, frame.reduceFlashing);
                if (i >= LayoutCount) continue;
                const Hint hint = slot.phase == Phase::Empty ? LayoutHints[i] : slot.hint;
                out[i] = {hint, slot.phase, SetDevice, slot.alpha * (slot.dimmed ? DimAlpha : 1.f),
                    Words(hint, SetDevice), slot.dimmed, true};
            }
            return out;
        }

    private:
        struct Slot
        {
            Hint hint = Hint::Phone;
            Phase phase = Phase::Empty;
            float alpha = 0.f;
            float pressedAt = 0.f;
            float outSeconds = 0.f;
            bool dimmed = false;
        };

        static constexpr bool Leaving(const Slot& slot)
        {
            return slot.phase == Phase::Pressed || slot.phase == Phase::Out;
        }

        static constexpr void Leave(Slot& slot, float seconds)
        {
            slot.phase = Phase::Out;
            slot.outSeconds = seconds;
        }

        constexpr void StartWait(bool held)
        {
            Waiting = true;
            WaitLeft = Wait;
            FromHeld = held;
        }

        constexpr void StartFresh(const Frame& frame, bool keepPressed)
        {
            for (auto& slot : Slots)
                if (!keepPressed || !Leaving(slot)) slot = {};
            HaveSet = true;
            SetDevice = frame.device;
            SetSheet = frame.sheet;
            ChosenCount = 0;
            StartWait(false);
        }

        constexpr void Choose(const Learning& learning, Mask bound, Mask available)
        {
            if (!FromHeld)
            {
                const Mask ready = static_cast<Mask>(learning.Unlearned(SetDevice, bound) & available);
                ChosenCount = 0;
                for (const Hint hint : Order(SetSheet))
                {
                    if (ready & Bit(hint)) Chosen[ChosenCount++] = hint;
                    if (ChosenCount == Chosen.size()) break;
                }
            }
            FromHeld = false;
            LayoutCount = ChosenCount;
            LayoutHints = Chosen;
            for (std::size_t i = 0; i < Slots.size(); ++i)
            {
                Slots[i] = {};
                if (i < ChosenCount && (bound & Bit(Chosen[i])) && !learning.Taught(SetDevice, Chosen[i]))
                    Slots[i] = {Chosen[i], Phase::In};
            }
        }

        constexpr void TickSlot(Slot& slot, Learning& learning, float delta, Mask bound, Mask available, bool calm)
        {
            const float fade = calm ? CalmFade : Fade;
            if (slot.phase == Phase::In || slot.phase == Phase::On)
            {
                const Mask bit = Bit(slot.hint);
                if (!(bound & bit)) Leave(slot, fade);
                else
                {
                    slot.dimmed = !(available & bit);
                    if (!slot.dimmed && learning.Accumulate(SetDevice, slot.hint, delta))
                        Leave(slot, fade);
                }
            }

            switch (slot.phase)
            {
            case Phase::In:
                slot.alpha = std::min(1.f, slot.alpha + delta / fade);
                if (slot.alpha == 1.f) slot.phase = Phase::On;
                break;
            case Phase::Pressed:
                if (Clock - slot.pressedAt >= PressHold) Leave(slot, calm ? Fade : UsedOut);
                break;
            case Phase::Out:
                slot.alpha = std::max(0.f, slot.alpha - delta / slot.outSeconds);
                if (slot.alpha == 0.f) slot.phase = Phase::Empty;
                break;
            case Phase::On:
            case Phase::Empty:
                break;
            }
        }

        std::array<Slot, RowCount> Slots{};
        std::array<Hint, RowCount> Chosen{};
        // The prior presentation still owns its geometry while one of its slots fades after StartFresh.
        std::array<Hint, RowCount> LayoutHints{};
        std::size_t ChosenCount = 0;
        std::size_t LayoutCount = 0;
        float Clock = 0.f;
        float WaitLeft = 0.f;
        Device SetDevice = Device::None;
        Sheet SetSheet = Sheet::Map;
        Sheet LastSheet = Sheet::Map;
        bool WasRaised = false;
        bool Gated = true;
        bool HaveSet = false;
        bool Waiting = false;
        bool FromHeld = false;
    };

    // While the phone is down, one line names the key that brings it back, until the player has raised it this often with that device.
    inline constexpr int BackRaises = 2;
    inline constexpr float BackAfter = .40f;

    struct BackCounts
    {
        int keyboard = 0;
        int pad = 0;
        constexpr bool operator==(const BackCounts&) const = default;
    };

    // Save the counts from the first raise on: the second one may come in a later session.
    class BackLearning
    {
    public:
        constexpr explicit BackLearning(BackCounts counts = {}) : Done(counts) {}

        constexpr BackCounts Counts() const { return Done; }

        constexpr bool Taught(Device device) const
        {
            return device != Device::None && (device == Device::Pad ? Done.pad : Done.keyboard) >= BackRaises;
        }

        // Call only for a raise by the player's own key or button: no finger's, and none that the game makes.
        constexpr void RaisedByOwnInput(Device device)
        {
            if (device == Device::None || Taught(device)) return;
            ++(device == Device::Pad ? Done.pad : Done.keyboard);
        }

        constexpr void SetAll(bool taught)
        {
            Done = taught ? BackCounts{BackRaises, BackRaises} : BackCounts{};
        }

    private:
        BackCounts Done;
    };

    struct BackFrame
    {
        float delta = 0.f; // Unscaled.
        Device device = Device::None;
        bool raised = false;
        bool open = false; // The phone is down and live, and the run UI permits painting.
        bool reduceFlashing = false;
    };

    class BackState
    {
    public:
        // The line's alpha in this frame.
        constexpr float Advance(const BackFrame& frame, const BackLearning& learning)
        {
            const float delta = std::max(0.f, frame.delta);
            if (!frame.open || frame.device == Device::None || learning.Taught(frame.device))
            {
                // A raise takes the line out as a press does, anything else at once.
                if (Standing) Leaving = frame.raised;
                Standing = false;
                Alpha = Leaving ? std::max(0.f, Alpha - delta / (frame.reduceFlashing ? Fade : UsedOut)) : 0.f;
                if (Alpha == 0.f) Leaving = false;
                return Alpha;
            }
            if (!Standing)
            {
                Standing = true;
                Leaving = false;
                WaitLeft = BackAfter;
                Alpha = 0.f;
            }
            if (WaitLeft > 0.f) WaitLeft -= delta;
            else Alpha = std::min(1.f, Alpha + delta / (frame.reduceFlashing ? CalmFade : Fade));
            return Alpha;
        }

        // False while it only fades: its words and keys stay as they last stood.
        constexpr bool Stands() const { return Standing; }

    private:
        float Alpha = 0.f;
        float WaitLeft = 0.f;
        bool Standing = false;
        bool Leaving = false;
    };

    // The map's legend names the map's signs in its first views, until it has stood this long in all. In double type its rows take turns.
    inline constexpr int LegendRows = 3;
    inline constexpr float LegendSeconds = 30.f;
    inline constexpr float LegendTurn = 2.5f;

    class MapLegend
    {
    public:
        explicit constexpr MapLegend(float stood = 0.f) : Stood(std::max(0.f, stood)) {}

        // Once a frame before the phone is drawn: whether the map is up on its glass, and whether the last picture had the legend on it.
        // A view keeps what it began with, so the map never changes its size under the player's eyes.
        constexpr void Step(bool shown, bool drawn, float delta)
        {
            if (shown && !Shown)
            {
                Stands = Stood < LegendSeconds;
                View = 0.f;
            }
            Shown = shown;
            if (!Shown || !Stands || !drawn || delta <= 0.f) return;
            View += delta;
            Stood += delta;
        }

        // What the map draws of it: -1 nothing, LegendRows all of it, else the row whose turn it is.
        constexpr int Row(int typeScale) const
        {
            return !Shown || !Stands ? -1 : typeScale < 2 ? LegendRows : static_cast<int>(View / LegendTurn) % LegendRows;
        }

        constexpr bool InView() const { return Shown; }
        constexpr float Seconds() const { return Stood; }
        // A view under way keeps what it shows.
        constexpr void SetTaught(bool taught) { Stood = taught ? LegendSeconds : 0.f; }

    private:
        float Stood = 0.f;
        float View = 0.f;
        bool Shown = false;
        bool Stands = false;
    };

    // The names of the keys follow the device in the hand. A stick counts from here on, and a mouse once it travels: neither a stick
    // that trembles nor a bumped desk changes them.
    inline constexpr float HeldTilt = .3f;

    class MouseTravel
    {
    public:
        static constexpr float Pixels = 40.f;
        static constexpr float Burst = .25f;

        // True in the frame in which the mouse has come that far within one burst.
        constexpr bool Step(float moved, float delta)
        {
            Seconds += std::max(0.f, delta);
            if (moved <= 0.f) return false;
            if (!Moving || Seconds > Burst)
            {
                Moving = true;
                Seconds = 0.f;
                Distance = 0.f;
            }
            Distance += moved;
            if (Distance < Pixels) return false;
            Moving = false;
            return true;
        }

    private:
        float Seconds = 0.f;
        float Distance = 0.f;
        bool Moving = false;
    };
}
