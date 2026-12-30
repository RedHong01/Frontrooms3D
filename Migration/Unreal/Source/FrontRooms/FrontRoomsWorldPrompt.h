#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsWorldPrompt
{
    /**
     * The line under the crosshair as the player reads it. A stored prompt keeps the English words and the key E, because the
     * language tables are looked up by them. Here the words are translated, and the key or pad button bound now takes E's place.
     */
    FString Display(FStringView Stored, FStringView UseKey, FStringView BackKey, bool bPad, FStringView Language);
}
