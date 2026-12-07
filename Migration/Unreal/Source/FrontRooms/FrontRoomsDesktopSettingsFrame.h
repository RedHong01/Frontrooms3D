#pragma once

#include "CoreMinimal.h"
#include "Widgets/Input/SButton.h"

class APlayerController;

namespace FrontRoomsDesktopSettingsFrame
{
    FVector2D LogicalSize(const APlayerController* Player);
    FVector2D ControlBoardArea(const APlayerController* Player);
    float ListWidth(const APlayerController* Player);
    float SlatePaperOpacity(float LinearOpacity);

    TSharedRef<SWidget> MakeTabs(APlayerController& Player, TConstArrayView<FText> Names,
        TAttribute<int32> Selection, TFunction<void(int32)> Pick);

    TSharedRef<SWidget> KeylineButton(TAttribute<FText> Text, FOnClicked Click,
        TAttribute<FText> WidthText = {}, TAttribute<float> WordOpacity = 1.f, bool bFocusable = true,
        TSharedPtr<SButton>* CornerButton = nullptr, FName ButtonTag = NAME_None);

    TSharedRef<SWidget> Make(APlayerController& Player, TAttribute<bool> Controls,
        TSharedRef<SWidget> Tabs, TSharedRef<SWidget> Rows, TSharedRef<SWidget> Footer,
        TSharedPtr<SWidget> RightColumn = {}, TSharedPtr<SWidget> PromptStrip = {},
        TAttribute<bool> TallRightColumn = false);
}
