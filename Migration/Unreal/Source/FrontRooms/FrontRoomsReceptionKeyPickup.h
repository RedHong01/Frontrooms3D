#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsKeyPickup.hpp"

class APlayerController;
class UCameraComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

enum class EFrontRoomsKeyPickupKind : uint8 { Reception, Stair };

// Moves the selected station key's three existing render parts.
class FFrontRoomsKeyPickupPresentation final
{
public:
    bool Begin(USceneComponent* Root, UPrimitiveComponent* UseTarget, APlayerController* Player,
        EFrontRoomsKeyPickupKind Kind);
    bool HasView() const;
    void Place();
    float StepAim(float WorldSeconds, float LookDegrees);
    void Release();

    frontrooms::migration::key_pickup::Clock Clock;

private:
    struct FPart
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FTransform Rest = FTransform::Identity;
    };

    FPart Parts[3];
    TWeakObjectPtr<USceneComponent> Root;
    TWeakObjectPtr<UPrimitiveComponent> UseTarget;
    TWeakObjectPtr<APlayerController> Reader;
    TWeakObjectPtr<UCameraComponent> Camera;
    FTransform RootRest = FTransform::Identity;
    FTransform From = FTransform::Identity;
    frontrooms::migration::key_pickup::AimAssist Aim;
    EFrontRoomsKeyPickupKind Kind = EFrontRoomsKeyPickupKind::Reception;
    bool bHeldLayer = false;
};
