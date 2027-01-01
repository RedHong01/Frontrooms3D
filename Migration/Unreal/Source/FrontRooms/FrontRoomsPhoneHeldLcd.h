#pragma once

#include "FrontRoomsPhoneVisuals.h"

class UMaterialInstanceDynamic;

namespace FrontRoomsPhoneHeldLcd
{
    /** 0 for a clear dot, 255 for ink and PatternDot for a walked room's fill, which the glass inks as well. */
    TArray<uint8> DrawMask(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records);
    constexpr uint8 PatternDot = 128;

    /** The map of this frame on dots of its own: where it stands on the glass and its stamps. No view while nothing of the floor is known. */
    frontrooms::migration::phone_map::Drawn DrawMap(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords& Records,
        frontrooms::migration::phone_map::Dots& Dots);
    /** Where it stands alone, without drawing it. */
    std::optional<frontrooms::migration::phone_map::View> StandMap(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords& Records);
    /** Whether the map's legend stands on this frame: it gives way where the map would keep less than three cells. */
    bool HasMapLegend(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords& Records);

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
