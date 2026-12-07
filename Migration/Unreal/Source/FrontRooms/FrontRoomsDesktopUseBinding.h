#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;

namespace FrontRoomsDesktopUseBinding
{
    enum class EResult : uint8 { Applied, Unchanged, Busy, Fixed, Taken, Unavailable };

    FKey Current(const APlayerController& Player);
    FKey ProjectDefault();
    EResult Change(APlayerController& Player, FKey Candidate);
    void Restore(APlayerController& Player);
}
