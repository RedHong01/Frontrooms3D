#include "FrontRoomsPoolRouteNative.h"

#include "../../../UnrealCore/FrontRoomsMapArch.hpp"
#include "../../../UnrealCore/FrontRoomsPoolPlanIdentity.hpp"
#include "../../../UnrealCore/FrontRoomsPoolRepair.hpp"

namespace FrontRoomsPoolRoute
{
    namespace
    {
        using namespace frontrooms::migration;
        namespace Pool = frontrooms::migration::pool;
        using FPlaced = Pool::edge_rule_detail::PlacedRoom;
        constexpr float CellMetres = MapConstants::CellSizeMeters;
        constexpr const TCHAR* Parts[] = {TEXT("approach"), TEXT("club"), TEXT("level"), TEXT("dark")};
        constexpr const TCHAR* FocusNames[] = {
            TEXT("Entrance"), TEXT("Entry"), TEXT("Lockers"), TEXT("Hall from the SW deck"),
            TEXT("Far door"), TEXT("Turn"), TEXT("L0"), TEXT("M0"), TEXT("Gallery"), TEXT("L1"),
            TEXT("Basin room"), TEXT("EXIT"), TEXT("Stair head"), TEXT("Stair foot"), TEXT("Dark chain"),
            TEXT("Dark office"), TEXT("Dark basin")
        };
        constexpr int32 NumFocus = UE_ARRAY_COUNT(FocusNames);

        FIntPoint Point(GridCoord Cell) { return {Cell.x, Cell.y}; }
        GridCoord Coord(FIntPoint Cell) { return {Cell.X, Cell.Y}; }

        bool ByCell(FIntPoint A, FIntPoint B)
        {
            return A.Y != B.Y ? A.Y < B.Y : A.X < B.X;
        }

        ModuleLamp LampAt(const FPlaced& Placed, int32 X, int32 Y)
        {
            if (!Placed.authored) return ModuleLamp::Auto;
            const auto Kind = Placed.placement->variant;
            if (Kind == Pool::PoolRecipeTransform::DarkCopy) return ModuleLamp::Off;
            if (Kind == Pool::PoolRecipeTransform::ExitDryNorthEast && X == 1 && Y == 1) return ModuleLamp::Steady;
            const auto& Data = Placed.authored->module;
            return Data.lamps[X + Y * Data.width];
        }

        FString HashPlan(int32 Seed, GridCoord Origin, const Pool::PoolRecipe& Recipe, const Pool::PoolInitialEdges& Graph)
        {
            Pool::PlanIdentity Identity;
            Identity.Mix(static_cast<uint32>(Seed));
            Identity.Mix(static_cast<uint32>(Origin.x));
            Identity.Mix(static_cast<uint32>(Origin.y));
            for (const auto& Room : Recipe.rooms)
            {
                for (const auto Glyph : Room.id) Identity.Mix(static_cast<uint8>(Glyph));
                Identity.Mix(static_cast<uint32>(Room.origin.x));
                Identity.Mix(static_cast<uint32>(Room.origin.y));
            }
            for (const auto& Edge : Graph.ordered)
                if (Edge.kind != EdgeKind::Wall)
                    Identity.MixEdge(Edge.a, Edge.a.x < Edge.b.x, Edge.kind);
            return FString::Printf(TEXT("%08x"), Identity.Value());
        }

        void FillRoom(FRoom& Room, const FPlaced& Placed, const FFrontRoomsPoolModuleSkin* Skin)
        {
            const auto& Placement = *Placed.placement;
            Room.Id = UTF8_TO_TCHAR(Placement.id.c_str());
            Room.Part = Parts[static_cast<uint8>(Placement.part)];
            Room.Origin = Point(Placement.origin);
            Room.Width = Placement.width;
            Room.Depth = Placement.depth;
            Room.Theme = Pool::pool_repair_detail::Theme(Placed);
            Room.BaseY = Placed.BaseY();
            Room.CeilingY = Placed.CeilingY();
            if (!Skin)
            {
                Room.Ceiling = Pool::Ceiling::Grid;
                Room.LampKit = Pool::LampKit::Troffer;
                Room.TileTop = 0.f;
                return;
            }

            Room.ColumnMode = static_cast<int32>(Placed.authored->module.columns);
            for (const auto& Column : Placed.authored->module.customColumns)
                Room.Columns.Add({{Column.x, Column.y}, Column.large});
            if (Placement.variant == Pool::PoolRecipeTransform::DarkCopy)
            {
                Room.Ceiling = Skin->Ceiling == Pool::Ceiling::Grid || Skin->Ceiling == Pool::Ceiling::GridDeadMissing
                    ? Pool::Ceiling::GridDeadMissing : Pool::Ceiling::Tile;
                Room.LampKit = Pool::LampKit::Niche;
                return;
            }
            Room.Ceiling = Skin->Ceiling;
            Room.LampKit = Skin->LampKit;
            Room.Upper = Skin->Upper;
            Room.TileTop = Skin->TileTop;
            Room.BandLow = Skin->BandLow;
            Room.BandHigh = Skin->BandHigh;
            Room.bBandOnFloor = Skin->bBandOnFloor;
        }

        void SampleFloor(FPlan& Plan, const FCell& Cell)
        {
            constexpr float Half = CellMetres * .5f;
            const Pool::CellTerrain& Floor = Cell.Terrain;
            const auto Sample = [&](float U, float V)
            {
                Plan.FloorProbes.Add({Cell.Coord, U, V, Floor.FloorAt(U, V), Floor.StepAt(U, V)});
            };
            Sample(Half, Half);
            Sample(0.f, 0.f);
            Sample(CellMetres, 0.f);
            Sample(0.f, CellMetres);
            Sample(CellMetres, CellMetres);
            if (Floor.connector != Pool::Connector::Stair) return;
            for (int32 Index = 0; Index < Floor.stairRisers; ++Index)
            {
                const float D = Floor.stairFrom + (Index + .5f) * Floor.stairRun;
                switch (Floor.stairDir & 3)
                {
                case 0: Sample(Half, D); break;
                case 1: Sample(D, Half); break;
                case 2: Sample(Half, CellMetres - D); break;
                default: Sample(CellMetres - D, Half); break;
                }
            }
        }

        FName EdgeRole(const FPlan& Plan, const FEdge& Edge, const FPlaced* A, const FPlaced* B)
        {
            if (Edge.A == Plan.FrontCell && Edge.B == Plan.ExitCell) return FName(TEXT("exit"));
            if (Edge.A == Plan.EntranceOutside && Edge.B == Plan.EntranceIn) return FName(TEXT("entrance"));
            if (Edge.Style == Pool::EdgeStyle::Gate) return FName(TEXT("darkGate"));
            if (Edge.Kind != EdgeKind::Door) return NAME_None;
            const bool bFireA = A && A->placement->id == "PL_FireStair";
            const bool bFireB = B && B->placement->id == "PL_FireStair";
            return FName(bFireA != bFireB ? TEXT("fireStairDoor") : TEXT("door"));
        }

        void MarkObstructingKits(const FPlan& Plan, const Pool::PoolInitialEdge& Edge,
            const FPlaced& A, const FPlaced& B, TSet<int32>& LeftOutA, TSet<int32>& LeftOutB)
        {
            if (Edge.kind != EdgeKind::Arch && Edge.kind != EdgeKind::Door) return;
            using Pool::pool_repair_detail::TerrainAt;
            const float FloorA = TerrainAt(A, Edge.a).floorY, FloorB = TerrainAt(B, Edge.b).floorY;
            const auto Record = Edge.record.value_or(Pool::PoolEdgeRecord{});
            constexpr float DoorClearanceSpan = CellMetres - .4f;
            MapCarveArch Opening = Edge.kind == EdgeKind::Door
                ? MapCarveArch{DoorClearanceSpan, CellMetres * .5f}
                : MapArchOpening(Plan.Seed, Edge.a, Edge.b, Record.archWidth);
            const bool bRound = Edge.kind == EdgeKind::Arch && Record.style == Pool::EdgeStyle::RoundArch;
            auto ClearRecord = Record;
            ClearRecord.archWidth = Opening.width;
            const float Top = Edge.kind == EdgeKind::Door ? 2.1f
                : Pool::pool_repair_detail::RepairOpeningTop(ClearRecord, A, B, FMath::Max(FloorA, FloorB));
            const bool bAlongX = Edge.a.y != Edge.b.y;
            const float Line = (bAlongX ? Edge.b.y : Edge.b.x) * CellMetres;
            const float Start = (bAlongX ? Edge.a.x : Edge.a.y) * CellMetres;
            const auto Mark = [&](const FPlaced& Placed, float Floor, TSet<int32>& LeftOut)
            {
                if (!Placed.authored) return;
                const auto& Kits = Placed.authored->standIns;
                for (int32 Index = 0; Index < static_cast<int32>(Kits.size()); ++Index)
                    if (Pool::pool_repair_detail::KitBlocks(Placed, Kits[Index], Floor, bAlongX, Line, Start,
                        Opening.width * .5f, Top, bRound, Opening.center, 0.f))
                        LeftOut.Add(Index);
            };
            Mark(A, FloorA, LeftOutA);
            Mark(B, FloorB, LeftOutB);
        }

        float FloorAt(const Pool::PoolInitialEdges& Graph, const TArray<FPlaced>& Placed, float X, float Z)
        {
            const GridCoord At{FMath::FloorToInt32(X / CellMetres), FMath::FloorToInt32(Z / CellMetres)};
            const int32 Room = Graph.RoomIndex(At);
            if (!Placed.IsValidIndex(Room)) return 0.f;
            return Pool::pool_repair_detail::TerrainAt(Placed[Room], At).FloorAt(
                X - At.x * CellMetres, Z - At.y * CellMetres);
        }

        bool MakeGuide(FPlan& Plan, const Pool::PoolInitialEdges& Graph, const TArray<FPlaced>& Placed,
            int32 ApproachDistance, FString& Error)
        {
            const auto CanTraverse = [&](GridCoord A, GridCoord B)
            {
                const int32 IA = Graph.RoomIndex(A), IB = Graph.RoomIndex(B);
                const auto* Edge = Graph.Find(A, B);
                return Edge && Placed.IsValidIndex(IA) && Placed.IsValidIndex(IB) &&
                    Pool::CanStep(Pool::pool_repair_detail::TerrainAt(Placed[IA], A),
                        Pool::pool_repair_detail::TerrainAt(Placed[IB], B), Edge->kind, {B.x - A.x, B.y - A.y});
            };
            const GridCoord Entrance = Coord(Plan.EntranceIn);
            const auto FromEntrance = Pool::WalkTree::Search(Entrance, CanTraverse);
            TArray<TOptional<GridCoord>> Entries;
            Entries.SetNum(Placed.Num());
            TBitArray<> Standing(false, Placed.Num());
            for (const GridCoord Cell : FromEntrance.Order())
            {
                const int32 Room = Graph.RoomIndex(Cell);
                if (!Placed.IsValidIndex(Room) || Standing[Room]) continue;
                const auto Terrain = Pool::pool_repair_detail::TerrainAt(Placed[Room], Cell);
                if (Terrain.water != Pool::Water::Wade && Terrain.connector == Pool::Connector::None)
                {
                    Entries[Room] = Cell;
                    Standing[Room] = true;
                }
                else if (!Entries[Room].IsSet()) Entries[Room] = Cell;
            }

            constexpr float Half = CellMetres * .5f;
            const auto AddPoint = [&](int32 Index, FIntPoint Cell, float U, float V, float LookZ, float LookHeight = 1.5f)
            {
                const float X = Cell.X * CellMetres + U, Z = Cell.Y * CellMetres + V;
                const float Height = FloorAt(Graph, Placed, X, Z);
                Plan.Focus.Add({FocusNames[Index], Cell, FVector(X, Height, Z), FVector(X, Height + LookHeight, Z + LookZ)});
            };
            const auto AddRoom = [&](int32 Index, int32 RoomIndex)
            {
                if (!Plan.Rooms.IsValidIndex(RoomIndex))
                {
                    AddPoint(Index, Plan.EntranceIn, Half, Half, 6.f);
                    return;
                }
                const FRoom& Room = Plan.Rooms[RoomIndex];
                const auto Path = Entries[RoomIndex].IsSet() ? FromEntrance.PathTo(Entries[RoomIndex].GetValue()) : std::nullopt;
                if (!Path || Path->size() < 2)
                {
                    AddPoint(Index, Room.Origin, Half, Half, 6.f);
                    return;
                }
                const GridCoord C = Path->back(), P = (*Path)[Path->size() - 2];
                const int32 DX = C.x - P.x, DZ = C.y - P.y;
                const float X = (C.x + P.x + 1) * CellMetres * .5f + DX;
                const float Z = (C.y + P.y + 1) * CellMetres * .5f + DZ;
                float LookX = (Room.Origin.X + Room.Width * .5f) * CellMetres;
                float LookZ = (Room.Origin.Y + Room.Depth * .5f) * CellMetres;
                if (FMath::Square(LookX - X) + FMath::Square(LookZ - Z) < FMath::Square(2.5f))
                {
                    LookX = X + DX * 6.f;
                    LookZ = Z + DZ * 6.f;
                }
                Plan.Focus.Add({FocusNames[Index], Point(C), FVector(X, FloorAt(Graph, Placed, X, Z), Z),
                    FVector(LookX, FloorAt(Graph, Placed, LookX, LookZ) + 1.5f, LookZ)});
            };
            const auto RoomAt = [&](int32 X, int32 Y)
            {
                return Graph.RoomIndex(Coord(Plan.Origin + FIntPoint(X, Y)));
            };
            const auto NamedRoom = [&](const TCHAR* Id)
            {
                return Plan.Rooms.IndexOfByPredicate([Id](const FRoom& Room) { return Room.Id == Id; });
            };

            AddPoint(0, Plan.EntranceIn, Half, .9f, 6.f);
            AddRoom(1, NamedRoom(TEXT("PC_Entry")));
            AddRoom(2, NamedRoom(TEXT("PC_Lockers")));
            AddRoom(3, NamedRoom(TEXT("PC_Hall")));
            AddPoint(4, Plan.Origin + FIntPoint(3, 15), Half, CellMetres * .4f, 7.f, 1.6f);
            AddRoom(5, NamedRoom(TEXT("PL_Turn")));
            AddRoom(6, RoomAt(2, 18));
            AddRoom(7, RoomAt(8, 20));
            AddRoom(8, NamedRoom(TEXT("PL_Gallery")));
            AddRoom(9, RoomAt(0, 24));
            AddRoom(10, RoomAt(8, 24));
            AddPoint(11, Plan.FrontCell - FIntPoint(0, 1), Half, Half, CellMetres * 2.f - Half);
            Plan.Focus.Last().Look.Y = 1.2f;
            const FRoom& Stair = Plan.Rooms[NamedRoom(TEXT("PL_FireStair"))];
            const FIntPoint Foot = Stair.Origin + FIntPoint(0, Stair.Depth - 1);
            AddPoint(12, Stair.Origin, Half, .6f, CellMetres * 2.2f, -1.f);
            AddPoint(13, Foot, Half, .9f, CellMetres * 1.4f, 1.4f);
            AddRoom(14, RoomAt(10, 32));
            AddRoom(15, RoomAt(8, 34));
            AddRoom(16, RoomAt(4, 34));
            Plan.Landing = FLanding{Stair.Origin, Foot, Foot, Foot + FIntPoint(0, 1)};

            const auto Append = [&](TArray<FIntPoint>& Walk, FIntPoint Goal)
            {
                if (Walk.Last() == Goal) return true;
                const auto Path = Pool::WalkTree::Search(Coord(Walk.Last()), CanTraverse).PathTo(Coord(Goal));
                if (!Path) return false;
                for (size_t Index = 1; Index < Path->size(); ++Index) Walk.Add(Point((*Path)[Index]));
                return true;
            };
            Plan.Route.Add(Plan.EntranceIn);
            for (int32 Index = 0; Index < NumFocus; ++Index)
            {
                if (!Append(Plan.Route, Plan.Focus[Index].Cell) || (Index == 11 && !Append(Plan.Route, Plan.FrontCell)))
                {
                    Error = FString::Printf(TEXT("Native pool guide cannot walk to stop %d."), Index + 1);
                    return false;
                }
            }
            Plan.ReturnRoute.Add(Plan.Route.Last());
            const auto ToExit = FromEntrance.PathTo(Coord(Plan.FrontCell));
            if (!ToExit || !Append(Plan.ReturnRoute, Plan.EntranceIn))
            {
                Error = TEXT("The native pool guide has no return route or EXIT path.");
                return false;
            }
            Plan.Exit = FExit{FIntRect(Plan.ExitCell, Plan.ExitCell + FIntPoint(1, 1)),
                Plan.ExitCell + FIntPoint(0, 1), ApproachDistance + static_cast<int32>(ToExit->size()) + 1};
            return true;
        }
    }

    bool BuildNativeInterior(const Pool::PoolRecipe& Recipe, const Pool::PoolInitialEdges& Graph,
        const FFrontRoomsPoolRuntimeLibrary& Library, int32 Seed, int32 Variant, int32 ApproachDistance,
        FPlan& Out, FString& Error)
    {
        FPlan Plan;
        Plan.SourceCommit = Library.SourceCommit;
        Plan.UnityVersion = Library.UnityVersion;
        Plan.PlanHash = HashPlan(Seed, Recipe.chunks[0], Recipe, Graph);
        Plan.Seed = Seed;
        Plan.Variant = Variant;
        Plan.Floor = 3;
        Plan.Origin = Point(Recipe.chunks[0]) * MapConstants::ChunkCells;
        Plan.ArrivalCell = {4, 4};
        Plan.ArrivalDoor = {4, 5};
        Plan.EntranceOutside = Plan.Origin + FIntPoint(1, -1);
        Plan.EntranceIn = Plan.Origin + FIntPoint(1, 0);
        Plan.FrontCell = Plan.Origin + FIntPoint(14, 27);
        Plan.ExitCell = Plan.Origin + FIntPoint(14, 28);

        TArray<FPlaced> Placed;
        for (const auto& Placement : Recipe.rooms)
        {
            const Pool::PoolEdgeModule* Authored = nullptr;
            const FFrontRoomsPoolModuleSkin* Skin = nullptr;
            if (Placement.variant != Pool::PoolRecipeTransform::Approach)
            {
                const auto It = std::find_if(Library.Modules.begin(), Library.Modules.end(), [&](const auto& Module)
                {
                    return Module.module.id == Placement.sourceId;
                });
                if (It == Library.Modules.end() || Library.Skins.size() != Library.Modules.size())
                {
                    Error = FString::Printf(TEXT("Missing placed pool module %s."), UTF8_TO_TCHAR(Placement.sourceId.c_str()));
                    return false;
                }
                Authored = &*It;
                Skin = &Library.Skins[It - Library.Modules.begin()];
            }
            const FPlaced& View = Placed.Emplace_GetRef(FPlaced{&Placement, Authored});
            auto& Room = Plan.Rooms.AddDefaulted_GetRef();
            Room.Index = Plan.Rooms.Num() - 1;
            FillRoom(Room, View, Skin);
            for (int32 Y = 0; Y < Room.Depth; ++Y)
            for (int32 X = 0; X < Room.Width; ++X)
            {
                const FIntPoint At = Room.Origin + FIntPoint(X, Y);
                if (Graph.RoomIndex(Coord(At)) != Room.Index) continue;
                const auto Terrain = Pool::pool_repair_detail::TerrainAt(View, Coord(At));
                const FCell& Cell = Plan.Cells.Emplace_GetRef(FCell{At, Room.Index, Terrain, LampAt(View, X, Y)});
                SampleFloor(Plan, Cell);
            }
        }

        TArray<TSet<int32>> LeftOut;
        LeftOut.SetNum(Placed.Num());
        for (const auto& Raw : Graph.ordered)
        {
            const int32 IA = Graph.RoomIndex(Raw.a), IB = Graph.RoomIndex(Raw.b);
            const auto* A = Placed.IsValidIndex(IA) ? &Placed[IA] : nullptr;
            const auto* B = Placed.IsValidIndex(IB) ? &Placed[IB] : nullptr;
            if (!A && !B) continue;
            auto& Edge = Plan.Edges.AddDefaulted_GetRef();
            Edge.A = Point(Raw.a);
            Edge.B = Point(Raw.b);
            Edge.Kind = Raw.kind;
            if (Raw.record)
            {
                Edge.Style = Raw.record->style;
                Edge.Width = Raw.record->archWidth;
                Edge.Crown = Raw.record->crown;
                Edge.Trim = Raw.record->trim;
            }
            Edge.Role = EdgeRole(Plan, Edge, A, B);
            if (A && B && IA != IB) MarkObstructingKits(Plan, Raw, *A, *B, LeftOut[IA], LeftOut[IB]);
        }
        for (int32 Index = 0; Index < Placed.Num(); ++Index)
        {
            if (const auto* Authored = Placed[Index].authored)
            {
                for (int32 Kit = 0; Kit < static_cast<int32>(Authored->standIns.size()); ++Kit)
                {
                    if (LeftOut[Index].Contains(Kit)) continue;
                    const auto& S = Authored->standIns[Kit];
                    Plan.Rooms[Index].StandIns.Add({UTF8_TO_TCHAR(S.kit.c_str()), FVector(S.x, S.y, S.z),
                        S.yaw, S.length, S.collider, S.fromBase});
                }
            }
        }

        Plan.Cells.Sort([](const FCell& A, const FCell& B) { return ByCell(A.Coord, B.Coord); });
        Plan.Edges.Sort([](const FEdge& A, const FEdge& B)
        {
            return A.A != B.A ? ByCell(A.A, B.A) : ByCell(A.B, B.B);
        });
        if (!MakeGuide(Plan, Graph, Placed, ApproachDistance, Error)) return false;
        Out = MoveTemp(Plan);
        return true;
    }
}


namespace FrontRoomsPoolRoute
{
    namespace
    {
        bool SameFloat(float A, float B) { return FMath::IsNearlyEqual(A, B, .00005f); }

        bool SameTerrain(const Pool::CellTerrain& A, const Pool::CellTerrain& B)
        {
            return A.water == B.water && A.connector == B.connector && A.beach == B.beach &&
                A.stairDir == B.stairDir && A.stairRisers == B.stairRisers &&
                SameFloat(A.floorY, B.floorY) && SameFloat(A.waterY, B.waterY) &&
                SameFloat(A.slopeX, B.slopeX) && SameFloat(A.slopeZ, B.slopeZ) &&
                SameFloat(A.stairFrom, B.stairFrom) && SameFloat(A.stairRise, B.stairRise) && SameFloat(A.stairRun, B.stairRun);
        }

        bool SameRoom(const FRoom& A, const FRoom& B)
        {
            if (A.Index != B.Index || A.Id != B.Id || A.Part != B.Part || A.Origin != B.Origin ||
                A.Width != B.Width || A.Depth != B.Depth || A.Theme != B.Theme || A.Ceiling != B.Ceiling ||
                A.LampKit != B.LampKit || A.Upper != B.Upper || A.bBandOnFloor != B.bBandOnFloor ||
                A.ColumnMode != B.ColumnMode || A.Columns.Num() != B.Columns.Num() || A.StandIns.Num() != B.StandIns.Num() ||
                !SameFloat(A.BaseY, B.BaseY) || !SameFloat(A.CeilingY, B.CeilingY) || !SameFloat(A.TileTop, B.TileTop) ||
                !SameFloat(A.BandLow, B.BandLow) || !SameFloat(A.BandHigh, B.BandHigh))
                return false;
            for (int32 Index = 0; Index < A.Columns.Num(); ++Index)
                if (A.Columns[Index].Corner != B.Columns[Index].Corner || A.Columns[Index].bLarge != B.Columns[Index].bLarge)
                    return false;
            for (int32 Index = 0; Index < A.StandIns.Num(); ++Index)
            {
                const auto& X = A.StandIns[Index];
                const auto& Y = B.StandIns[Index];
                if (X.Kit != Y.Kit || !X.Position.Equals(Y.Position, .00005) ||
                    !SameFloat(X.Yaw, Y.Yaw) || !SameFloat(X.Length, Y.Length) ||
                    X.bCollider != Y.bCollider || X.bFromBase != Y.bFromBase)
                    return false;
            }
            return true;
        }
    }

    bool VerifyNativeInterior(const FPlan& Unity, const FPlan& Native, FString& Error)
    {
        if (Unity.Seed != Native.Seed || Unity.Variant != Native.Variant || Unity.Floor != Native.Floor ||
            Unity.Origin != Native.Origin || Unity.EntranceIn != Native.EntranceIn ||
            Unity.EntranceOutside != Native.EntranceOutside || Unity.FrontCell != Native.FrontCell ||
            Unity.ExitCell != Native.ExitCell || !Unity.PlanHash.Equals(Native.PlanHash, ESearchCase::IgnoreCase) ||
            Unity.Rooms.Num() != Native.Rooms.Num() || Unity.Cells.Num() != Native.Cells.Num() ||
            Unity.Edges.Num() != Native.Edges.Num() || Unity.Focus.Num() != Native.Focus.Num())
        {
            Error = FString::Printf(TEXT("Native pool variant %d differs from Unity in its identity or interior counts."), Unity.Variant);
            return false;
        }
        for (int32 Index = 0; Index < Unity.Rooms.Num(); ++Index)
        {
            if (SameRoom(Unity.Rooms[Index], Native.Rooms[Index])) continue;
            Error = FString::Printf(TEXT("Native pool room %d (%s) differs from Unity in variant %d; %d/%d stand-ins."),
                Index, *Unity.Rooms[Index].Id, Unity.Variant, Native.Rooms[Index].StandIns.Num(), Unity.Rooms[Index].StandIns.Num());
            return false;
        }
        for (int32 Index = 0; Index < Unity.Cells.Num(); ++Index)
        {
            const auto& A = Unity.Cells[Index];
            const auto& B = Native.Cells[Index];
            if (A.Coord == B.Coord && A.Room == B.Room && A.Lamp == B.Lamp && SameTerrain(A.Terrain, B.Terrain)) continue;
            Error = FString::Printf(TEXT("Native pool cell %s differs from Unity in variant %d."), *A.Coord.ToString(), Unity.Variant);
            return false;
        }
        for (int32 Index = 0; Index < Unity.Edges.Num(); ++Index)
        {
            const auto& A = Unity.Edges[Index];
            const auto& B = Native.Edges[Index];
            if (A.A == B.A && A.B == B.B && A.Kind == B.Kind && A.Style == B.Style && A.Trim == B.Trim &&
                A.Role == B.Role && SameFloat(A.Width, B.Width) && SameFloat(A.Crown, B.Crown))
                continue;
            Error = FString::Printf(TEXT("Native pool edge %s-%s differs from Unity in variant %d."),
                *A.A.ToString(), *A.B.ToString(), Unity.Variant);
            return false;
        }
        for (int32 Index = 0; Index < Unity.Focus.Num(); ++Index)
        {
            const auto& A = Unity.Focus[Index];
            const auto& B = Native.Focus[Index];
            if (A.Name == B.Name && A.Cell == B.Cell && A.Position.Equals(B.Position, .00005) && A.Look.Equals(B.Look, .00005))
                continue;
            Error = FString::Printf(TEXT("Native pool focus %d (%s) differs from Unity in variant %d."),
                Index + 1, *A.Name, Unity.Variant);
            return false;
        }
        if (Unity.Route != Native.Route ||
            (Unity.ReturnRoute.Num() && Unity.ReturnRoute != Native.ReturnRoute) ||
            (Unity.Landing && (!Native.Landing || Unity.Landing->Head != Native.Landing->Head ||
                Unity.Landing->Foot != Native.Landing->Foot || Unity.Landing->GateInside != Native.Landing->GateInside ||
                Unity.Landing->GateOutside != Native.Landing->GateOutside)) ||
            (Unity.Exit && (!Native.Exit || Unity.Exit->Area != Native.Exit->Area ||
                Unity.Exit->NextDoor != Native.Exit->NextDoor || Unity.Exit->Distance != Native.Exit->Distance)))
        {
            Error = FString::Printf(TEXT("Native pool variant %d differs from the Unity walk, fire stair, or EXIT."), Unity.Variant);
            return false;
        }
        return true;
    }
}
