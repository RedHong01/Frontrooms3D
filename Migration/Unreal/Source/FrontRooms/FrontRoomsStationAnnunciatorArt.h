#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsStationAnnunciatorArt
{
    inline const FName SlotName(TEXT("Prop_AnnunciatorLabel"));
    inline constexpr TCHAR EnglishMaterialPath[] =
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_AnnunciatorLabel.M_Prop_AnnunciatorLabel");

    FSoftObjectPath MaterialPath(FStringView Language);
    FSoftObjectPath TexturePath(FStringView Language);
    void Apply(UStaticMeshComponent& Panel, FStringView Language);
}
