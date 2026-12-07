#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesBody.hpp"

class AActor;
class USceneComponent;
class UInstancedStaticMeshComponent;

namespace FrontRoomsRunLightLeavesBody
{
    class FState final
    {
    public:
        bool Build(AActor& Owner,USceneComponent& Root);
        void Reset(float Line);
        bool Begin(float Time,float Rest,float Final,bool bBreath,bool bHaul);
        void HaulBrake(float Time,float Line,float PreviousSeat,float Final);
        void HaulDone(float Time);
        bool Tick(float Time,float Line,bool bReduce);
        bool IsVisible() const { return Cloud.Visible(); }
        int32 GetBlockCount() const;
        TOptional<FTransform> GetPose(int32 Index) const;

    private:
        using FCloud=frontrooms::migration::run_recede::light_leaves::body::Cloud;
        FCloud Cloud;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Panels[2];
        TArray<FTransform> Poses[2];
        struct FKey{int32 Group,Index;};
        TArray<FKey> Keys;
    };
}
