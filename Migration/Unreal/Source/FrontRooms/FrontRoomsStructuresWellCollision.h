#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellCollision
{
    struct FParts
    {
        TArray<TObjectPtr<UBoxComponent>> Colliders;
        int32 Flights = 0;
        int32 HallBoxes = 0;
        int32 SpiralRibbonBoxes = 0;
        int32 SpiralWalkTriangles = 0;
        TObjectPtr<UDynamicMeshComponent> SpiralWalk = nullptr;
        TArray<TWeakObjectPtr<UBoxComponent>> SpiralRelayBlockers;

        void SetRelayBody(bool bEnabled);
    };

    void Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
