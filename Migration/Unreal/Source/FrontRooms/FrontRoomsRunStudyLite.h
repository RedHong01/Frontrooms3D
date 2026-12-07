#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

namespace FrontRoomsRunStudyLite
{
    // The closed RN-F leaf faces the corridor with local +Y. Its hinge and collision
    // remain owned by RunStudy. Local +X travels from the hinge to the latch.
    struct FLite final
    {
        TWeakObjectPtr<UStaticMeshComponent> Glow;
        TWeakObjectPtr<UStaticMeshComponent> Driver;
        TWeakObjectPtr<UMaterialInstanceDynamic> GlowMaterial;

        bool Build(AActor& Owner, USceneComponent& DoorHinge, UStaticMeshComponent& Door);
        void SetGlowScale(float Scale) const;
    };

#if WITH_EDITOR
    bool Generate();
#endif
}
