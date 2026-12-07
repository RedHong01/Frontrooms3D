#include "FrontRoomsPhoneMapLayout.h"

#include "Algo/Reverse.h"

namespace
{
    const FIntPoint Directions[] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };

    bool SouthWestFirst(FIntPoint A, FIntPoint B)
    {
        return A.Y == B.Y ? A.X < B.X : A.Y < B.Y;
    }

    bool Passable(EFrontRoomsPhoneMapEdge Edge)
    {
        return Edge == EFrontRoomsPhoneMapEdge::Open || Edge == EFrontRoomsPhoneMapEdge::Arch ||
            Edge == EFrontRoomsPhoneMapEdge::Door;
    }

    bool OpensInto(const FFrontRoomsPhoneMapCell& From, const FFrontRoomsPhoneMapCell& To, int32 Direction)
    {
        const EFrontRoomsPhoneMapEdge FromEdges[] = { From.East, From.North, From.West, From.South };
        const EFrontRoomsPhoneMapEdge ToEdges[] = { To.East, To.North, To.West, To.South };
        return Passable(FromEdges[Direction]) && Passable(ToEdges[(Direction + 2) % 4]);
    }

    bool RoomsTouch(const FFrontRoomsPhoneFloorRecord& Record, FIntPoint From, FIntPoint To)
    {
        if (From == To) return false;
        for (const auto& Pair : Record.Cells)
        {
            if (Pair.Value.Room != From) continue;
            for (int32 Side = 0; Side < UE_ARRAY_COUNT(Directions); ++Side)
            {
                const auto* Other = Record.Cells.Find(Pair.Key + Directions[Side]);
                if (Other && Other->Room == To && OpensInto(Pair.Value, *Other, Side)) return true;
            }
        }
        return false;
    }

    FVector2D CentreOf(FIntPoint Cell)
    {
        return FVector2D(Cell.X + 0.5, Cell.Y + 0.5);
    }

    FIntPoint ContainingCell(FVector2D Point)
    {
        return FIntPoint(FMath::FloorToInt(Point.X), FMath::FloorToInt(Point.Y));
    }

    struct FTrailState
    {
        FIntPoint Cell;
        int32 Room;
        int32 Heading = INDEX_NONE;

        bool operator==(const FTrailState&) const = default;

        friend uint32 GetTypeHash(const FTrailState& State)
        {
            return HashCombine(GetTypeHash(State.Cell), ::GetTypeHash(State.Room * 5 + State.Heading + 1));
        }
    };

    struct FTrailNode
    {
        FTrailState State;
        int32 Parent = INDEX_NONE;
        int32 Turns = 0;
    };

    // Each frontier has a constant number of steps. For the same cell, room occurrence
    // and heading in one frontier keep the route with fewer turns.
    TArray<FVector2D> WalkTrail(const FFrontRoomsPhoneFloorRecord& Record, int32 First, int32 Last,
        TConstArrayView<FIntPoint> Starts)
    {
        TArray<FTrailNode> Nodes;
        TMap<FTrailState, int32> Seen;
        for (FIntPoint Start : Starts)
        {
            const FTrailState State{ Start, First };
            Seen.Add(State, Nodes.Add({State}));
        }

        int32 Begin = 0;
        while (Begin < Nodes.Num())
        {
            const int32 End = Nodes.Num();
            int32 BestEnd = INDEX_NONE;
            int32 BestTurns = MAX_int32;
            FIntPoint FarSide = FIntPoint::ZeroValue;
            for (int32 Index = Begin; Index < End; ++Index)
            {
                const FTrailNode Node = Nodes[Index];
                const auto* From = Record.Cells.Find(Node.State.Cell);
                if (!From || From->Room != Record.Trail[Node.State.Room]) continue;
                for (int32 Side = 0; Side < UE_ARRAY_COUNT(Directions); ++Side)
                {
                    const FIntPoint Adjacent = Node.State.Cell + Directions[Side];
                    const auto* To = Record.Cells.Find(Adjacent);
                    if (!To || !OpensInto(*From, *To, Side)) continue;

                    const int32 Turns = Node.Turns + (Node.State.Heading != INDEX_NONE && Node.State.Heading != Side);
                    int32 RoomIndex = Node.State.Room;
                    if (To->Room != From->Room)
                    {
                        if (To->Room != Record.Trail[RoomIndex + 1]) continue;
                        ++RoomIndex;
                        if (RoomIndex == Last)
                        {
                            if (Turns < BestTurns)
                            {
                                BestTurns = Turns;
                                BestEnd = Index;
                                FarSide = Adjacent;
                            }
                            continue;
                        }
                    }

                    const FTrailState State{ Adjacent, RoomIndex, Side };
                    if (const int32* Existing = Seen.Find(State))
                    {
                        if (*Existing >= End && Turns < Nodes[*Existing].Turns)
                            Nodes[*Existing] = { State, Index, Turns };
                        continue;
                    }
                    Seen.Add(State, Nodes.Add({ State, Index, Turns }));
                }
            }

            if (BestEnd != INDEX_NONE)
            {
                TArray<FVector2D> Leg{ (CentreOf(Nodes[BestEnd].State.Cell) + CentreOf(FarSide)) * 0.5 };
                for (int32 Index = BestEnd; Index != INDEX_NONE; Index = Nodes[Index].Parent)
                    Leg.Add(CentreOf(Nodes[Index].State.Cell));
                Algo::Reverse(Leg);
                return Leg;
            }
            Begin = End;
        }
        return {};
    }
}

bool FFrontRoomsPhoneMapLayout::IsRoomMark(EFrontRoomsPhoneMapMark Kind)
{
    return Kind == EFrontRoomsPhoneMapMark::Station || Kind == EFrontRoomsPhoneMapMark::DocumentSource;
}

TOptional<FVector2D> FFrontRoomsPhoneMapLayout::RoomCentre(const FFrontRoomsPhoneFloorRecord& Record, FIntPoint Room)
{
    FVector2D Sum = FVector2D::ZeroVector;
    int32 Count = 0;
    for (const auto& Pair : Record.Cells)
    {
        if (Pair.Value.Room != Room) continue;
        Sum += CentreOf(Pair.Key);
        ++Count;
    }
    if (Count == 0) return {};

    const FVector2D Centre = Sum / Count;
    if (const auto* Cell = Record.Cells.Find(ContainingCell(Centre)); Cell && Cell->Room == Room) return Centre;
    double BestDistance = TNumericLimits<double>::Max();
    FIntPoint Closest = FIntPoint::ZeroValue;
    for (const auto& Pair : Record.Cells)
    {
        if (Pair.Value.Room != Room) continue;
        const double Dist = FVector2D::DistSquared(Centre, CentreOf(Pair.Key));
        if (Dist < BestDistance || (Dist == BestDistance && SouthWestFirst(Pair.Key, Closest)))
        {
            BestDistance = Dist;
            Closest = Pair.Key;
        }
    }
    return CentreOf(Closest);
}

FFrontRoomsPhoneMapLayout FFrontRoomsPhoneMapLayout::Make(const FFrontRoomsPhoneFloorRecord& Record, int32 Top,
    int32 Zoom, bool bLiveFloor, TOptional<FVector2D> Pan, int32 Bottom)
{
    FFrontRoomsPhoneMapLayout Layout;
    Layout.Area = FIntRect(0, Top, Width, Bottom - 1);
    static constexpr int32 ZoomDots[] = { 5, 8, 12 };
    Layout.CellDots = ZoomDots[FMath::Clamp(Zoom, 0, UE_ARRAY_COUNT(ZoomDots) - 1)];
    if (Record.Cells.IsEmpty()) return Layout;

    FIntPoint Min(MAX_int32, MAX_int32), Max(MIN_int32, MIN_int32);
    const auto Add = [&](FIntPoint Cell)
    {
        Min.X = FMath::Min(Min.X, Cell.X);
        Min.Y = FMath::Min(Min.Y, Cell.Y);
        Max.X = FMath::Max(Max.X, Cell.X + 1);
        Max.Y = FMath::Max(Max.Y, Cell.Y + 1);
    };
    for (const auto& Pair : Record.Cells) Add(Pair.Key);
    for (FIntPoint Cell : Record.Exits) Add(Cell);
    for (FIntPoint Cell : Record.Stairs) Add(Cell);
    if (Record.YouAreHere.IsSet()) Add(*Record.YouAreHere);
    for (const FFrontRoomsPhoneMapMark& Mark : Record.Marks)
        if (!IsRoomMark(Mark.Kind)) Add(Mark.Address);

    const FVector2D Middle((double(Min.X) + Max.X) * 0.5, (double(Min.Y) + Max.Y) * 0.5);
    Layout.Centre = Middle;
    if (Pan.IsSet()) Layout.Centre = *Pan;
    else if (bLiveFloor && Record.CurrentRoom.IsSet())
        Layout.Centre = RoomCentre(Record, *Record.CurrentRoom).Get(Middle);

    const auto Clamp = [](double Value, int32 Low, int32 High, double Span)
    {
        if (High - Low <= Span) return (Low + double(High)) * 0.5;
        return FMath::Clamp(Value, Low + Span * 0.5, High - Span * 0.5);
    };
    Layout.Centre.X = Clamp(Layout.Centre.X, Min.X, Max.X, double(Layout.Area.Width() - 4) / Layout.CellDots);
    Layout.Centre.Y = Clamp(Layout.Centre.Y, Min.Y, Max.Y, double(Layout.Area.Height() - 4) / Layout.CellDots);
    const int32 CentreX = static_cast<int32>(FMath::RoundHalfToEven(Layout.Centre.X * Layout.CellDots));
    const int32 CentreY = static_cast<int32>(FMath::RoundHalfToEven(Layout.Centre.Y * Layout.CellDots));
    Layout.Origin = FIntPoint(Layout.Area.Width() / 2 - CentreX, Top + Layout.Area.Height() / 2 + CentreY);
    return Layout;
}

TArray<FFrontRoomsPhoneSpotMarkTile> FFrontRoomsPhoneMapLayout::SpotMarkTiles(
    const FFrontRoomsPhoneFloorRecord& Record, TConstArrayView<FIntPoint> IconSizes) const
{
    const auto Beside = [](const TArray<FIntPoint>& PlanCells, FIntPoint Cell)
    {
        return PlanCells.ContainsByPredicate([Cell](FIntPoint At)
        {
            return FMath::Abs(int64(At.X) - Cell.X) <= 1 && FMath::Abs(int64(At.Y) - Cell.Y) <= 1;
        });
    };
    struct FRow
    {
        FIntPoint Cell;
        TArray<EFrontRoomsPhoneMapMark, TInlineAllocator<3>> Marks;
    };
    TArray<FRow> Rows;
    TMap<FIntPoint, int32> RowByCell;
    for (const auto& Mark : Record.Marks)
    {
        const int32 Index = static_cast<int32>(Mark.Kind);
        if (IsRoomMark(Mark.Kind) || !IconSizes.IsValidIndex(Index) ||
            IconSizes[Index].X <= 0 || IconSizes[Index].Y <= 0) continue;
        if ((Mark.Kind == EFrontRoomsPhoneMapMark::Exit && Beside(Record.Exits, Mark.Address)) ||
            (Mark.Kind == EFrontRoomsPhoneMapMark::StairDoor && Beside(Record.Stairs, Mark.Address))) continue;
        int32* Row = RowByCell.Find(Mark.Address);
        if (!Row) Row = &RowByCell.Add(Mark.Address, Rows.Add({Mark.Address, {}}));
        Rows[*Row].Marks.AddUnique(Mark.Kind);
    }

    TArray<FFrontRoomsPhoneSpotMarkTile> Result;
    for (const auto& Row : Rows)
    {
        const FVector2D CentreOfCell = CellCentre(Row.Cell);
        const FIntPoint RowInk = At(CentreOfCell);
        const double CentreX = Origin.X + CentreOfCell.X * CellDots;
        const double CentreY = Origin.Y - CentreOfCell.Y * CellDots;
        // FrontRoomsPhoneMapDots.LayOut: centre the whole row and leave three dots between glyphs.
        constexpr int32 MarkGap = 3;
        int32 RowWidth = MarkGap * (Row.Marks.Num() - 1);
        for (const auto Kind : Row.Marks) RowWidth += IconSizes[static_cast<int32>(Kind)].X;
        int32 X = FMath::FloorToInt(CentreX - RowWidth * .5);
        for (const auto Kind : Row.Marks)
        {
            const FIntPoint Size = IconSizes[static_cast<int32>(Kind)];
            const FIntPoint TopLeft(X, FMath::FloorToInt(CentreY - Size.Y * .5));
            Result.Add({Kind, Row.Cell, FIntRect(TopLeft, TopLeft + Size), RowInk});
            X += Size.X + MarkGap;
        }
    }
    return Result;
}

FVector2D FFrontRoomsPhoneMapLayout::CellCentre(FIntPoint Cell) const
{
    return CentreOf(Cell);
}

FIntPoint FFrontRoomsPhoneMapLayout::At(FVector2D Point) const
{
    return FIntPoint(Origin.X + FMath::FloorToInt(Point.X * CellDots),
        Origin.Y + FMath::FloorToInt(-Point.Y * CellDots));
}

FIntPoint FFrontRoomsPhoneMapLayout::CellAt(FIntPoint Dot) const
{
    // The boundary dot belongs to the cell below it, matching the source map's top-inclusive hit box.
    return ContainingCell(FVector2D(double(Dot.X - Origin.X) / CellDots, double(Origin.Y - 1 - Dot.Y) / CellDots));
}

TArray<FFrontRoomsPhoneMapStampTile> FFrontRoomsPhoneMapLayout::StampTiles(const FFrontRoomsPhoneFloorRecord& Record,
    TOptional<FIntPoint> ArrowRoom) const
{
    static constexpr int32 Widths[] = { 5, 7, 5, 5 };
    static constexpr int32 Heights[] = { 7, 4, 7, 7 };
    TArray<FFrontRoomsPhoneMapStampTile> Tiles;
    TArray<FIntPoint> Rooms;
    Record.Stamps.GenerateKeyArray(Rooms);
    Rooms.Sort(SouthWestFirst);
    for (FIntPoint Room : Rooms)
    {
        const TOptional<FVector2D> StampCentre = RoomCentre(Record, Room);
        if (!StampCentre.IsSet()) continue;
        const uint8 Mask = Record.Stamps.FindChecked(Room);
        const bool bHasArrow = ArrowRoom.IsSet() && *ArrowRoom == Room;
        int32 RowWidth = bHasArrow ? 9 : 0;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Widths); ++Index)
            if ((Mask & (1 << Index)) != 0) RowWidth += Widths[Index] + 5;

        const FIntPoint Anchor = At(*StampCentre);
        int32 X = Anchor.X + (bHasArrow ? 5 : -RowWidth / 2);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Widths); ++Index)
        {
            if ((Mask & (1 << Index)) == 0) continue;
            const FIntPoint Size(Widths[Index] + 4, Heights[Index] + 4);
            const FIntPoint Corner(X, Anchor.Y - Size.Y / 2);
            const FIntRect Tile(Corner, Corner + Size);
            Tiles.Add({ Tile, Room, static_cast<EFrontRoomsPhoneMapStamp>(Index) });
            X += Size.X + 1;
        }
    }
    return Tiles;
}

TArray<TArray<FVector2D>> FFrontRoomsPhoneMapLayout::TrailLegs(const FFrontRoomsPhoneFloorRecord& Record)
{
    TArray<TArray<FVector2D>> Legs;
    const int32 Count = Record.Trail.Num();
    constexpr int32 VisibleRooms = 9;
    int32 Begin = FMath::Max(0, Count - VisibleRooms);
    while (Begin + 1 < Count)
    {
        int32 End = Begin;
        while (End + 1 < Count && RoomsTouch(Record, Record.Trail[End], Record.Trail[End + 1])) ++End;
        if (End == Begin)
        {
            ++Begin;
            continue;
        }
        if (const auto TrailCentre = RoomCentre(Record, Record.Trail[Begin]); TrailCentre.IsSet())
        {
            const FIntPoint Start = ContainingCell(*TrailCentre);
            TArray<FVector2D> Leg = WalkTrail(Record, Begin, End, MakeArrayView(&Start, 1));
            if (Leg.IsEmpty())
            {
                TArray<FIntPoint> OtherStarts;
                for (const auto& Pair : Record.Cells)
                    if (Pair.Value.Room == Record.Trail[Begin]) OtherStarts.Add(Pair.Key);
                OtherStarts.Sort(SouthWestFirst);
                Leg = WalkTrail(Record, Begin, End, OtherStarts);
            }
            if (!Leg.IsEmpty()) Legs.Add(MoveTemp(Leg));
        }
        Begin = End;
    }
    return Legs;
}
