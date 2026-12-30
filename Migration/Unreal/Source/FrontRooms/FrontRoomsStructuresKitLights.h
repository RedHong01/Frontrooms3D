#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "../../../UnrealCore/FrontRoomsStructuresKitLights.hpp"

class USpotLightComponent;
class UStaticMeshComponent;
class UWorld;

namespace FrontRoomsStructuresKitLights
{
    namespace Source=frontrooms::migration::kit_lights;
    using FrontRoomsPhotometry::CandelaPerUnityIntensity;

    struct FSlot
    {
        Source::Fixture Fixture;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Body;
        TWeakObjectPtr<UStaticMeshComponent> PrimitiveLens;
        TWeakObjectPtr<UStaticMeshComponent> NearHousing;
        TWeakObjectPtr<UStaticMeshComponent> FarHousing;
        TWeakObjectPtr<UStaticMeshComponent> Soil;
        int32 LensInstance=INDEX_NONE;
    };

    class FState
    {
    public:
        bool Build(UWorld& World,int32 FirstShadowOrdinal=Source::FirstHubOrdinal);
        void Tick(float Seconds,FVector Eye,bool bCurrent,bool bReduceFlashing,TFunctionRef<bool(FVector)> IsLensVisible,
            bool bForceCapture=false,bool bGameModes=true);
        void Reset();

        TConstArrayView<FSlot> GetSlots() const { return Slots; }
        const AActor* GetOwner() const { return Owner.Get(); }

    private:
        TWeakObjectPtr<AActor> Owner;
        TOptional<FrontRoomsStructuresSP3::FLighting> Lighting;
        TArray<FSlot> Slots;
        float HousingDetailBias=1.f;
    };

#if WITH_EDITOR
    bool BakePrimitiveLenses();
#endif
}