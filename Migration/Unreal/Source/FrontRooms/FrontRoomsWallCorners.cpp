#include "FrontRoomsWallCorners.h"

namespace FrontRoomsWallCorners
{
    namespace
    {
        constexpr double WallHalfCm = 8.;
    }

    FPieces Close(GridCoord Cell, const FTopology& Topology)
    {
        const GridCoord SouthWest{Cell.x - 1, Cell.y - 1}, SouthEast{Cell.x, Cell.y - 1}, NorthWest{Cell.x - 1, Cell.y};
        const auto WallHeight = [&](GridCoord A, GridCoord B)
        {
            return Topology.Edge(A, B) == EdgeKind::Open ? 0. : FMath::Max(Topology.CeilingCm(A), Topology.CeilingCm(B));
        };
        const double South = WallHeight(SouthWest, SouthEast), North = WallHeight(NorthWest, Cell);
        const double West = WallHeight(SouthWest, NorthWest), East = WallHeight(SouthEast, Cell);
        const bool bAlongNorth = South > 0. || North > 0., bAlongEast = West > 0. || East > 0.;
        if ((South > 0. && North > 0.) || (West > 0. && East > 0.) || (!bAlongNorth && !bAlongEast)) return {};

        // The open side of the post, seen from the walls that meet in it.
        const double OpenNorth = South > 0. ? 1. : -1., OpenEast = West > 0. ? 1. : -1.;
        const double Height = FMath::Max(FMath::Max(South, North), FMath::Max(West, East));
        const auto Piece = [&](double AtNorth, double AtEast, double SizeNorth, double SizeEast, int32 Paper)
        {
            return FPiece{FVector(AtNorth, AtEast, Height * .5), FVector(SizeNorth, SizeEast, Height), Paper};
        };
        FPieces Result;
        if (bAlongNorth && bAlongEast)
        {
            const GridCoord Outside{Cell.x - (OpenEast < 0. ? 1 : 0), Cell.y - (OpenNorth < 0. ? 1 : 0)};
            if (Topology.Paper(Outside) < 0) return {};
            // The outside faces of the two walls. An office wall owns the post, else the wall that runs east.
            const int32 PaperNorth = Topology.Paper({Outside.x, Outside.y - int32(OpenNorth)});
            const int32 PaperEast = Topology.Paper({Outside.x - int32(OpenEast), Outside.y});
            const bool bNorthOwns = PaperNorth == Topology.OfficePaper && PaperEast != Topology.OfficePaper;
            Result.Add(Piece(OpenNorth * WallHalfCm * .5, OpenEast * WallHalfCm * .5, WallHalfCm, WallHalfCm,
                bNorthOwns ? PaperNorth : PaperEast));
            return Result;
        }

        // A free end: each half wears the paper of its own side.
        const GridCoord First = bAlongNorth ? (South > 0. ? SouthWest : NorthWest) : (West > 0. ? SouthWest : SouthEast);
        const GridCoord Second = bAlongNorth ? GridCoord{First.x + 1, First.y} : GridCoord{First.x, First.y + 1};
        const GridCoord BeyondFirst{First.x + (bAlongNorth ? 0 : int32(OpenEast)), First.y + (bAlongNorth ? int32(OpenNorth) : 0)};
        const GridCoord BeyondSecond{Second.x + (bAlongNorth ? 0 : int32(OpenEast)), Second.y + (bAlongNorth ? int32(OpenNorth) : 0)};
        if (Topology.Paper(BeyondFirst) < 0 || Topology.Paper(BeyondSecond) < 0) return {};
        const auto Slice = [&](double From, double To, double Across, double Width, int32 Paper)
        {
            const double Middle = (From + To) * .5;
            Result.Add(bAlongNorth ? Piece(OpenNorth * Middle, Across, To - From, Width, Paper)
                : Piece(Across, OpenEast * Middle, Width, To - From, Paper));
        };
        // Where a border of the office stops, a plate in the office paint closes the whole end, unless the border runs on without
        // a wall and a portal stands there (Unity's EndCapAt).
        const auto IsOffice = [&](GridCoord Room) { return Topology.Paper(Room) == Topology.OfficePaper; };
        const bool bCapped = IsOffice(First) != IsOffice(Second) && IsOffice(BeyondFirst) == IsOffice(BeyondSecond) &&
            !Topology.Special(First) && !Topology.Special(Second) && !Topology.Special(BeyondFirst) && !Topology.Special(BeyondSecond);
        const double Length = WallHalfCm - (bCapped ? CapCm : 0.);
        const int32 Papers[] = {Topology.Paper(First), Topology.Paper(Second)};
        if (Papers[0] == Papers[1]) Slice(0., Length, 0., 2. * WallHalfCm, Papers[0]);
        else
            for (const int32 Side : {0, 1}) Slice(0., Length, (Side - .5) * WallHalfCm, WallHalfCm, Papers[Side]);
        if (bCapped) Slice(Length, WallHalfCm, 0., 2. * WallHalfCm, Topology.OfficePaper);
        return Result;
    }
}
