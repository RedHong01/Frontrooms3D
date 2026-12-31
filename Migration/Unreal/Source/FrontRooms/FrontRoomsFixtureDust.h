#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsFixtureDust
{
    /** Half the long troffer's lens, north and east. */
    inline const FVector2D LongLensHalfMetres(.56, .27);

    UStaticMeshComponent* Create(AActor& Owner, USceneComponent& Parent, FVector LensLocal,
        FLinearColor Tint, FVector2D SourceLensMetres, FVector2D LensHalfMetres = LongLensHalfMetres);
    void Drive(UStaticMeshComponent& Volume, float Level);
#if WITH_EDITOR
    bool Generate();
#endif
}
