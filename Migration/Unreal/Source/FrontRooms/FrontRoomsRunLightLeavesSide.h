#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesSideArt.hpp"

class AActor;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UMaterialInterface;

namespace FrontRoomsRunLightLeavesSide
{
    namespace Source = frontrooms::migration::run_recede::light_leaves::living;

    struct FMaterials
    {
        UMaterialInterface* LowerPaint = nullptr;
        UMaterialInterface* UpperPaint = nullptr;
        UMaterialInterface* Core = nullptr;
        UMaterialInterface* Cavity = nullptr;
        UMaterialInterface* Shadow = nullptr;
    };

    // Mesh-local bounds and the authored transform of this one LOD renderer, in corridor-relative UE centimetres.
    // Include disabled LODs and exclude group/actor aggregate bounds. The original source filters the actual render queue.
    Source::Bounds RendererBounds(const FBox& MeshLocalBounds,const FMatrix& MeshToCorridor,Source::Bounds Properties);

    struct FLayoutStats { int32 Bricks=0,Pins=0,PinnedBricks=0,SupportLinks=0; };
    struct FRenderStats { int32 BricksChanged=0,VisibleBatchesUpdated=0,ShadowBatchesUpdated=0,ShadowBricks=0; };

    class FState final
    {
    public:
        FState();
        ~FState();

        bool Build(AActor& Owner,USceneComponent& Corridor,UStaticMesh& UnitCube,
            TConstArrayView<Source::Bounds> RenderBounds,const FMaterials& Materials);
        // Pass the already separated corridor siding primitives, including visual-only overlays; keep the entrance separate.
        bool Arm(bool bSees,TConstArrayView<UPrimitiveComponent*> StockFinishes);
        void Trip(float FeetMetres,float FrontSpeed,float RestLine,float FinalLine);
        void Tell(float Now,float RoomClock,float LandTime);
        FRenderStats Tick(const Source::SkinFrame& Frame);
        FLayoutStats GetLayout() const;
#if WITH_DEV_AUTOMATION_TESTS
        TOptional<Source::SkinRead> ReadBrickForTest(int32 Index) const;
#endif
        void Calm();
        void Exit();
        // Call before ending play on the owner; the subsequent UObject teardown owns component memory.
        void Reset();

    private:
        struct FScene;
        TUniquePtr<FScene> Scene;
    };
}
