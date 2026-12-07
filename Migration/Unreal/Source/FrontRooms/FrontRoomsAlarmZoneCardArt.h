#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsAlarmZoneCardArt
{
    inline const FName SlotName(TEXT("Alarm_CardFace"));
    inline constexpr TCHAR EnglishMaterialPath[] =
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Alarm_CardFace.M_Alarm_CardFace");
    inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/AlarmZoneCard/");

    FSoftObjectPath MaterialPath(FStringView Language);
    FSoftObjectPath TexturePath(FStringView Language, int32 Channel);
    void Apply(UStaticMeshComponent& Card, FStringView Language);
}
