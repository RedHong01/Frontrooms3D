#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsStationBusinessHoursArt
{
    inline constexpr TCHAR EnglishMaterialPath[] =
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PlateBusinessHours.M_Prop_PlateBusinessHours");
    inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/BusinessHours/");

    FSoftObjectPath MaterialPath(FStringView Language);
    FSoftObjectPath TexturePath(FStringView Language, int32 Channel);
    void Apply(UStaticMeshComponent& Plate, FStringView Language);
}
