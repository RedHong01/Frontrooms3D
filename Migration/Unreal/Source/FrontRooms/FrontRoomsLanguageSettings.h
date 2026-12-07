#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

class APlayerController;
class SWidget;

namespace FrontRoomsLanguageSettings
{
    TSharedRef<SWidget> CreateDesktop(APlayerController& Player, TFunction<void(const FString&)> OnChoose, FSimpleDelegate BeforeOpen = {});
    bool DesktopExpanded(const SWidget& Widget);
    bool DesktopHighlightsOtherLanguage(const SWidget& Widget);
    bool CloseDesktop(SWidget& Widget);
    FString PreviewLanguage(const SWidget& Widget);
    float TargetHeight(const SWidget& Widget);
    void SetDividerTick(SWidget& Widget, float Tick, float CardOpacity);
    TSharedRef<SWidget> Create(TFunction<void(const FString&)> OnChoose, TFunction<bool()>* CloseExpanded = nullptr,
        TFunction<float()> HandheldScale = {}, FSimpleDelegate OnOpen = {}, TFunction<FString()>* ReadPreview = nullptr);
}
