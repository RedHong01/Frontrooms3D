#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsStationPaperDateGeometry
{
    inline constexpr int32 SegmentsX = 8;
    inline constexpr int32 SegmentsY = 2;
    inline constexpr TCHAR DataFile[] = TEXT("FrontRooms/RuntimeData/StationPaper/date-overlay-geometry.json");

    struct FPaperMount
    {
        const TCHAR* Kit;
        const TCHAR* DateSlot;
        FIntRect DateRect;
        FVector2D PageMillimetres;
    };

    // These are the exact author winners of Unity StationPaper.Lay. The commandlet
    // independently checks all eight station paper kits against every authored field.
    inline const FPaperMount Mounts[] = {
        {TEXT("Kit_Clipboard"), TEXT("dar_date"), FIntRect(3145, 126, 3258, 146), FVector2D(216., 279.)},
        {TEXT("Kit_RegisterBook"), TEXT("register_date"), FIntRect(59, 92, 132, 111), FVector2D(205., 285.)},
        {TEXT("Kit_Clipboard_Wall"), TEXT("sign_out_date"), FIntRect(56, 1128, 134, 1149), FVector2D(216., 279.)}
    };

    FString SourceMeshPath(const TCHAR* Kit);

#if WITH_EDITOR
    // Reads imported LOD0 MeshDescriptions and writes only to the specified output file.
    bool Export(const FString& Output, FString& Error);
#endif
}
