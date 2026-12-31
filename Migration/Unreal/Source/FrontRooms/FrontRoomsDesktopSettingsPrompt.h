#pragma once

#include "CoreTypes.h"
#include "Misc/Attribute.h"
#include "Templates/SharedPointer.h"

class APlayerController;
class SWidget;

namespace FrontRoomsDesktopSettingsPrompt
{
    enum class ECorner : uint8 { None, EndRun, Resume };
    /** The new screen on its way, then the question whether to keep it. */
    enum class EQuestion : uint8 { None, Changing, Open };

    struct FState
    {
        ECorner Corner = ECorner::None;
        EQuestion Question = EQuestion::None;
        const TCHAR* Confirm = TEXT("CHANGE");
        bool bConfirmEnabled = false;
        bool bCanStep = false;
        bool bCanReset = false;
        bool bBack = false;
        bool bControlBoard = false;
        bool bControlPad = false;
        bool bControlListening = false;
        bool bControlSwap = false;
        bool bControlDefaultsEnabled = false;
        bool bLanguageGrid = false;
        bool bConfirmPreviews = false;
    };

    TSharedRef<SWidget> Create(APlayerController& Player, TAttribute<FState> State, TAttribute<bool> AllowsPreview,
        TAttribute<float> ChromeOpacity);
    bool UsesGamepad(const APlayerController* Player);
    TSharedRef<SWidget> CreatePictureCaption(APlayerController& Player);
    TSharedRef<SWidget> CreatePeek(APlayerController& Player, TAttribute<bool> AllowsChange);
    TSharedRef<SWidget> CreateTab(APlayerController& Player, bool bPrevious);
    float TabWidth(const APlayerController* Player);
}
