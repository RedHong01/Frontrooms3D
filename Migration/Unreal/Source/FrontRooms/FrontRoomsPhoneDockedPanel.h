#pragma once

#include "FrontRoomsPhoneLcdOptics.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

namespace FrontRoomsPhoneDockedPanel
{
    UMaterialInterface* Load();
    UMaterialInterface* LoadRegisteredLayer();
    UMaterialInterface* LoadSettingsPreview();
    uint8 StripMarket(FStringView Language);
    TArray<uint8> DockedStrip(const FFrontRoomsPhoneLcdFrame& Frame);

    class FState
    {
    public:
        bool Present(UStaticMeshComponent& Handset, const FFrontRoomsPhoneLcdFrame& Frame, bool bEffectsOff);

    private:
        TWeakObjectPtr<UMaterialInstanceDynamic> Surface;
        TOptional<FrontRoomsPhoneLcdOptics::FDockCharge> LastCharge;
        FString LastDate;
        uint8 LastMarket = MAX_uint8;
        int32 LastSegments = INDEX_NONE;
        bool bLastBattery = false;
        bool bUnavailable = false;
    };

#if WITH_EDITOR
    bool Generate();
    bool GenerateSettingsPreview();
#endif
}
