#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsPhoneText
{
    bool IsTakeChargerPrompt(const FText& Prompt);
    FString Language();
    /** The game language for a device language tag such as "zh-TW"; English when the game does not have it. */
    FString FromDevice(FStringView Tag);
    FString Translate(FStringView English, FStringView Language);
    FString Format(FStringView English, FStringView Value, FStringView Language);
    FString FloorLabel(int32 Floor, FStringView Language);
}
