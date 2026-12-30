#pragma once

#include "FrontRoomsPhotometry.h"
#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunEmergency.hpp"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsRunEmergency
{
    using FAlarmPoint = frontrooms::migration::run_rooms::AlarmPoint;
    using FAlarmLayout = frontrooms::migration::run_rooms::PlainAlarmLayout;
    using FAlarm = frontrooms::migration::run_rooms::PlainAlarmRig;
    using FRoomFrame = frontrooms::migration::run_rooms::PlainRoomFrame;

    // Unity URP / UE DX12 neutral receiver calibration. Preserve relative output across cone widths.
    inline constexpr float CandelaPerSourceUnit = FrontRoomsPhotometry::CandelaPerUnityIntensity;

    struct FHead
    {
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Yoke, Lamp, Beam;
        TWeakObjectPtr<UMaterialInstanceDynamic> Lens, BeamRadiance;
        frontrooms::migration::run_rooms::EmergencyHead Source{};
    };

    struct FUnit
    {
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UStaticMeshComponent> Housing, Feed;
        TWeakObjectPtr<UMaterialInstanceDynamic> Pilot;
        TStaticArray<FHead,2> Heads;
        bool bRemote = false;
    };

    class FState
    {
    public:
        bool Build(AActor& Owner, USceneComponent& Parent, const FRoomFrame& Frame,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts);
        void Update(const FAlarmLayout& Layout, const FAlarm& Alarm, const std::optional<FAlarmPoint>& Viewer);
        void Reset() { Units.Reset(); } // Component lifetime is owned by the room's Parts.
        TConstArrayView<FUnit> GetUnits() const { return Units; }

    private:
        TArray<FUnit> Units;
    };
}
