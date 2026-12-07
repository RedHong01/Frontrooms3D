#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace frontrooms::migration::run_recede::look_back { class Motion; }

namespace FrontRoomsRunLookBackHardware
{
    class FSweeps final
    {
    public:
        bool Build(AActor& Owner, USceneComponent& Head);
        void Apply(const frontrooms::migration::run_recede::look_back::Motion& Motion) const;
        UStaticMeshComponent* GetSide(int32 Index) const { return Sides[Index].Get(); }
        UStaticMeshComponent* GetTop() const { return Top.Get(); }

    private:
        TWeakObjectPtr<UStaticMeshComponent> Sides[2];
        TWeakObjectPtr<UStaticMeshComponent> Top;
    };

    UStaticMeshComponent* MountPanicBar(AActor& Owner, USceneComponent& GoalHinge);
    void SetPanicBarLift(UStaticMeshComponent& Bar, float LiftMetres);

#if WITH_EDITOR
    bool GenerateMaterials();
#endif
}
