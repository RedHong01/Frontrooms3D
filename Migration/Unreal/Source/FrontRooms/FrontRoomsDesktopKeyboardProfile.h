#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "../../../UnrealCore/FrontRoomsControlProfile.hpp"

class APlayerController;

namespace FrontRoomsDesktopKeyboardProfile
{
    using EAction = frontrooms::migration::controls_board::Action;
    using ELock = frontrooms::migration::controls::Lock;

    enum class EResult : uint8 { Applied, Unchanged, Taken, Locked, Fixed, Busy, Unavailable };

    struct FAssessment
    {
        EResult Result;
        EAction Owner;
        ELock Lock = ELock::None;
        FKey BlockedKey;
    };

    FKey Key(const APlayerController* Player, EAction Action);
    FKey Default(EAction Action);
    FString Label(const FKey& Key);
    bool CanEdit(const APlayerController& Player);
    FAssessment Assess(const APlayerController& Player, EAction Action, FKey Candidate);
    EResult Change(APlayerController& Player, EAction Action, FKey Candidate, bool bConfirmSwap = false);
    EResult Reset(APlayerController& Player, EAction Action);
    EResult ResetActions(APlayerController& Player, TConstArrayView<EAction> Actions);
    EResult ResetMovement(APlayerController& Player);
    EResult ResetAll(APlayerController& Player);
    bool HasChanges(const APlayerController& Player);
    bool HasMovementChanges(const APlayerController& Player);
    void Restore(APlayerController& Player);
}
