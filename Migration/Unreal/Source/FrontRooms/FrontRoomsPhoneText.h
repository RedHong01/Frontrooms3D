#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsPhoneText
{
    bool IsTakeChargerPrompt(const FText& Prompt);
    FString Language();
    FString Translate(FStringView English, FStringView Language);
    FString Format(FStringView English, FStringView Value, FStringView Language);
    FString FloorLabel(int32 Floor, FStringView Language);
}
