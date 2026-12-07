#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRunArtMaterials.h"
#include "FrontRoomsRunEmergency.h"
#include "FrontRoomsRunEmergencyOptics.h"
#include "FrontRoomsRunOverheadLod.h"
#include "FrontRoomsRunSideLock.h"
#include "../../../UnrealCore/FrontRoomsRunLights.hpp"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsRunArt
{
    struct FRoom
    {
        ~FRoom() { Clear(); }
        bool Build(AActor& Owner, USceneComponent& Parent, const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
            int32 GoalLatchSide);
        void Clear();
        void Update(const FTransform& MapTransform, const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
            const frontrooms::migration::run_rooms::PlainAlarmRig& Alarm, const std::optional<frontrooms::migration::run_rooms::AlarmPoint>& Viewer,
            float WorldClock, float DeltaSeconds, bool bReduceFlashing);
        void Warn(int32 Stage, bool bReduceFlashing) { Armed.Warn(Stage, bReduceFlashing); }
        bool IsBuilt() const { return Strips.Num() > 0; }
        int32 StripCount() const { return Strips.Num(); }
        int32 TellCount() const { return Tells.Num(); }
        TArray<FFrontRoomsRunSideLock> SideLocks;

    private:
        struct FStrip
        {
            TWeakObjectPtr<USpotLightComponent> Light;
            TWeakObjectPtr<UMaterialInstanceDynamic> White, Red;
            FrontRoomsRunEmergencyOptics::FHalo Halo;
        };

        struct FTell
        {
            TWeakObjectPtr<UStaticMeshComponent> Model;
            TWeakObjectPtr<UMaterialInstanceDynamic> Led;
            int32 Phase = 0;
            bool bDetector = false;
            float LastLevel = -1.f;
            TWeakObjectPtr<UStaticMesh> Lods[3];
        };

        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<FStrip> Strips;
        TArray<FTell> Tells;
        FString CardPrintLanguage;
        FrontRoomsRunEmergency::FState Emergency;
        FrontRoomsRunOverheadLod::FState OverheadLod;
        frontrooms::migration::run_rooms::PlainStripTimers Armed;
    };
}
