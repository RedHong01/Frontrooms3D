#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "FrontRoomsSettingsPhonePreview.h"

class APlayerController;
class SWidget;

namespace FrontRoomsHandheldSettingsFrame
{
    struct FFrame
    {
        TSharedPtr<SWidget> Body, Sheet, Header, Actions, Prompt;
        TFunction<void(float)> SetPhoneColumnOpacity;
    };

    bool WantsHandheldPreview(const APlayerController& Player);

    struct FPreviews
    {
        TAttribute<TOptional<FrontRoomsSettingsPhonePreview::FState>> Phone;
        TAttribute<FString> Language;
    };

    FFrame Make(APlayerController& Player, const TSharedRef<SWidget>& Rows, TFunction<int32()> ReadTab,
        TFunction<void(int32)> SelectTab, FSimpleDelegate EndRun, FSimpleDelegate Resume,
        FSimpleDelegate OnPreview = FSimpleDelegate(), FPreviews Previews = {});
}
