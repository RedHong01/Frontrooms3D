#include "FrontRoomsDesktopKeyboardActionBinding.h"

#include "FrontRoomsDesktopKeyboardProfile.h"

namespace FrontRoomsDesktopKeyboardActionBinding
{
    namespace Profile = FrontRoomsDesktopKeyboardProfile;

    namespace
    {
        Profile::EAction ProfileAction(EAction Action)
        {
            return Action == EAction::EndRun ? Profile::EAction::Restart : Profile::EAction::Zoom;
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

    FKey Key(const APlayerController* Player, EAction Action)
    {
        const auto Current = Profile::Key(Player, ProfileAction(Action));
        return Current.IsValid() ? Current : Default(Action);
    }

    FKey Default(EAction Action) { return Profile::Default(ProfileAction(Action)); }
    FString Label(const FKey& Key) { return Profile::Label(Key); }
    bool CanEdit(const APlayerController& Player) { return Profile::CanEdit(Player); }

    EResult Change(APlayerController& Player, EAction Action, FKey Candidate, bool bSwap)
    {
        const auto Slot = ProfileAction(Action);
        const auto Checked = Profile::Assess(Player, Slot, Candidate);
        // The legacy two-action UI has no label for owners elsewhere on the keyboard.
        if (Checked.Result == Profile::EResult::Taken && Checked.Owner != Profile::EAction::Restart &&
            Checked.Owner != Profile::EAction::Zoom) return EResult::InUse;
        return Result(Profile::Change(Player, Slot, Candidate, bSwap));
    }

    EResult Reset(APlayerController& Player, EAction Action) { return Result(Profile::Reset(Player, ProfileAction(Action))); }

    EResult ResetAll(APlayerController& Player)
    {
        constexpr Profile::EAction Actions[] = {Profile::EAction::Restart, Profile::EAction::Zoom};
        return Result(Profile::ResetActions(Player, MakeArrayView(Actions)));
    }

    bool HasChanges(const APlayerController& Player)
    {
        return Profile::CanEdit(Player) &&
            (Key(&Player, EAction::EndRun) != Default(EAction::EndRun) || Key(&Player, EAction::Zoom) != Default(EAction::Zoom));
    }

    void Restore(APlayerController& Player) { Profile::Restore(Player); }
}
