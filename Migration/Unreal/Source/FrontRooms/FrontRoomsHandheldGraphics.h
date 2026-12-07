#pragma once

#include "CoreMinimal.h"

class APlayerController;
class SWidget;
class UGameUserSettings;

namespace FrontRoomsHandheldGraphics
{
    void Append(APlayerController& Player, UGameUserSettings& Settings, TArray<TSharedRef<SWidget>>& Rows,
        TFunction<bool()>& ChildBack);
}
