#pragma once

#include "FrontRoomsPhoneLcdOptics.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

namespace FrontRoomsPhoneDockedPanel
{
    UMaterialInterface* Load();
    UMaterialInterface* LoadRegisteredLayer();
    TArray<uint8> DockedStrip(const FFrontRoomsPhoneLcdFrame& Frame);

    class FState
    {
    public:
        bool Present(UStaticMeshComponent& Handset, const FFrontRoomsPhoneLcdFrame& Frame);

    private:
        TWeakObjectPtr<UMaterialInstanceDynamic> Surface;
        TOptional<FrontRoomsPhoneLcdOptics::FDockCharge> LastCharge;
        FString LastDate;
        int32 LastSegments = INDEX_NONE;
        bool bLastBattery = false;
        bool bUnavailable = false;
    };

#if WITH_EDITOR
    bool Generate();
#endif
}
