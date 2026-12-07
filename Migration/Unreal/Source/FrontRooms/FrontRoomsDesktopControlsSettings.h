#pragma once

#include "CoreMinimal.h"

class APlayerController;
class SWidget;

namespace FrontRoomsDesktopControlsSettings
{
    struct FPages
    {
        TArray<TSharedRef<SWidget>, TInlineAllocator<2>> Rows;
        TFunction<bool(bool)> HasOpenBoard;
    };

    FPages Make(APlayerController& Player, bool bTapToBreak, bool bBodyDoors);
}
