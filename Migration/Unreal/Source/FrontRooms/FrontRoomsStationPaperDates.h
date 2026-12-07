#pragma once

#include "CoreMinimal.h"
#include "Misc/DateTime.h"

namespace FrontRoomsStationPaperDates
{
    inline constexpr int32 AtlasSize = 4096;
    inline constexpr TCHAR DarToken[] = TEXT("{DAR_DATE}");

    struct FPatch
    {
        FName Slot;
        FIntRect AtlasTexels;
        // Opaque sRGB pixels in top-left row order, matching the imported print atlas.
        TArray<FColor> Pixels;
    };

    struct FRunPrint
    {
        FString Stamp;
        TArray<FPatch> Patches;
    };

    FString DateStamp(FDateTime Clock);
    // The campaign owns one result per run, sharing it across station and floor mounts.
    bool Compose(FDateTime Clock, FRunPrint& Result, FString& Error);
}
