#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

namespace FrontRoomsStructuresSP4
{
    struct FBladeField
    {
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<TWeakObjectPtr<USceneComponent>> KitPresentation;
        TWeakObjectPtr<USceneComponent> TodayPresentation;
        int32 ScreenCount=0;
        int32 ColliderCount=0;
        FString Error;

        void Reset(AActor& Owner);
        void SetAssetsToday(bool bToday);
    };

    // The original E5b placement family is separate from the dry plate.
    // The caller owns the district's local origin and lifetime.
    bool MountBladeField(AActor& Owner,USceneComponent& Root,FBladeField& Field);
    bool MountBladeToday(AActor& Owner,USceneComponent& Root,FBladeField& Field);
    USceneComponent* MountCubicleToday(AActor& Owner,USceneComponent& Root,FString& Error);
    void SetPanelAssetsToday(USceneComponent* Today,TConstArrayView<TWeakObjectPtr<USceneComponent>> Kits,bool bToday);
}
