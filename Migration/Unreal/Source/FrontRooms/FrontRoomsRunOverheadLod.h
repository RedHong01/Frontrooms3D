#pragma once

#include "CoreMinimal.h"
#include "InstanceDataTypes.h"
#include "../../../UnrealCore/FrontRoomsRunOverheadLodSources.hpp"
#include "../../../UnrealCore/FrontRoomsRunOverheadLodState.hpp"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UWorld;

namespace FrontRoomsRunOverheadLod
{
    using frontrooms::migration::run_overhead::PartKind;

    struct FState
    {
        // Near already has its authored render settings and original materials. It must still be empty.
        bool Track(UInstancedStaticMeshComponent& Near, const TCHAR* Kit, PartKind Kind,
            TConstArrayView<FTransform> Instances, UMaterialInterface* JunctionIvory,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned);
        void Tick();
        void UpdateForView(const FVector& Eye, float VerticalTan, float LodBias, float Seconds);
        void Reset();

    private:
        struct FLease
        {
            FPrimitiveInstanceId Id;
            int32 Tier = INDEX_NONE;
            bool bFade = false;
            float Split = -1.f;
            frontrooms::migration::run_overhead::LodDrawMode Mode{};
        };

        struct FPlacement
        {
            FTransform Pose;
            frontrooms::migration::run_overhead::LodVisibility State;
            FLease Leases[2];
        };

        struct FGroup
        {
            const frontrooms::migration::run_overhead::LodProfile* Profile = nullptr;
            TWeakObjectPtr<UInstancedStaticMeshComponent> Opaque[3], Fade[3];
            TArray<FPlacement> Placements;
        };

        TArray<FGroup> Groups;
        TOptional<double> LastViewTime;
        static void Present(FGroup&, FPlacement&, const frontrooms::migration::run_overhead::LodDraws&);
    };
}
