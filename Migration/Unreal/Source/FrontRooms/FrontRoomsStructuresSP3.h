#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP3
{
    class FLighting;

    struct FOptions
    {
        bool bV2 = false;
        bool bV4 = false;
        int32 FirstShadowOrdinal = 40;
        bool bComputerRamp = false;
        bool bSplitL = false;
        bool bSpiral = false;
        bool bEasternTrainingBowl = false;
        bool bF7Islands = false;
        bool bSunkenLounge = false;
        bool bFileMezzanine = false;
        bool bF8FlatLid = false;
    };

    struct FLocalProbe
    {
        FBox Influence = FBox(ForceInit);
        FVector Capture = FVector::ZeroVector;
        int32 Resolution = 128;
        double NearClipCm = 10.;
        double FarClipCm = 2000.;
        double InwardBlendCm = 2.;
        int32 Importance = 2;
    };

    struct FPlate
    {
        TArray<TWeakObjectPtr<USceneComponent>> Components;
        TArray<FLocalProbe> LocalProbes;
        int32 RenderedTroffers = 0;
        int32 DirectTroffers = 0;
        int32 RailSpans = 0;
        int32 RampColliders = 0;
        int32 BoxColliders = 0;
        int32 SpiralWalkTriangles = 0;
        int32 MezzanineSpiralWalkTriangles = 0;
        TArray<TWeakObjectPtr<UBoxComponent>> SpiralRelayBlockers;
        FString Error;
        TSharedPtr<FLighting> Lighting;

        void SetSpiralRelayBody(bool bEnabled);
        void Reset(AActor& Owner);
    };

    // The owner/root supply a district-local origin. This preview slice never
    // mounts a map or changes the active game world.
    bool Build(AActor& Owner, USceneComponent& Root, FPlate& Output, FOptions Options = {});
}
