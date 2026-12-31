#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWallCorners.h"

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;

/**
 * A prototype for the owner to judge, off unless the game starts with -shellRelief. The shell's boxes, colliders and
 * papers stay as they are. On top of them it draws
 *  - the bars of the ceiling grid, which the surface only paints: one 3 m cell of five 0.6 m tiles, open where a lamp
 *    brings its own frame, so that one long lamp or two square ones fit;
 *  - rounded wall edges: outside corners, wall ends, columns and plain arches.
 * The surfaces are laid out in world metres, so the pattern runs on over both.
 * -shellReliefRadius=<mm> sets the round (Unity's is 3 mm). -shellReliefSmooth shades it as a round; without it each half
 * is lit like the wall that it continues, as in Unity.
 */
namespace FrontRoomsShellRelief
{
    bool IsEnabled();

    class FBuilder
    {
    public:
        FBuilder() : bEnabled(IsEnabled()) {}
        explicit operator bool() const { return bEnabled; }

        // Points are in cm from the chunk's corner, at floor level. Papers are 0 to 3.
        void AddCorner(const FVector& At, TConstArrayView<FrontRoomsWallCorners::FPiece> Pieces);
        void AddColumn(const FVector& At, double Width, double Height, int32 Paper);
        /** An opening from the floor to Top, From and To along a wall that starts at Start. A is the wall's lower side. */
        void AddArch(const FVector& Start, bool bNorth, double From, double To, double Top, int32 PaperA, int32 PaperB);

        /** Surface(true) must keep the walls' projection where the normal turns. */
        void CreateEdges(AActor& Owner, USceneComponent& Root, const FVector& Offset, int32 Paper,
            TFunctionRef<UMaterialInterface*(bool bRound)> Surface, TArray<TObjectPtr<UPrimitiveComponent>>& Parts) const;

    private:
        void AddEdge(const FVector& Foot, const FVector& Along, double Length, FVector FaceA, FVector FaceB, int32 Paper);

        TArray<FTransform> Edges[4];
        bool bEnabled;
    };

    /** The frames of the lamps that lie in the ceiling, in cm from the chunk's corner. */
    TArray<FBox> LampFrames(TConstArrayView<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models, const FVector& Offset);

    /** Hangs the flat pictures of light and dirt below the bars, which would otherwise come through them. Once per chunk. */
    void LowerCards(TConstArrayView<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models);

    /** One grid per ceiling box. */
    void CreateCeiling(AActor& Owner, USceneComponent& Root, const FVector& Offset, TConstArrayView<FTransform> CeilingBoxes,
        TConstArrayView<FBox> Lamps, UMaterialInterface* Surface, TArray<TObjectPtr<UPrimitiveComponent>>& Parts);
}
