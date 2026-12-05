#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStationEntranceArt.h"
#include "../../../UnrealCore/FrontRoomsStationRoomTrim.hpp"

class AActor;
class UMaterialInterface;
class USceneComponent;

namespace FrontRoomsStationRoomTrim
{
    using FLiner = frontrooms::station_room_trim::Liner;

    struct FEntranceArt
    {
        frontrooms::station_room_trim::Entrance Dimensions{};
        UMaterialInterface* Leaf = nullptr;
        UMaterialInterface* Trim = nullptr;
    };

    class FPhases
    {
    public:
        void Mount(AActor& Owner, USceneComponent& Root, const frontrooms::station_room_trim::Room& Room,
            const FLiner& Liner, UMaterialInterface* Wall, const FEntranceArt& Entrance, bool bStartWithLiner,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned);
        void ReturnToDataWall();
        bool IsLinerActive() const { return bLinerActive; }
        FrontRoomsStationEntranceArt::FState& GetEntranceDress() { return EntranceDress; }
        const FrontRoomsStationEntranceArt::FState& GetEntranceDress() const { return EntranceDress; }

    private:
        TArray<TWeakObjectPtr<USceneComponent>> LinerParts;
        TArray<TWeakObjectPtr<USceneComponent>> DataParts;
        TArray<TWeakObjectPtr<USceneComponent>> BasicEntranceParts;
        FrontRoomsStationEntranceArt::FState EntranceDress;
        bool bLinerActive = false;
    };
}
