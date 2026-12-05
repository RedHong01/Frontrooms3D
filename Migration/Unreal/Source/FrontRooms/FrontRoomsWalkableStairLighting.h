#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;

struct FFrontRoomsWalkableStairLighting
{
    bool Build(AActor& Owner, USceneComponent& Shell, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    bool BuildVestibule(AActor& Owner, USceneComponent& Shell, float CeilingCm, float InnerCm,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    void SetLevel(float Level) const;
    void Reset();

#if WITH_EDITOR
    static bool HasMaterialSources();
    static bool GenerateMaterials();
#endif

private:
    struct FEmitter
    {
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        FLinearColor Peak;
        bool bMainsPilot = false;
    };

    struct FWrapMount
    {
        FName Tag;
        FTransform Pose;
        FRotator Aim;
        float RangeCm;
        float LensGain;
    };
    bool MountWrap(AActor& Owner, USceneComponent& Shell, TArray<TWeakObjectPtr<USceneComponent>>& Parts,
        const FWrapMount& Mount);
    bool MountEmergency(AActor& Owner, USceneComponent& Shell, TArray<TWeakObjectPtr<USceneComponent>>& Parts,
        const FTransform& CabinetPose, TConstArrayView<FVector> AimPoints, float CeilingCm);
    TArray<TWeakObjectPtr<USpotLightComponent>, TInlineAllocator<6>> Spots;
    TArray<FEmitter, TInlineAllocator<5>> Emitters;
};
