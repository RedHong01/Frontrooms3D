#pragma once

#include "Delegates/Delegate.h"
#include "Misc/Attribute.h"
#include "Templates/SharedPointer.h"

class APlayerController;
class SWidget;
class UGameViewportClient;
class UObject;
class UWorld;

namespace FrontRoomsDesktopSettingsPreview
{
    TSharedRef<SWidget> Create(UGameViewportClient& Client, UWorld& World, APlayerController& Player, TAttribute<bool> GraphicsActive,
        FSimpleDelegate OnPreview, TAttribute<bool> ShowFrameRate = true);
    TSharedRef<SWidget> CreatePeek(TAttribute<bool> ShowFrameRate = true);

#if WITH_DEV_AUTOMATION_TESTS
    UObject* LiveCameraResourceForTest(const SWidget& Preview);
#endif
}
