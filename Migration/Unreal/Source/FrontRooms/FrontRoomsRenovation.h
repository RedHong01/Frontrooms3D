#pragma once

#include "FrontRoomsOfficeWallBase.h"
#include "../../../UnrealCore/FrontRoomsRoomMarkerPlan.hpp"
#include "../../../UnrealCore/FrontRoomsWallFixturePlan.hpp"

class UPrimitiveComponent;
namespace frontrooms::migration { class MapGenerator; }

/**
 * The Office is still being built into Level 0. At a renovated border the wallpaper steps through stripped and primed
 * drywall to fresh paint, the carpet is cut back to the slab, ceiling tiles are out or askew and a few tools stand against
 * the walls. Rules and numbers are those of Unity's FrontRoomsTransitionKit.Renovation.cs; which borders take part is
 * decided by FrontRoomsOfficeWallBase::IsRenovatedBorder. Nothing here changes a zone, an edge, a door or collision.
 * All lengths are Unity metres (X east, Y up, Z north) from the chunk's south-west corner.
 */
namespace FrontRoomsRenovation
{
    using FrontRoomsOfficeWallBase::FTopology;
    using frontrooms::migration::ChunkSnapshot;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::MapGenerator;

    struct FSpan
    {
        float From = 0.f, To = 0.f;
    };

    /** What the dressing asks the map. The functions have to outlive the builder. */
    struct FMap
    {
        const ChunkSnapshot& Chunk;
        MapGenerator& Generator;
        const FTopology& Topology;
        TFunctionRef<float(GridCoord)> Ceiling;
        TFunctionRef<FSpan(GridCoord, bool)> Arch;  // the opening of the arch on a cell's north (true) or east edge
        TFunctionRef<bool(GridCoord)> Reserved;     // cells that another owner builds
    };

    struct FWall
    {
        GridCoord A;
        bool bNorth;
        EdgeKind Kind;
        FSpan Opening;  // along the edge, empty for a plain wall
        float Top;
        float Sill;
        float Height;
    };

    enum class ESlab : uint8 { Carpet, Bare, Ceiling, NewCeiling, Count };

    /** Null for the carpet and the ceiling, which the map brings itself. */
    UMaterialInterface* SlabSurface(ESlab Kind);

    /** Loads every finish and tool now, so that the first border met does not have to wait for them. */
    void LoadArt();

    class FBuilder
    {
    public:
        explicit FBuilder(const FMap& Map, bool bReduced = false);
        ~FBuilder();

        void AddWall(const FWall& Wall);
        /** True at a renovated crossing: the cell's floor and ceiling are then drawn from Slabs and only collide as whole boxes. */
        bool AddCell(GridCoord P, float CeilingMetres);

        /**
         * Whether a new finish lies on this wall, or on a wall right beside this lattice point. An edge of a chunk that nobody has met
         * yet settles how hard that chunk will be, so these ask for no edge that AddWall and FrontRoomsWallCorners do not ask for too.
         */
        bool CoversWall(GridCoord A, bool bNorth) const;
        bool CoversPost(GridCoord Post) const;
        /** Where the floor along the walls so far has lost its carpet, in Unreal centimetres from the chunk's corner. */
        const TArray<FBox2D>& BareFloor() const;

        /** Unit cubes of the crossing cells' floors and ceilings in Unreal space, relative to the chunk. */
        const TArray<FTransform>& Slabs(ESlab Kind) const;

        /** Builds the meshes, on several threads, and returns how many parts there are to create. */
        int32 BuildParts(UMaterialInterface* Paper, UMaterialInterface* Carpet);
        /** Creates one of them; null when its kit is missing. A chunk that is built in steps may pause between two parts. */
        UPrimitiveComponent* CreatePart(int32 Index, AActor& Owner, USceneComponent& ChunkRoot, FVector RelativeOffset);
        /** All parts at once. */
        TArray<UPrimitiveComponent*> CreateComponents(AActor& Owner, USceneComponent& ChunkRoot, FVector RelativeOffset,
            UMaterialInterface* Paper, UMaterialInterface* Carpet);

        std::vector<frontrooms::migration::roomMarkers::Rect> CeilingRows;  // no room marker hangs from these
        std::vector<frontrooms::wallfixture::KeepOut> ToolSpace;            // no wall outlet behind these

    private:
        struct FWork;
        TUniquePtr<FWork> Work;
    };
}
