#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UStaticMeshComponent;

namespace FrontRoomsWaitingPrintArt
{
    namespace NoSmoking
    {
        inline const FName SlotName(TEXT("Prop_SignNoSmoking"));
        inline constexpr TCHAR EnglishMaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_SignNoSmoking.M_Prop_SignNoSmoking");
        inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/SignNoSmoking/");
        FSoftObjectPath MaterialPath(FStringView Language);
        FSoftObjectPath TexturePath(FStringView Language, int32 Channel);
    }

    namespace Magazine
    {
        inline const FName SlotName(TEXT("Prop_MagazineCover"));
        inline constexpr TCHAR EnglishMaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_MagazineCover.M_Prop_MagazineCover");
        inline constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/MagazineCover/");
        FSoftObjectPath MaterialPath(FStringView Language);
        FSoftObjectPath TexturePath(FStringView Language, int32 Channel);
    }

    bool HasPrintedSlot(const UStaticMeshComponent& Part);
    void Apply(UStaticMeshComponent& Part, FStringView Language);
}
