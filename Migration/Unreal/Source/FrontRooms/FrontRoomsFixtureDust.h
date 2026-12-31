#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsFixtureDust
{
    /** Half the long troffer's lens, north and east. */
    inline const FVector2D LongLensHalfMetres(.56, .27);

    /** Both lenses of a square pair stand for one lamp, so the second one starts its clouds this much further on. */
    inline constexpr int32 SecondLensSeed = 97;

    UStaticMeshComponent* Create(AActor& Owner, USceneComponent& Parent, FVector LensLocal,
        FLinearColor Tint, FVector2D SourceLensMetres, FVector2D LensHalfMetres = LongLensHalfMetres, int32 SeedOffset = 0);
    void Drive(UStaticMeshComponent& Volume, float Level);
#if WITH_EDITOR
    bool Generate();
#endif
}
