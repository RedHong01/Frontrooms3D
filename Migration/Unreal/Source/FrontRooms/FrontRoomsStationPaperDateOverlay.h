#pragma once

#include "CoreMinimal.h"

class USceneComponent;
struct FFrontRoomsStationEnvironment;

namespace FrontRoomsStationPaperDates { struct FRunPrint; }

namespace FrontRoomsStationPaperDateOverlay
{
    inline constexpr TCHAR MaterialPath[] =
        TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationPaper/Dates/M_StationPaperDateOverlay.M_StationPaperDateOverlay");
    inline const FName TextureParameter(TEXT("StationPaperDateAlbedo"));
    inline const FName ComponentTag(TEXT("FrontRooms.Station.PaperDateOverlay"));

    // Consumes the baked projections for the accepted LOD0 meshes and an already
    // frozen campaign date. The station owns and retires all attached overlays.
    void Mount(FFrontRoomsStationEnvironment& Station, const FrontRoomsStationPaperDates::FRunPrint& Print);
    void RefreshVisibility(const FFrontRoomsStationEnvironment& Station);

#if WITH_EDITOR
    bool BakeMaterial(FString& Error);
#endif
}
