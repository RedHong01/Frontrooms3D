#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"

class UInstancedStaticMeshComponent;
class USpotLightComponent;

namespace FrontRoomsStructuresSP3
{
    class FLighting
    {
        using FSpec = frontrooms::migration::structures_sp3::lighting::Spec;

        struct FBound
        {
            frontrooms::migration::structures_sp3::lighting::Fixture State;
            TWeakObjectPtr<USpotLightComponent> Light;
            TWeakObjectPtr<UInstancedStaticMeshComponent> Lens;
            int32 LensIndex = INDEX_NONE;
            float PeakIntensity = 0.f;
            FLinearColor LensDrive = FLinearColor::Black;
        };

        TArray<FBound> Lamps;
        frontrooms::migration::structures_sp3::lighting::Clock Clock;
        int32 NextShadowOrdinal;
        frontrooms::migration::structures_sp3::lighting::Position SourceSite;
        int32 SourceDistrict;
        bool bPreviousForced = false;
        bool bPreviousCurrent = false;
        bool bHasTicked = false;

    public:
        // Normal initial visit is after the hub's 8 × 5 lamps. Other Scene4
        // visit orders can supply their real first-build ordinal.
        explicit FLighting(int32 FirstShadowOrdinal,
            frontrooms::migration::structures_sp3::lighting::Position SourceSite={-384.f,0.f,-768.f},
            int32 SourceDistrict=3);
        void Add(USpotLightComponent& Light, FVector SourceLocal, FSpec Spec,
            UInstancedStaticMeshComponent* Lens = nullptr, int32 LensIndex = INDEX_NONE, const FLinearColor* LensDrive = nullptr);
        void Tick(float Seconds, FVector Eye, bool bCurrent, bool bForceCapture, bool bReduceFlashing,
            bool bGameModes, TFunctionRef<bool(FVector)> IsLensVisible);

        void SkipShadowOrdinals(int32 Count) { NextShadowOrdinal += Count; }
        int32 Num() const { return Lamps.Num(); }
    };
}
