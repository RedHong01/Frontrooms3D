#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsFixtureDust
{
    UStaticMeshComponent* Create(AActor& Owner, USceneComponent& Parent, FVector LensLocal,
        FLinearColor Tint, FVector2D SourceLensMetres);
    void Drive(UStaticMeshComponent& Volume, float Level);
#if WITH_EDITOR
    bool Generate();
#endif
}
