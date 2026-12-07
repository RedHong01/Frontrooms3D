#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsRunEmergencyOptics
{
    enum class EOptic : uint8 { GoalCookie, Beam, Soffit, FloodCookie };

    UMaterialInterface* Load(EOptic Optic);
    UStaticMesh* CreateMesh(AActor& Owner, UMaterialInterface& Material, EOptic Optic);
    void SetBeam(UMaterialInstanceDynamic& Material, float Head);

    struct FHalo
    {
        TWeakObjectPtr<UStaticMeshComponent> Component;
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        void Update(float White, float Red) const;
    };

    FHalo AttachHalo(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, UMaterialInterface& Material,
        FVector SoffitPosition, FRotator Rotation, TArray<TWeakObjectPtr<USceneComponent>>& Parts);

#if WITH_EDITOR
    bool Generate();
#endif
}
