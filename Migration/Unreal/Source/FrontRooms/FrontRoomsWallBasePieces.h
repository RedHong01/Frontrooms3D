#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;

/**
 * The vinyl skirting of the offices as it is sold: four-foot lengths that were glued on one after the other, with a toe that runs out
 * on the carpet, a rounded lip that let go of the wall here and there, and a bent piece round every outside corner.
 * Baked by -run=FrontRoomsMaterialFactory -WallEdgesOnly together with the wall edges.
 */
namespace FrontRoomsWallBasePieces
{
    inline constexpr double LengthCm = 122., LegCm = 8.;
    inline constexpr int32 Variants = 4, CornerVariants = 2;

    /** X runs along the wall from 0 to LengthCm, Y points out of it, Z is up from the floor. */
    UStaticMesh* LoadLength(int32 Variant);
    /** From the sharp corner of the wall at floor level. One wall faces X, the other Y. */
    UStaticMesh* LoadCorner(int32 Variant);
    void LoadArt();

    /** A straight stretch of wall in cm, at floor level in the wall's plane. A corner is an outside corner that the strip bends round. */
    struct FRun { FVector Start, End, Out; bool bStartCorner, bEndCorner; };

    /** Lays the pieces along the walls of a chunk. False, and nothing laid, while a mesh is missing. */
    bool Place(TConstArrayView<FRun> Runs, int32 Seed, AActor& Owner, USceneComponent& Root, const FVector& Offset, UMaterialInterface* Surface,
        TArray<TObjectPtr<UPrimitiveComponent>>& Parts);

#if WITH_EDITOR
    bool Bake();
#endif
}
