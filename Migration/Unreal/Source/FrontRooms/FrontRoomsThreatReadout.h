#pragma once

#include "Misc/Attribute.h"
#include "Templates/SharedPointer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Containers/UnrealString.h"
#include "Math/Vector.h"

enum class EFrontRoomsRelayRigState : uint8;
#endif

class AFrontRoomsCampaignMode;
class SWidget;

namespace FrontRoomsThreatReadout
{
    TSharedRef<SWidget> Make(AFrontRoomsCampaignMode& Campaign, TAttribute<bool> GameHud);

#if WITH_DEV_AUTOMATION_TESTS
    struct FPaintSample
    {
        uint32 Paint = 0;
        FString StateText, DistanceText;
        FVector Player = FVector::ZeroVector, Relay = FVector::ZeroVector;
        EFrontRoomsRelayRigState State{};
        int32 Tier = 0;

        bool IsDrawn() const { return !StateText.IsEmpty() && !DistanceText.IsEmpty(); }
    };

    const FPaintSample* ReadPaintSample(const SWidget& Widget);
#endif

}
