#pragma once

#include "CoreMinimal.h"

class UTexture2D;
struct FFrontRoomsPhoneLcdFrame;

namespace FrontRoomsPhoneLcdOptics
{
    inline constexpr int32 Width = 144;
    inline constexpr int32 Height = 192;
    inline constexpr int32 MatrixTop = 14;
    inline constexpr int32 StripRows = 12;
    inline constexpr int32 StripScale = 12;

    struct FScreenEffects
    {
        bool bEffectsOff;
        bool bMotionOff;
        bool bWarningSteady;
    };

    constexpr FScreenEffects ResolveScreenEffects(
        bool bPhoneReduceEffects, bool bReduceFlashing, bool bExplicitSteadyWarning)
    {
        const bool bMotionOff = bPhoneReduceEffects || bReduceFlashing;
        return {bPhoneReduceEffects, bMotionOff, bMotionOff || bExplicitSteadyWarning};
    }

    // A backlight change alters the light through the mask, not what is driven on the LCD.
    struct FDockCharge
    {
        int32 SolidBars = 0;
        int32 Phase = 0;
        bool bFull = false;
        bool bSteady = false;
        bool bDead = false;

        static FDockCharge FromFrame(const FFrontRoomsPhoneLcdFrame& Frame);
        bool operator==(const FDockCharge&) const = default;
    };

    TArray<uint8> DockedDots(const FDockCharge& State);

    struct FMaskMip
    {
        FIntPoint Size;
        TArray<uint8> Coverage;
    };

    // Mips retain the entire source area, including the last column of odd-width levels.
    TArray<FMaskMip> MaskMips(FIntPoint Size, int32 Channels, TArray<uint8> Coverage);

    // Linear native textures, with the source's averaged dot/strip levels.
    UTexture2D* MakeMaskTexture(TConstArrayView<FMaskMip> Mips, int32 Channels);
}
