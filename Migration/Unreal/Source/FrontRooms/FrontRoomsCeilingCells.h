#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/**
 * The suspended ceiling of one 3 m cell: five by five tiles that lie in their grid instead of being painted on a slab. The bars stay
 * at the ceiling's height; every tile lies a little higher, hangs through and leans its own way. In a few cells one was pushed up and
 * never put back, or lost a corner. Baked by -run=FrontRoomsMaterialFactory -WallEdgesOnly.
 */
namespace FrontRoomsCeilingCells
{
    /** The material's surface and the dark behind an open joint. */
    inline constexpr int32 Slots = 2;

    /** The finishes that have tiles, in the order of the shell's skins: lobby, office, station (which has the lobby's). A corridor has a slab. */
    inline constexpr const TCHAR* Surfaces[] = {TEXT("L0_Ceiling_Snap"), TEXT("Office_Ceiling_Snap"), TEXT("L0_Ceiling_Snap")};

    bool IsEnabled();
    UStaticMesh* Load(int32 Variant);
    void LoadArt();

    /** Which mesh a cell gets, and how it is turned. Centre is the middle of the cell at the ceiling's height. */
    FTransform Place(int32 Seed, FIntPoint Cell, const FVector& Centre, int32& OutVariant);

    inline constexpr int32 Plain = 4, Variants = Plain + 4;

#if WITH_EDITOR
    bool Bake();
#endif
}
