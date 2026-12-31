#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWallBasePieces.h"

/**
 * Where a room has carpet and no skirting, the carpet is hooked on a tack strip and pushed down along the wall: it rises a little,
 * rolls over and leaves a dark gap that is never the same width. Baked by -run=FrontRoomsMaterialFactory -WallEdgesOnly.
 */
namespace FrontRoomsCarpetTuck
{
    using FrontRoomsWallBasePieces::FRun;

    void LoadArt();

    /** Leaves out what would lie on floor without carpet. Bare is in the plane of the runs. */
    void Cut(TArray<FRun>& Runs, TConstArrayView<FBox2D> Bare);

    /** Lays the roll along the walls of a chunk. False, and nothing laid, while a mesh is missing. */
    bool Place(TConstArrayView<FRun> Runs, int32 Seed, AActor& Owner, USceneComponent& Root, const FVector& Offset, UMaterialInterface* Carpet,
        UMaterialInterface* Dark, TArray<TObjectPtr<UPrimitiveComponent>>& Parts);

#if WITH_EDITOR
    bool Bake();
#endif
}
