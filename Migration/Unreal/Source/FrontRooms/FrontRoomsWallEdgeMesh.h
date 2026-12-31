#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/**
 * Outside wall edges as they are after thirty years: the bead and its feathered compound stand a little proud of the wall, the line
 * wanders by millimetres, the round changes its width and carts have flattened it here and there. Each mesh is one height of a
 * standard room and runs out on the wall over its wings. Baked by -run=FrontRoomsMaterialFactory -WallEdgesOnly.
 */
namespace FrontRoomsWallEdgeMesh
{
    /**
     * A corner lies on its sharp edge with one wall along X and one along Y. An end closes a wall 16 cm thick: X points out of it.
     * An arch is an end below an opening's lintel: one jamb, the inner corner and the first stretch of the soffit. The lintel is the
     * soffit between two of them, along X from its lower edge.
     */
    enum class EShape : uint8 { Corner, End, Arch, Lintel };
    inline constexpr int32 Shapes = 4;
    enum class EFinish : uint8 { Paint, Paper };

    inline constexpr int32 Levels = 3;
    inline constexpr int32 Variants = 4;
    inline constexpr double HeightCm = 290.;
    inline constexpr double WingCm = 20.;
    /** So far from the edge the walls' own boxes may begin. */
    inline constexpr double NotchCm = 7.5;
    inline constexpr double ArchTopCm = 220., ArchStubCm = 25., LintelCm = 100.;

    /** The slots: the wall on the side of +Y, the end with both rounds, the wall on the side of -Y. A corner has only one. */
    inline constexpr int32 EndSlots = 3;

    UStaticMesh* Load(EShape Shape, EFinish Finish, int32 Level, int32 Variant);

#if WITH_EDITOR
    bool Bake(TConstArrayView<EFinish> Finishes);
#endif
}
