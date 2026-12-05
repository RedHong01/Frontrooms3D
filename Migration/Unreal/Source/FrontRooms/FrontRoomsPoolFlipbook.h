#pragma once

#if WITH_EDITOR
#include "Engine/Texture.h"

// Unity flipbooks enumerate tiles from the top, and sample each tile with bottom-origin UVs.
// Filter each slice separately so adjacent animation frames never bleed into the mip chain.
namespace FrontRoomsPoolFlipbook
{
    inline bool CopyLevels(FTextureSource& Destination, FTextureSource& Atlas, int32 Size, int32 Columns, int32 Frames)
    {
        TArray64<uint8> Source;
        if (Atlas.GetFormat() != TSF_BGRA8 || Atlas.GetSizeX() != Columns * Size ||
            Atlas.GetSizeY() != (Frames / Columns) * Size || !Atlas.GetMipData(Source, 0) ||
            Source.Num() != int64(Size) * Size * Frames * int64(sizeof(FColor))) return false;
        const int32 Mips = FMath::FloorLog2(Size) + 1;
        Destination.Init(Size, Size, Frames, Mips, TSF_BGRA8);
        TArray<FColor*, TInlineAllocator<16>> Levels;
        for (int32 Mip = 0; Mip < Mips; ++Mip)
            Levels.Add(reinterpret_cast<FColor*>(Destination.LockMip(Mip)));

        const auto* Pixels = reinterpret_cast<const FColor*>(Source.GetData());
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            const int32 OffsetX = (Frame % Columns) * Size;
            const int32 OffsetY = (Frame / Columns) * Size;
            FColor* Base = Levels[0] + Frame * Size * Size;
            for (int32 Y = 0; Y < Size; ++Y)
            {
                const auto* Row = Pixels + (OffsetY + Size - 1 - Y) * Columns * Size + OffsetX;
                FMemory::Memcpy(Base + Y * Size, Row, Size * sizeof(FColor));
            }
            for (int32 Mip = 1; Mip < Mips; ++Mip)
            {
                const int32 W = Size >> Mip;
                const int32 PrevWidth = W * 2;
                const auto* Prev = Levels[Mip - 1] + Frame * PrevWidth * PrevWidth;
                auto* Dest = Levels[Mip] + Frame * W * W;
                for (int32 Y = 0; Y < W; ++Y)
                for (int32 X = 0; X < W; ++X)
                {
                    const int32 Index = 2 * Y * PrevWidth + 2 * X;
                    const FColor A = Prev[Index], B = Prev[Index + 1];
                    const FColor C = Prev[Index + PrevWidth], D = Prev[Index + PrevWidth + 1];
                    Dest[Y * W + X] = FColor((A.R + B.R + C.R + D.R + 2) / 4, (A.G + B.G + C.G + D.G + 2) / 4,
                        (A.B + B.B + C.B + D.B + 2) / 4, (A.A + B.A + C.A + D.A + 2) / 4);
                }
            }
        }
        for (int32 Mip = Mips - 1; Mip >= 0; --Mip) Destination.UnlockMip(Mip);
        return true;
    }
}
#endif
