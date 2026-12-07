#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

class APlayerController;
class SWidget;

namespace FrontRoomsDesktopControlsSettings
{
    struct FPages
    {
        TArray<TSharedRef<SWidget>, TInlineAllocator<2>> Rows;
        TFunction<bool(bool)> HasOpenBoard;
    };

    enum class EExternalDevice : uint8 { None, Keyboard, Controller };
    struct FHandheldKey
    {
        FText Name;
        FText Value;
        TSharedPtr<SWidget> Editor;
    };
    struct FHandheldExternal
    {
        TArray<FHandheldKey, TInlineAllocator<9>> Keys;
        TSharedPtr<SWidget> Controller;
        TFunction<bool()> CloseController;
        TFunction<bool()> Capturing;
        EExternalDevice First = EExternalDevice::None;
        FText KeyboardHeading;
        FText ControllerHeading;
    };
    FHandheldExternal MakeHandheld(APlayerController& Player, TAttribute<float> PointScale,
        TAttribute<bool> TapToBreak, bool bBodyDoors, FSimpleDelegate BeforeOpen = {});

    FPages Make(APlayerController& Player, TAttribute<bool> TapToBreak, bool bBodyDoors, FSimpleDelegate BeforeOpen = {});
    enum class EPrompt { Closed, Board, Listening, Swap };
    struct FDefaultsState
    {
        bool bEnabled = false;
        bool bConfirming = false;
    };
    EPrompt Prompt(const SWidget& Row);
    bool IsControllerBoard(const SWidget& Row);
    FDefaultsState Defaults(const SWidget& Row);
    void PressDefaults(SWidget& Row);
    FString UseLabel(const APlayerController* Player);
    FString PhoneLabel(const APlayerController* Player);
    float TargetHeight(const SWidget& Row);
    void HoldForDeparture(SWidget& Row);
    void SetDividerTick(SWidget& Row, float Tick, float CardOpacity);
}
