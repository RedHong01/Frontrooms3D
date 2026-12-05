#pragma once

#include "FrontRoomsPhoneRecords.h"

struct FFrontRoomsPhoneMapStampTile
{
    FIntRect Bounds;
    FIntPoint Room;
    EFrontRoomsPhoneMapStamp Stamp;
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
        bool bLiveFloor, TOptional<FVector2D> Pan);
    FVector2D CellCentre(FIntPoint Cell) const;
    FIntPoint At(FVector2D Point) const;
    FIntPoint CellAt(FIntPoint Dot) const;
    TArray<FFrontRoomsPhoneMapStampTile> StampTiles(const FFrontRoomsPhoneFloorRecord& Record,
        TOptional<FIntPoint> ArrowRoom) const;

    static bool IsRoomMark(EFrontRoomsPhoneMapMark Kind);
    static TOptional<FVector2D> RoomCentre(const FFrontRoomsPhoneFloorRecord& Record, FIntPoint Room);
    static TArray<TArray<FVector2D>> TrailLegs(const FFrontRoomsPhoneFloorRecord& Record);
};
