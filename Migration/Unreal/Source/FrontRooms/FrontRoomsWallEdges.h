#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWallBasePieces.h"
#include "FrontRoomsWallCorners.h"
#include "FrontRoomsWallEdgeMesh.h"

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;

/**
 * Puts the worn edges (FrontRoomsWallEdgeMesh) where FrontRoomsWallCorners closes a corner or the end of a wall. They are drawn only.
 * The place decides how worn one is (UseOf). FrontRooms.WallEdges can overrule it: 0 keeps the plain boxes, 1 to 3 makes all of them
 * light, medium or heavy.
 */
namespace FrontRoomsWallEdges
{
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;
    using FEdgeAt = TFunctionRef<EdgeKind(GridCoord, GridCoord)>;

    /** The edge of every finish, in the order of the shell's skins. Only the first is paper. */
    inline constexpr const TCHAR* Surfaces[] = {TEXT("L0_Wallpaper_Edge"), TEXT("Office_Wall_Edge"), TEXT("Station_Wall_Edge"), TEXT("Run_Wall_Edge")};

    struct FUse
    {
        double Score;
        bool bPassage;      // a door or an opening right beside it, where nothing stays as good as new
    };

    /**
     * How much the walls that meet at a lattice point are brushed and knocked: most beside a door or an opening, more where other ways
     * lead off close by or the passage is narrow, little where there is no way within three metres and plenty of room. Asks for the
     * twelve edges of the four cells round the point and for no other: an edge of a chunk that nobody has met yet settles how hard
     * that chunk will be, and these are the ones the map reads there anyway.
     */
    FUse UseOf(GridCoord Post, FEdgeAt Edge);

    /** Reads the meshes before the first rooms go up. */
    void LoadArt();

    class FBuilder
    {
    public:
        /** Edge has to outlive the builder. */
        FBuilder(int32 Seed, FEdgeAt Edge);

        /** Pieces are what FrontRoomsWallCorners::Close returned for this cell. False: the boxes stay. At is the lattice point in cm. */
        bool AddPost(GridCoord Cell, const FVector& At, TConstArrayView<FrontRoomsWallCorners::FPiece> Pieces);
        /** The four edges of a square column. False: its box stays whole. True: draw Backing(...) and keep the box for collision only. */
        bool AddColumn(GridCoord Cell, const FVector& At, double Width, double Height, int32 Paper);
        /** An opening from the floor to Top, From and To along a wall that starts at Start. A is the wall's lower side. */
        bool AddArch(GridCoord Cell, const FVector& Start, bool bNorth, double From, double To, double Top, int32 PaperA, int32 PaperB);

        /** The feet of the wall ends that wear one finish all round, for skirting or carpet. */
        const TArray<FrontRoomsWallBasePieces::FRun>& Ends(int32 Paper) const { return Feet[Paper]; }

        int32 Num() const { return Groups.Num(); }
        /** Surface gives the material for an index of Surfaces. */
        UInstancedStaticMeshComponent* Create(int32 Index, AActor& Owner, USceneComponent& Root, const FVector& Offset,
            TFunctionRef<UMaterialInterface*(int32)> Surface) const;

    private:
        struct FGroup
        {
            FrontRoomsWallEdgeMesh::EShape Shape;
            FrontRoomsWallEdgeMesh::EFinish Finish;
            int32 Variant;
            int32 Level;
            FIntVector Papers;
            TArray<FTransform> Instances;
        };
        /** 0 to 2 for a place of that use. The dice of the place itself keep one from telling the rule. */
        int32 LevelFor(GridCoord Cell, int32 Number, FUse Use, int32 Paper) const;
        void Add(GridCoord Cell, int32 Number, FrontRoomsWallEdgeMesh::EShape Shape, int32 Level, FIntVector Papers, const FVector& Foot,
            const FVector& X, const FVector& Y, const FVector& Scale);
        void AddUpright(GridCoord Cell, int32 Number, FrontRoomsWallEdgeMesh::EShape Shape, int32 Level, FIntVector Papers, const FVector& Foot,
            const FVector& X, const FVector& Y, double Height);

        TArray<FGroup> Groups;
        TArray<FrontRoomsWallBasePieces::FRun> Feet[UE_ARRAY_COUNT(Surfaces)];
        FEdgeAt Edge;
        int32 Seed;
        int32 Fixed;        // the level that all of them take, or INDEX_NONE
        bool bOn;
    };
}
