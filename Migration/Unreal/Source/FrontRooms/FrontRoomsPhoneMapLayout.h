#pragma once

#include "FrontRoomsPhoneRecords.h"

struct FFrontRoomsPhoneMapStampTile
{
    FIntRect Bounds;
    FIntPoint Room;
    EFrontRoomsPhoneMapStamp Stamp;
};

struct FFrontRoomsPhoneSpotMarkTile
{
    EFrontRoomsPhoneMapMark Kind;
    FIntPoint Address;
    FIntRect Bounds;
    FIntPoint InkAnchor;
};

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

/** Shared dot geometry for rendering and hit testing a record's map. */
struct FFrontRoomsPhoneMapLayout
{
    static constexpr int32 Width = 144;
    static constexpr int32 NameY = 149;
    static constexpr int32 PaletteY = 163;
    static constexpr int32 SoftKeyY = 177;

    FIntRect Area;
    FVector2D Centre;
    FIntPoint Origin;
    int32 CellDots = 8;

    static FFrontRoomsPhoneMapLayout Make(const FFrontRoomsPhoneFloorRecord& Record, int32 Top, int32 Zoom,
        bool bLiveFloor, TOptional<FVector2D> Pan, int32 Bottom = NameY);
    FVector2D CellCentre(FIntPoint Cell) const;
    FIntPoint At(FVector2D Point) const;
    FIntPoint CellAt(FIntPoint Dot) const;
    TArray<FFrontRoomsPhoneMapStampTile> StampTiles(const FFrontRoomsPhoneFloorRecord& Record,
        TOptional<FIntPoint> ArrowRoom) const;

    TArray<FFrontRoomsPhoneSpotMarkTile> SpotMarkTiles(const FFrontRoomsPhoneFloorRecord& Record,
        TConstArrayView<FIntPoint> IconSizes) const;

    static bool IsRoomMark(EFrontRoomsPhoneMapMark Kind);
    static TOptional<FVector2D> RoomCentre(const FFrontRoomsPhoneFloorRecord& Record, FIntPoint Room);
    static TArray<TArray<FVector2D>> TrailLegs(const FFrontRoomsPhoneFloorRecord& Record);
};
