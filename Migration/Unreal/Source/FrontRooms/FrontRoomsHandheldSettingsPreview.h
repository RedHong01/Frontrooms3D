#pragma once

#include "Delegates/Delegate.h"
#include "Math/Vector2D.h"
#include "Misc/Attribute.h"
#include "Misc/Optional.h"
#include "Templates/SharedPointer.h"

class APlayerController;
class SWidget;
class UGameViewportClient;
class UWorld;

namespace FrontRoomsHandheldSettingsPreview
{
    TSharedRef<SWidget> Create(UGameViewportClient& Client, UWorld& World, TAttribute<bool> Active,
        TAttribute<FVector2D> PointScale, TAttribute<float> HeightInPoints, FSimpleDelegate OnPreview, TAttribute<bool> ShowFrameRate = true);
    TSharedRef<SWidget> CreatePeek(APlayerController& Player);
    TSharedRef<SWidget> CreateMeter(TAttribute<float> PointScale, TSharedPtr<SWidget>* OutFrameTrace = nullptr);
#if WITH_DEV_AUTOMATION_TESTS
    TOptional<double> FrameTraceSampleForTest(const SWidget& Widget, int32 FromNewest);
#endif
}
