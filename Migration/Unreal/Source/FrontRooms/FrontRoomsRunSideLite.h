#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunDressing.hpp"

class AActor;
class UMaterialInterface;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsRunSideLite
{
    using EPlate = frontrooms::migration::run_rooms::SideDoor::Plate;

    // Kit space in Unreal: +X hinge-to-latch, +Y toward the corridor, +Z up.
    inline const FVector PaneCentre(34., 2.12, 138.43);
    inline constexpr TCHAR PaneTag[] = TEXT("FrontRooms.RunDress.LiteInterior");

    struct FStripLight
    {
        FVector PositionCm;
        FLinearColor LinearSourceIntensity;
    };

    UMaterialInterface* Load(EPlate Plate);
    UStaticMeshComponent* Attach(AActor& Owner, UStaticMeshComponent& Leaf, EPlate Plate,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    float CorridorIrradiance(FVector PositionCm, FVector Outward, FLinearColor Ambient,
        TConstArrayView<FStripLight> Strips);
    void UpdateCorridorLight(TConstArrayView<TWeakObjectPtr<USceneComponent>> Parts, FLinearColor Ambient,
        TConstArrayView<FStripLight> Strips);

#if WITH_EDITOR
    bool Generate();
#endif
}
