#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsRunEndDreamRunGeometry.hpp"

class UBoxComponent;
class UDynamicMeshComponent;
class UMaterialInterface;
class USceneComponent;

// Opt-in SP7 #5 pallet mesh and its independent sliding-height collision slab.
namespace FrontRoomsRunDreamRun
{
    namespace Source = frontrooms::migration::dream_run;

    struct FDeck
    {
        bool Build(USceneComponent& Corridor, TConstArrayView<UMaterialInterface*> Finishes);
        void Update(const Source::Cycle& Cycle, float Clock, bool bReduced, bool bForce = false);
        void Reset();
        const UDynamicMeshComponent* GetPallets() const;
        const UBoxComponent* GetCollision() const;

    private:
        Source::Pallets Pallets;
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        TWeakObjectPtr<UBoxComponent> Top;
        float LastLift = -1.f;
        bool bLastReduced = false;
        Source::Belt LastState = Source::Belt::Locked;
    };
}
