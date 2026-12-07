#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsSP5Lights.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;

namespace FrontRoomsStructuresSP5
{
    // Visual and photometric bindings consume the already-authoritative dry
    // state. A lamp never owns, toggles or saves a secondary power switch.
    class FLamps
    {
    public:
        struct FSlot
        {
            frontrooms::migration::sp5_lights::Circuit Circuit;
            TWeakObjectPtr<USpotLightComponent> Light;
            TArray<TWeakObjectPtr<UMaterialInstanceDynamic>,TInlineAllocator<2>> White;
            TWeakObjectPtr<UMaterialInstanceDynamic> Red;
            TWeakObjectPtr<UMaterialInstanceDynamic> Pilot;
            frontrooms::migration::structures_sp3::lighting::Fixture State;
            float PeakIntensity=0.f;
            float LastPower=-1.f;
        };

        bool Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal=40);
        void Reset();
        void Tick(const frontrooms::migration::sp5_dry::State& Run,float DeltaSeconds,
            const FVector& Eye,bool bReduceFlashing,bool bGameModes=true);
        TConstArrayView<FSlot> GetSlots() const { return Slots; }
        const FString& Error() const { return LastError; }

    private:
        TWeakObjectPtr<AActor> Actor;
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<FSlot> Slots;
        FString LastError;
        TOptional<bool> PreviousTrip;
    };
}
