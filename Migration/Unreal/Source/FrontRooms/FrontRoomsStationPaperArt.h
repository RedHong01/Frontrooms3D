#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsStationPaperArt
{
    inline const FName SlotName(TEXT("Prop_StationPaper"));
    inline constexpr TCHAR EnglishMaterialPath[] =
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StationPaper.M_Prop_StationPaper");
    inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationPaper/");

    FSoftObjectPath MaterialPath(FStringView Language);
    FSoftObjectPath TexturePath(FStringView Language, int32 Channel);
    void Apply(UStaticMeshComponent& Paper, FStringView Language);
}
