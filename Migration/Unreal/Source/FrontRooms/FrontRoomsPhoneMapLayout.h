#pragma once

#include "FrontRoomsPhoneRecords.h"
#include "../../../UnrealCore/FrontRoomsPhoneMapDots.hpp"

struct FFrontRoomsPhoneScreenLayout
{
    int32 Type = 1;
    bool bTouch = false;

    int32 LinePitch() const { return 14 * Type; }
    int32 SoftKeyY() const { return Type == 1 ? 177 : 164; }
    int32 ListBottom() const { return SoftKeyY() - 2; }
    int32 PaletteBox() const { return Type == 1 ? 11 : 18; }
    int32 PaletteY() const { return SoftKeyY() - PaletteBox() - 3; }
    int32 MapBottom() const { return Type == 1 ? PaletteY() - LinePitch() : PaletteY(); }
    int32 PaletteHitY() const { return Type == 1 ? MapBottom() + 3 : PaletteY() - 1; }

    int32 PaletteCount() const { return bTouch ? 6 : 4; }
    int32 PaletteX(int32 Key) const
    {
        return bTouch ? Key * 24 + (24 - PaletteBox()) / 2 : 4 + Key * (PaletteBox() + 2);
    }
    int32 PaletteIndex(int32 X) const
    {
        if (X < 0 || X >= 144) return INDEX_NONE;
        if (bTouch) return X / 24;
        const int32 Pitch = PaletteBox() + 2;
        const int32 Key = FMath::Max(0, (X - 2) / Pitch);
        return X < 2 + 4 * Pitch ? Key : INDEX_NONE;
    }
};

namespace FrontRoomsPhoneMap
{
    /** What the phone holds of a floor, as the shared drawing rules read it. */
    frontrooms::migration::phone_map::Floor Read(const FFrontRoomsPhoneFloorRecord& Record);
}
