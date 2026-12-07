#pragma once

#include "FrontRoomsPhoneVisuals.h"

class UMaterialInstanceDynamic;

namespace FrontRoomsPhoneHeldLcd
{
    TArray<uint8> DrawMask(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records);

    class FState
    {
    public:
        bool Present(UStaticMeshComponent& Handset, const FFrontRoomsPhoneLcdFrame& Frame, bool bReduceEffects,
                     TFunctionRef<TArray<uint8>()> RenderMask);
        void ApplyRegisteredLayer(UMaterialInstanceDynamic* Layer, float Weight = 1.f);
        UMaterialInstanceDynamic* GetPanel() const { return Panel.Get(); }

    private:
        struct FStripKey
        {
            int32 Date = 0;
            int32 Segments = 0;
            FString WrongDate;
            uint8 Market = 0;
            bool bDrawBattery = true;
            bool bBlank = false;
            bool operator==(const FStripKey&) const = default;
        };

        TWeakObjectPtr<UMaterialInstanceDynamic> Panel;
        TWeakObjectPtr<UTexture2D> DotTexture;
        TOptional<FFrontRoomsPhoneLcdFrame> LastMask;
        TOptional<FStripKey> LastStrip;
        bool bUnavailable = false;
    };
}
