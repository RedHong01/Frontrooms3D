#pragma once

#include "InputCoreTypes.h"

class APlayerController;

namespace FrontRoomsDesktopKeyboardActionBinding
{
    enum class EAction : uint8 { EndRun, Zoom };
    enum class EResult : uint8 { Applied, Unchanged, Busy, Fixed, Taken, InUse, Unavailable };

    FKey Key(const APlayerController* Player, EAction Action);
    FKey Default(EAction Action);
    FString Label(const FKey& Key);
    bool CanEdit(const APlayerController& Player);
    EResult Change(APlayerController& Player, EAction Action, FKey Candidate, bool bSwap = false);
    EResult Reset(APlayerController& Player, EAction Action);
    EResult ResetAll(APlayerController& Player);
    bool HasChanges(const APlayerController& Player);
    void Restore(APlayerController& Player);
}
