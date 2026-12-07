#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesLivingHead.hpp"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsRunLightLeavesLiving
{
    class FState final
    {
    public:
        bool Begin(AActor& Owner,USceneComponent& Root,float Time,float Distance,bool bReduced);
        bool Tick(float Now,float Delta,float Line,float Acceleration,bool bReduced);
        void Calm(float Now);
        void Reset();
        bool IsVisible() const { return Head.Visible(); }
        int32 GetBlockCount() const { return Blocks.Num(); }
        const UDynamicMeshComponent* GetBrick(int32 Index) const
        { return Blocks.IsValidIndex(Index) ? Blocks[Index].Get() : nullptr; }

    private:
        frontrooms::migration::run_recede::light_leaves::living::Head Head;
        TArray<TWeakObjectPtr<UDynamicMeshComponent>> Blocks;
        bool bBuildFailed=false;
        bool Build(AActor& Owner,USceneComponent& Root);
    };
}
