#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsMapData.hpp"

/**
 * The shell's 3 m wall boxes end on the lattice, so an outside corner lacks a square of half a wall's thickness and a free
 * end stops short by as much. Unity runs its walls on over that post (FrontRoomsTransitionKit.CornerReach), and the office
 * wall base already goes round it. These pieces close it. They are drawn only: the colliders keep the 3 m boxes.
 */
namespace FrontRoomsWallCorners
{
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;

    /** How thick the plate is that closes a free end of an office border (Unity's BeadInset). */
    inline constexpr double CapCm = 1.2;

    struct FTopology
    {
        TFunctionRef<EdgeKind(GridCoord, GridCoord)> Edge;
        /** One number per wall finish. Negative: a room that another scene draws, which no wall reaches into. */
        TFunctionRef<int32(GridCoord)> Paper;
        TFunctionRef<double(GridCoord)> CeilingCm;
        /** Cells that the kits between the zones leave alone. */
        TFunctionRef<bool(GridCoord)> Special;
        int32 OfficePaper;
    };

    /** A box in cm, from the lattice point at floor level. X is north and Y is east. */
    struct FPiece
    {
        FVector Centre;
        FVector Size;
        int32 Paper;
    };

    using FPieces = TArray<FPiece, TInlineAllocator<3>>;

    /** What the walls round the south-west corner of a cell leave out. Empty for a straight run, a T, a cross or no wall. */
    FPieces Close(GridCoord Cell, const FTopology& Topology);
}
