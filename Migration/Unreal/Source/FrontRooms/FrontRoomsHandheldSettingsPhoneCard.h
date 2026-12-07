#pragma once

#include "Delegates/Delegate.h"
#include "FrontRoomsSettingsPhonePreview.h"

namespace FrontRoomsHandheldSettingsPhoneCard
{
    struct FState
    {
        FrontRoomsSettingsPhonePreview::FState Phone;
        int32 ScreenTone = 0;
        bool bInteractive = true;
    };

    // The value uses the preference's type: text percent, screen tone index or 0/1 for the map arrow.
    DECLARE_DELEGATE_OneParam(FOnSelect, int32);

    // Place over the entire phone peek. The title fits beside the handset on all touch layouts.
    TSharedRef<SWidget> Create(APlayerController& Player, TAttribute<TOptional<FState>> State,
        FOnSelect OnSelect, TAttribute<float> Alpha = 1.f);
#if WITH_DEV_AUTOMATION_TESTS
    TOptional<FVector2D> ChoiceCenterForTest(const SWidget& Widget, int32 Value);
#endif
}
