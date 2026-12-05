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

    inline void DressTag(UStaticMeshComponent& Tag)
    {
        int32 Slot = Tag.GetMaterialIndex(TEXT("Prop_KeyTagNo"));
        if (Slot == INDEX_NONE) Slot = Tag.GetMaterialIndex(TEXT("Prop_Paper"));
        if (Slot == INDEX_NONE) return;
        auto* Print = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_KeyTagNo.M_Prop_KeyTagNo"));
        if (Print)
            if (auto* Instance = Tag.CreateDynamicMaterialInstance(Slot, Print))
                Instance->SetVectorParameterValue(TagTransform, FLinearColor(1.f, 1.f, .9f, -.85f));
    }
}
