#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UMaterialInterface;
class UStaticMeshComponent;

namespace FrontRoomsSafetyPlacardArt
{
    namespace StairRescue
    {
        inline constexpr TCHAR EnglishMaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Stair_RescueFace.M_Stair_RescueFace");
        inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StairRescueFace/");
        FSoftObjectPath MaterialPath(FStringView Language);
        FSoftObjectPath TexturePath(FStringView Language, int32 Channel);

        // Supply this base to the existing rescue face before configuring its emergency circuit.
        UMaterialInterface* Load(FStringView Language);
    }

    namespace AlarmDoor
    {
        inline const FName SlotName(TEXT("Alarm_DoorPlacard"));
        inline constexpr TCHAR EnglishMaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Alarm_DoorPlacard.M_Alarm_DoorPlacard");
        inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/AlarmDoorPlacard/");
        FSoftObjectPath MaterialPath(FStringView Language);
        FSoftObjectPath TexturePath(FStringView Language, int32 Channel);

        // Use on the two mounted source signs and on locale/LOD refresh.
        void Apply(UStaticMeshComponent& Placard, FStringView Language);
    }
}
