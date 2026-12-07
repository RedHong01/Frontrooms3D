#pragma once

#include "InputCoreTypes.h"

class APlayerController;

namespace FrontRoomsDesktopPadBinding
{
    enum class EAction : uint8 { Use, Back };

    FKey Key(const APlayerController* Player, EAction Action);
    FKey Default(EAction Action);
    bool CanSwap(const APlayerController& Player);
    bool SetSwapped(APlayerController& Player, bool bSwapped);
    void Restore(APlayerController& Player);
}
