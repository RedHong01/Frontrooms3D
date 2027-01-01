#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsWorldPrompt
{
    /**
     * The line under the crosshair as the player reads it. A stored prompt keeps the English words and the key E, because the
     * language tables are looked up by them. Here the words are translated, and the key or pad button bound now takes E's place.
     * PHONE in front of the words stands for the key that raises the phone.
     */
    FString Display(FStringView Stored, FStringView UseKey, FStringView BackKey, bool bPad, FStringView Language, FStringView PhoneKey = {});
}
