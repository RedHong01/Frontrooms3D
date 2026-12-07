#include "FrontRoomsDesktopUseBinding.h"

#include "FrontRoomsDesktopKeyboardProfile.h"

namespace FrontRoomsDesktopUseBinding
{
    namespace Profile = FrontRoomsDesktopKeyboardProfile;

    FKey Current(const APlayerController& Player) { return Profile::Key(&Player, Profile::EAction::Use); }

    FKey ProjectDefault() { return Profile::Default(Profile::EAction::Use); }

    EResult Change(APlayerController& Player, FKey Candidate)
    {
        switch (Profile::Change(Player, Profile::EAction::Use, Candidate))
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

    void Restore(APlayerController& Player) { Profile::Restore(Player); }
}
