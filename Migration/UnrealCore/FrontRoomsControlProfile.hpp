#pragma once

#include "FrontRoomsControlsBoard.hpp"
#include <array>
#include <string>

namespace frontrooms::migration::controls
{
    using BoardAction = controls_board::Action;
    using Control = controls_board::Text;
    using Key = std::string;

    enum class Decision { Available, Unchanged, Taken, Locked, Reserved };
    enum class Lock { None, Pause, Move, Sprint, Slow, Zoom, ZoomStep, Look, Phone };

    struct Assessment
    {
        Decision result;
        BoardAction owner;
        Lock lock;
    };

    // Source control names define physical controls and survive locale or label changes.
    // The runtime owns the mapping of those names to Unreal devices and FKeys.
    class Profile
    {
    public:
        explicit Profile(bool apple = false) : Apple(apple)
        {
            ResetDevice(false);
            ResetDevice(true);
        }

        static bool IsPad(BoardAction action) { return action >= BoardAction::PadUse; }
        static Control Default(BoardAction action) { return Spec[Index(action)].key; }
        Control Effective(BoardAction action) const { return Keys[Index(action)]; }
        Control StepBack() const { return Effective(BoardAction::Back); }
        Assessment Check(BoardAction action, Control candidate) const { return CheckCanonical(action, Normalize(candidate)); }

        bool Change(BoardAction action, Control control, bool approvedSwap = false)
        {
            const Key candidate = Normalize(control);
            const auto check = CheckCanonical(action, candidate);
            if (check.result != Decision::Available && !(approvedSwap && check.result == Decision::Taken))
                return false;
            const auto prior = Effective(action);
            const bool fallback = check.result == Decision::Taken && !CanOwn(check.owner, Locked(prior));
            if (check.result == Decision::Taken)
                Keys[Index(check.owner)] = fallback ? Default(check.owner) : prior;
            Keys[Index(action)] = candidate;
            if (fallback) ResolveDuplicates();
            return true;
        }

        bool Reset(BoardAction action) { return Change(action, Default(action), true); }

        void ResetDevice(bool pad)
        {
            for (const auto& row : Spec)
                if (IsPad(row.action) == pad)
                    Keys[Index(row.action)] = row.key;
        }

        auto Bindings() const
        {
            std::array<controls_board::Binding, Spec.size()> result{};
            for (const auto& row : Spec)
                result[Index(row.action)] = {row.action, Effective(row.action), row.key};
            return result;
        }

        Key Overrides() const
        {
            Key saved;
            for (const auto action : ReadingOrder)
            {
                if (Effective(action) == Default(action)) continue;
                if (!saved.empty()) saved += '|';
                saved += Spec[Index(action)].name;
                saved += '=';
                saved += Effective(action);
            }
            return saved;
        }

        // Stored conflicts resolve after loading all overrides so legitimate swaps remain valid.
        bool Load(Control stored)
        {
            ResetDevice(false);
            ResetDevice(true);
            bool discarded = false;
            while (!stored.empty())
            {
                const auto separator = stored.find('|');
                const auto entry = stored.substr(0, separator);
                const auto equals = entry.find('=');
                discarded |= equals == Control::npos || !Restore(entry.substr(0, equals), entry.substr(equals + 1));
                if (separator == Control::npos) break;
                stored.remove_prefix(separator + 1);
            }
            return ResolveDuplicates() || discarded;
        }

    private:
        struct Row { BoardAction action; Control name, key; };
        static constexpr std::array Spec{
            Row{BoardAction::Forward, "Forward", "<keyboard>/w"}, Row{BoardAction::Back, "Back", "<keyboard>/s"},
            Row{BoardAction::Left, "Left", "<keyboard>/a"}, Row{BoardAction::Right, "Right", "<keyboard>/d"},
            Row{BoardAction::Sprint, "Sprint", "<keyboard>/leftctrl"}, Row{BoardAction::Use, "Use", "<keyboard>/e"},
            Row{BoardAction::Restart, "Restart", "<keyboard>/r"}, Row{BoardAction::Zoom, "Zoom", "<mouse>/rightbutton"},
            Row{BoardAction::Slow, "Slow", "<keyboard>/leftshift"}, Row{BoardAction::PadUse, "PadUse", "<gamepad>/buttonsouth"},
            Row{BoardAction::PadSprint, "PadSprint", "<gamepad>/leftshoulder"},
            Row{BoardAction::PadBack, "PadBack", "<gamepad>/buttoneast"}, Row{BoardAction::PadZoom, "PadZoom", "<gamepad>/righttrigger"}
        };
        static constexpr auto ReadingOrder = std::array{BoardAction::Forward, BoardAction::Back, BoardAction::Left,
            BoardAction::Right, BoardAction::Sprint, BoardAction::Slow, BoardAction::Use, BoardAction::Restart, BoardAction::Zoom,
            BoardAction::PadUse, BoardAction::PadSprint, BoardAction::PadBack, BoardAction::PadZoom};
        static std::size_t Index(BoardAction action) { return static_cast<std::size_t>(action); }

        static Key Normalize(Control value)
        {
            constexpr Control space = " \t\r\n";
            const auto start = value.find_first_not_of(space);
            if (start == Control::npos) return {};
            Key result(value.substr(start, value.find_last_not_of(space) - start + 1));
            for (auto& c : result)
                if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            return result;
        }

        static bool ValidDevice(BoardAction action, Control key)
        {
            const auto slash = key.find('/');
            if (slash == Control::npos || slash + 1 == key.size()) return false;
            const auto device = key.substr(0, slash);
            return IsPad(action) ? device == "<gamepad>" : device == "<keyboard>" || device == "<mouse>";
        }

        Lock Locked(Control path) const
        {
            if (path == "<keyboard>/escape" || path == "<gamepad>/start") return Lock::Pause;
            if (path == "<keyboard>/uparrow" || path == "<keyboard>/downarrow" || path == "<keyboard>/leftarrow" ||
                path == "<keyboard>/rightarrow" || path == "<gamepad>/leftstick") return Lock::Move;
            if (path == (Apple ? "<keyboard>/rightalt" : "<keyboard>/rightctrl") || path == "<gamepad>/leftstickpress") return Lock::Sprint;
            if (path == "<keyboard>/rightshift") return Lock::Slow;
            if (path == "<mouse>/leftbutton") return Lock::Zoom;
            if (path == "<mouse>/scroll" || path == "<mouse>/scroll/x" || path == "<mouse>/scroll/y" ||
                path == "<gamepad>/dpad" || path == "<gamepad>/dpad/up" || path == "<gamepad>/dpad/down") return Lock::ZoomStep;
            if (path == "<mouse>/delta" || path == "<mouse>/position" || path == "<gamepad>/rightstick") return Lock::Look;
            if (path == "<keyboard>/tab" || path == "<gamepad>/rightshoulder" || path == "<gamepad>/select") return Lock::Phone;
            return Lock::None;
        }

        static bool CanOwn(BoardAction action, Lock lock)
        {
            return lock == Lock::None || (lock == Lock::Sprint && (action == BoardAction::Sprint || action == BoardAction::PadSprint)) ||
                (lock == Lock::Slow && action == BoardAction::Slow) || (lock == Lock::Zoom && action == BoardAction::Zoom);
        }

        Assessment CheckCanonical(BoardAction action, Control key) const
        {
            const auto lock = Locked(key);
            if (!ValidDevice(action, key) || lock == Lock::Pause || lock == Lock::ZoomStep || lock == Lock::Look)
                return {Decision::Reserved, action, lock};
            if (Effective(action) == key) return {Decision::Unchanged, action, lock};
            if (!CanOwn(action, lock)) return {Decision::Locked, action, lock};
            for (const auto& other : Spec)
                if (other.action != action && Effective(other.action) == key) return {Decision::Taken, other.action, lock};
            return {Decision::Available, action, lock};
        }

        bool Restore(Control name, Control input)
        {
            const Key key = Normalize(input);
            for (const auto& row : Spec)
                if (row.name == name && ValidDevice(row.action, key) && CanOwn(row.action, Locked(key)))
                {
                    Keys[Index(row.action)] = key;
                    return true;
                }
            return false;
        }

        bool RestoreOneConflict()
        {
            for (const auto action : ReadingOrder)
            {
                const auto key = Effective(action);
                if (key == Default(action)) continue;
                for (const auto& row : Spec)
                    if (row.action != action && key == Effective(row.action))
                    {
                        Keys[Index(action)] = Default(action);
                        return true;
                    }
            }
            return false;
        }

        bool ResolveDuplicates()
        {
            bool resolved = false;
            while (RestoreOneConflict()) resolved = true;
            return resolved;
        }

        bool Apple;
        std::array<Key, Spec.size()> Keys;
    };
}
