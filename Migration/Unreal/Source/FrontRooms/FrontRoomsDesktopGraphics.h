#pragma once

#include "CoreMinimal.h"

class SWidget;
class UGameUserSettings;

namespace FrontRoomsDesktopGraphics
{
    void ApplySavedSettings();
    void SampleFrameTiming();
    void AppendQualityRows(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
        TFunctionRef<TSharedRef<SWidget>(const FText&)> Label);
    void AppendPresentationRows(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
        TFunctionRef<TSharedRef<SWidget>(const FText&)> Label);
}
