#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsMapData.hpp"
#include "FrontRoomsWallBasePieces.h"

class AActor;
class UDynamicMeshComponent;
class UMaterialInterface;
class USceneComponent;

namespace FrontRoomsOfficeWallBase
{
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::ZoneTheme;

    struct FTopology
    {
        TFunctionRef<EdgeKind(GridCoord, GridCoord)> Edge;
        TFunctionRef<ZoneTheme(GridCoord)> Theme;
        TFunctionRef<bool(GridCoord)> Special;
    };

    // RawKind is the cache edge before render-only stair/reservation overrides.
    bool IsRenovatedBorder(int32 Seed, GridCoord A, GridCoord B, EdgeKind RawKind,
        const FTopology& Topology, float ProfileShare = .3f);

    struct FOpenCorner
    {
        bool bJamb;
        bool bHasFreePost;
        double HalfX;
        double HalfZ;
    };

    class FBuilder
    {
    public:
        explicit FBuilder(GridCoord InChunkOrigin, bool bInReduced = false)
            : ChunkOrigin(InChunkOrigin), bReduced(bInReduced) {}

        /** Unity lets the board turn the corner into a renovated arch, where nothing takes it over: a stub stays behind in the opening. */
        bool bCapAtRenovatedArch = false;

        void AddEdge(GridCoord A, bool bNorth, EdgeKind Kind, float CentreMetres,
            float WidthMetres, bool bRenovated, const FTopology& Topology);
        static FOpenCorner DescribeOpenCorner(GridCoord Point, const FTopology& Topology);
        void AddPortalPilaster(GridCoord A, bool bNorth, double Back, double Face, double IntoOpening);
        // A free-post base is only valid when the matching authored portal post is built.
        void AddCorner(GridCoord Point, const FTopology& Topology, bool bHasFreePost = false);
        UDynamicMeshComponent* CreateComponent(AActor& Owner, USceneComponent& ChunkRoot,
            UMaterialInterface* Surface = nullptr) const;
        /** The same stretches for FrontRoomsWallBasePieces. */
        TConstArrayView<FrontRoomsWallBasePieces::FRun> GetRuns() const { return Runs; }

    private:
        enum class EEnd : uint8 { Flat, Convex, Cap };
        struct FCorner;
        struct FVertex
        {
            FVector PositionMetres;
            FVector Normal;
            FVector2f SourceUV;
        };

        static FCorner AtCorner(GridCoord Point, const FTopology& Topology);
        static void FaceEnd(const FCorner& Corner, int32 Perpendicular, int32 Continuation,
            double& Inset, EEnd& End);

        FVector LocalPoint(GridCoord Point) const;
        int32 Vertex(FVector PositionMetres, FVector Normal, FVector2f SourceUV);
        void Triangle(int32 A, int32 B, int32 C);
        void Run(FVector Start, FVector End, FVector Outward, EEnd StartEnd, EEnd FinishEnd);

        GridCoord ChunkOrigin;
        bool bReduced;
        TArray<FVertex> Vertices;
        TArray<FrontRoomsWallBasePieces::FRun> Runs;
        TArray<FIntVector> Triangles;
    };
}
