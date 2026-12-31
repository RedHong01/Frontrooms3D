#pragma once

#include "FrontRoomsOfficeWallBase.h"

class AActor;
class UDynamicMeshComponent;
class UBoxComponent;
class UMaterialInterface;
class USceneComponent;

namespace FrontRoomsTransitionProfile { struct FProfile; }

namespace FrontRoomsOfficePortal
{
    using FrontRoomsOfficeWallBase::FTopology;
    using frontrooms::migration::GridCoord;

    class FBuilder
    {
    public:
        explicit FBuilder(GridCoord InChunkOrigin) : ChunkOrigin(InChunkOrigin) {}

        void AddEdge(GridCoord A, bool bNorth, float HeightMetres, bool bRenovated, const FTopology& Topology,
            FrontRoomsOfficeWallBase::FBuilder& WallBase);
        bool AddCasedArch(GridCoord A, bool bNorth, float LeftMetres, float RightMetres, float HeadMetres,
            bool bRenovated, const FTopology& Topology);
        // The source reserves this inset for visible wall slabs; the physical aperture stays at its original span.
        static constexpr double CasedArchBackingInsetCm = 1.2;
        // Replaces the direct wall-base corner call so a lattice point contributes its cove only once.
        void AddCorner(GridCoord Point, const FTopology& Topology, TFunctionRef<float(GridCoord)> CeilingMetres,
            FrontRoomsOfficeWallBase::FBuilder& WallBase, bool bExistingSolidColumn = false);
        TArray<UDynamicMeshComponent*> CreateComponents(AActor& Owner, USceneComponent& ChunkRoot,
            FVector RelativeOffset, UMaterialInterface* OfficeWall = nullptr) const;
        TArray<UBoxComponent*> CreateFreePostCollision(AActor& Owner, USceneComponent& ChunkRoot,
            FVector RelativeOffset) const;

    private:
        enum class ESurface : uint8 { OfficeWall, Primer, SteelAngle, AluminiumSatin, Galvanised, Compound, Count };

        struct FVertex
        {
            FVector Position;
            FVector Normal;
            FVector2f UV;
        };

        struct FBatch
        {
            TArray<FVertex> Vertices;
            TArray<FIntVector> Triangles;

            int32 Add(FVector Position, FVector Normal, FVector2f UV);
            void Triangle(int32 A, int32 B, int32 C);
            void Quad(FVector A, FVector B, FVector C, FVector D, FVector Normal);
            TArray<FBatch> Islands() const;
        };

        static void Sweep(FBatch& Batch, TConstArrayView<FVector> Path, FVector Axis, FVector Outward,
            const FrontRoomsTransitionProfile::FProfile& Profile, bool bCap = false);
        FVector Local(GridCoord Point) const;
        FBatch& Batch(ESurface Surface) { return Batches[static_cast<uint8>(Surface)]; }

        struct FPostCollision { FVector Centre, Extents; };
        TArray<FPostCollision> FreePostCollision;
        GridCoord ChunkOrigin;
        FBatch Batches[static_cast<uint8>(ESurface::Count)];
    };
}
