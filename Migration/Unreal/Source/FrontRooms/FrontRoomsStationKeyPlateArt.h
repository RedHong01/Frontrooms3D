#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsStationKeyPlateArt
{
    inline const FName SlotName(TEXT("Prop_StationKeyPlate"));
    inline constexpr TCHAR EnglishMaterialPath[] =
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StationKeyPlate.M_Prop_StationKeyPlate");

    FSoftObjectPath MaterialPath(FStringView Language);
    FSoftObjectPath TexturePath(FStringView Language);
    void Apply(UStaticMeshComponent& Plate, FStringView Language);
}
