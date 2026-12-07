#include "FrontRoomsKeyboardMovementBinding.h"

#include "FrontRoomsDesktopKeyboardProfile.h"

namespace FrontRoomsKeyboardMovementBinding
{
    namespace Profile = FrontRoomsDesktopKeyboardProfile;

    namespace
    {
        Profile::EAction Action(EDirection Direction)
        {
            constexpr Profile::EAction Actions[] = {
                Profile::EAction::Forward, Profile::EAction::Back, Profile::EAction::Left, Profile::EAction::Right };
            return Actions[static_cast<uint8>(Direction)];
        }

        EResult Result(Profile::EResult Value)
        {
            switch (Value)
            {
                case Profile::EResult::Applied: return EResult::Applied;
                case Profile::EResult::Unchanged: return EResult::Unchanged;
                case Profile::EResult::Busy: return EResult::Busy;
                case Profile::EResult::Taken: return EResult::Taken;
                case Profile::EResult::Locked:
                case Profile::EResult::Fixed: return EResult::Fixed;
                default: return EResult::Unavailable;
            }
        }
    }

    FKey Current(const APlayerController& Player, EDirection Direction) { return Profile::Key(&Player, Action(Direction)); }

    FKey Default(EDirection Direction) { return Profile::Default(Action(Direction)); }

    FAssessment Assess(const APlayerController& Player, EDirection Direction, FKey Key)
    {
        const auto Checked = Profile::Assess(Player, Action(Direction), Key);
        if (Checked.Result != Profile::EResult::Taken) return {Result(Checked.Result), Direction};
        if (Checked.Owner > Profile::EAction::Right) return {EResult::Fixed, Direction};
        return {EResult::Taken, static_cast<EDirection>(Checked.Owner)};
    }

    EResult Change(APlayerController& Player, EDirection Direction, FKey Key, bool bSwap)
    {
        // Legacy callers can only display a direction as the displaced owner.
        const auto Checked = Assess(Player, Direction, Key);
        if (Checked.Result != EResult::Applied && !(Checked.Result == EResult::Taken && bSwap)) return Checked.Result;
        return Result(Profile::Change(Player, Action(Direction), Key, bSwap));
    }

    bool CanEdit(const APlayerController& Player) { return Profile::CanEdit(Player); }
    bool HasChanges(const APlayerController& Player) { return Profile::HasMovementChanges(Player); }
    EResult Reset(APlayerController& Player) { return Result(Profile::ResetMovement(Player)); }
    void Restore(APlayerController& Player) { Profile::Restore(Player); }
}
