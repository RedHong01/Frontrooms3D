#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStructuresSP4BladeField.h"

class AActor;
class UBoxComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP4LaylightLighting { class FState; }

namespace FrontRoomsStructuresSP4
{
    class FLighting;

    struct FScene
    {
        TArray<TWeakObjectPtr<USceneComponent>> Components;
        TSharedPtr<FLighting> Lighting;
        TArray<TWeakObjectPtr<USceneComponent>> StorefrontKitPresentation;
        TWeakObjectPtr<USceneComponent> TodayStorefrontPresentation;
        TWeakObjectPtr<UBoxComponent> StorefrontBarrier;
        FBladeField Blades;
        TArray<TWeakObjectPtr<USceneComponent>> CubicleKitPresentation;
        TWeakObjectPtr<USceneComponent> TodayCubiclePresentation;
        TSharedPtr<FrontRoomsStructuresSP4LaylightLighting::FState> LaylightLighting;
        int32 RampColliders = 0;
        int32 GuardColliders = 0;
        int32 BoxColliders = 0;
        int32 Troffers = 0;
        int32 LandingSpots = 0;
        FString Error;

        void Reset(AActor& Owner);
        void SetAssetsToday(bool bToday);
        void Tick(float DeltaSeconds, FVector ViewEye, bool bCurrent,
            bool bForceCapture, bool bReduceFlashing, bool bGameLampModes);
    };

    // Builds the two original stair enclosures and their adjoining playable plate.
    // The parent owns the district transform, Walker and activation.
    // Lamp ordinal zero is a deterministic isolated scene baseline. The gallery
    // supplies its actual registration order when the whole district is integrated.
    bool Build(AActor& Owner, USceneComponent& Root, FScene& Scene, int32 FirstShadowOrdinal = 0);

    // Complete source plate rooms and their dry passage geometry, preserving both stair lanes.
    bool BuildFullPlate(AActor& Owner, USceneComponent& Root, FScene& Scene, int32 FirstShadowOrdinal = 0);
}
