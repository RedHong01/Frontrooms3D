#pragma once

#include "CoreMinimal.h"

class FJsonObject;

namespace FrontRoomsTitleSquareLamps
{
    /** Marks a baked light, or a lamp row, that belongs to a pair. */
    inline constexpr TCHAR PairField[] = TEXT("squarePair");

    /**
     * The title rooms were baked from their long troffers. This hangs a square pair in place of each one, as the source's rooms do while
     * its square lamps are on. Families without a long troffer stay as they are.
     */
    void Rehang(FJsonObject& Family, TArray<FString>& Meshes, TArray<FString>& Materials);
}
