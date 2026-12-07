#pragma once

#include "CoreMinimal.h"

class AActor;
class UCapsuleComponent;
class USphereComponent;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellRelayWitness
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        TWeakObjectPtr<UCapsuleComponent> Body;
        TWeakObjectPtr<USphereComponent> Head;
        FString Error;
    };

    // Mount the original static F1 sightline witness on the SP2 district root.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);

    // Relocate the same Unity Body and Head with their original colliders.
    // Feet and FacingPoint are district-local Unreal centimetres.
    bool BuildStandIn(AActor& Owner, USceneComponent& Root, FVector Feet, FVector FacingPoint, FParts& Out);
}
