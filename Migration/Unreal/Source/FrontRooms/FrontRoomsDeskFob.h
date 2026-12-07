#pragma once

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// FrontRoomsInteractableKit.SatinNickel and FrontRoomsKeyIdentity.DeskFobST.
namespace FrontRoomsDeskFob
{
    inline const FName TagTransform(TEXT("FrontRoomsKeyTagST"));

    inline void DressKey(UStaticMeshComponent& Key, bool bNickel)
    {
        const int32 Slot = Key.GetMaterialIndex(bNickel ? TEXT("Prop_Aluminium") : TEXT("Prop_Brass"));
        if (Slot == INDEX_NONE) return;
        const TCHAR* SatinPath = bNickel
            ? TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_ChromeSatin.M_Prop_ChromeSatin")
            : TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_BrassSatin.M_Prop_BrassSatin");
        if (auto* Satin = LoadObject<UMaterialInterface>(nullptr, SatinPath)) Key.SetMaterial(Slot, Satin);
    }

    void DressTag(UStaticMeshComponent& Tag);
}
