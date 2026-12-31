#pragma once

#include "CoreMinimal.h"

/**
 * Small differences between things that were made alike: which shape one has, how far it slipped or leans, how worn it is. The answer
 * comes from the floor's seed, the cell and the thing's number in it alone, so a place looks the same on every visit and however its
 * chunk was built. Nothing here draws from the map generator, whose rooms and furniture must not move.
 */
namespace FrontRoomsVariation
{
    /** What is asked about, so that two kinds in one cell do not follow each other. Only add at the end. */
    enum class EKind : uint32 { WallEdge, WallBase, CeilingTile, CarpetTile, DoorFrame, WallPlate, Furniture, Pendant };

    inline uint32 Hash(int32 Seed, FIntPoint Cell, EKind Kind, int32 Index, uint32 Question = 0)
    {
        uint32 N = uint32(Seed) * 2654435761u ^ uint32(Cell.X) * 73856093u ^ uint32(Cell.Y) * 19349663u ^
            (uint32(Kind) + 1u) * 83492791u ^ uint32(Index) * 3266489917u ^ Question * 668265263u;
        N ^= N >> 16; N *= 0x7feb352du; N ^= N >> 15; N *= 0x846ca68bu; N ^= N >> 16;
        return N;
    }

    /** 0 to below Count. */
    inline int32 Pick(int32 Seed, FIntPoint Cell, EKind Kind, int32 Index, int32 Count, uint32 Question = 0)
    {
        return int32(uint64(Hash(Seed, Cell, Kind, Index, Question)) * uint64(Count) >> 32);
    }

    /** From 0 to 1. */
    inline float Unit(int32 Seed, FIntPoint Cell, EKind Kind, int32 Index, uint32 Question = 0)
    {
        return float(Hash(Seed, Cell, Kind, Index, Question) >> 8) / float((1 << 24) - 1);
    }

    /** From -1 to 1, mostly near 0: what a careful hand gets wrong. */
    inline float Slip(int32 Seed, FIntPoint Cell, EKind Kind, int32 Index, uint32 Question = 0)
    {
        return Unit(Seed, Cell, Kind, Index, Question * 2 + 101) + Unit(Seed, Cell, Kind, Index, Question * 2 + 102) - 1.f;
    }
}
