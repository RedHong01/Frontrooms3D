#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

namespace FrontRoomsRunLightLeavesVisuals
{
    using FGroups = TMap<int32,TArray<TWeakObjectPtr<UStaticMeshComponent>>>;
    bool BuildRails(AActor& Owner,USceneComponent& Root,TArray<TWeakObjectPtr<UStaticMeshComponent>>& Rails);
    bool BuildAnchors(AActor& Owner,USceneComponent& Root,FGroups& Ghosts,FGroups& Magnets);
    UMaterialInstanceDynamic* BindLamp(UStaticMeshComponent& Component,bool bRed);
    extern const FName DriveName;

#if WITH_EDITOR
    bool BakeMaterials();
#endif
}
