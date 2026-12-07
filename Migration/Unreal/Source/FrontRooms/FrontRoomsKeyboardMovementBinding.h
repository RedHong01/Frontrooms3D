#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;

namespace FrontRoomsKeyboardMovementBinding
{
    enum class EDirection : uint8 { Forward, Back, Left, Right };
    enum class EResult : uint8 { Applied, Unchanged, Busy, Fixed, Taken, Unavailable };

    struct FAssessment
    {
        EResult Result;
        EDirection Owner;
    };

    FKey Current(const APlayerController& Player, EDirection Direction);
    FKey Default(EDirection Direction);
    FAssessment Assess(const APlayerController& Player, EDirection Direction, FKey Key);
    EResult Change(APlayerController& Player, EDirection Direction, FKey Key, bool bSwap = false);
    bool CanEdit(const APlayerController& Player);
    bool HasChanges(const APlayerController& Player);
    EResult Reset(APlayerController& Player);
    void Restore(APlayerController& Player);
}
