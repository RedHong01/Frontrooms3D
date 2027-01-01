#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPlacardPhosphor.hpp"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

namespace FrontRoomsPlacardPhosphor
{
    inline const FName RoomSheet(TEXT("FrontRoomsPlacardRoomSheet"));
    inline const FName LockedSheet(TEXT("FrontRoomsPlacardLockedSheet"));
    inline const FName Emission(TEXT("FrontRoomsPlacardEmission"));
    // The reception's own two sheets, which are printed in the player's language.
    inline const FName RoomPrint(TEXT("FrontRoomsPlacardRoomPrint"));
    inline const FName PhaseZeroPrint(TEXT("FrontRoomsPlacardPhaseZeroPrint"));
    // Their glow leaves the letters dark, so it comes in the same language.
    inline const FName RoomGlow(TEXT("FrontRoomsPlacardRoomGlow"));
    inline const FName PhaseZeroGlow(TEXT("FrontRoomsPlacardPhaseZeroGlow"));

    struct FSample
    {
        bool bBuilt = false;
        frontrooms::migration::ModuleLamp Mode = frontrooms::migration::ModuleLamp::Off;
        float LogicalLevel = 0.f;
    };

    class FState
    {
    public:
        bool Bind(UStaticMeshComponent& Frame, FIntPoint InCell);
        void BindMaterial(UMaterialInstanceDynamic& Instance, FIntPoint InCell);
        void SelectStationSheet(bool bExitLocked);
        void ShowLanguage(FStringView Language);
        void Tick(TFunctionRef<FSample(FIntPoint)> Query, bool bCalm, bool bCaught, float Seconds);
        UMaterialInstanceDynamic* GetMaterial() const { return Material.Get(); }
        FIntPoint GetCell() const { return Cell; }
        float GetShown() const { return Ink.shown; }

    private:
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        FIntPoint Cell = FIntPoint::ZeroValue;
        frontrooms::migration::ModuleLamp Mode = frontrooms::migration::ModuleLamp::Off;
        frontrooms::migration::placard::Phosphor Ink;
        float ModeAge = 0.f;
        FLinearColor Last = FLinearColor::Black;
        bool bFrozen = false;
    };
}
