#include "FrontRoomsPoolRoutePlan.h"
#include "../../../UnrealCore/FrontRoomsPoolPlanIdentity.hpp"
#include "../../../UnrealCore/FrontRoomsPoolWalk.hpp"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsPoolRoute
{
    namespace
    {
        using namespace frontrooms::migration;
        namespace Geometry = frontrooms::migration::pool;
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;

        bool Int(const FObject& Object, const TCHAR* Key, int32& Out)
        {
            double Number;
            if (!Object->TryGetNumberField(Key, Number) || !FMath::IsFinite(Number) ||
                Number < MIN_int32 || Number > MAX_int32 || FMath::TruncToDouble(Number) != Number)
                return false;
            Out = static_cast<int32>(Number);
            return true;
        }

        bool Real(const FObject& Object, const TCHAR* Key, float& Out)
        {
            double Number;
            if (!Object->TryGetNumberField(Key, Number) || !FMath::IsFinite(Number) ||
                FMath::Abs(Number) > TNumericLimits<float>::Max())
                return false;
            Out = static_cast<float>(Number);
            return true;
        }

        template<class TEnum>
        bool Enum(const FObject& Object, const TCHAR* Key, TEnum Last, TEnum& Out)
        {
            int32 Number;
            if (!Int(Object, Key, Number) || Number < 0 || Number > static_cast<int32>(Last)) return false;
            Out = static_cast<TEnum>(Number);
            return true;
        }

        bool Point(const FObject& Object, FIntPoint& Out)
        {
            return Object && Int(Object, TEXT("x"), Out.X) && Int(Object, TEXT("y"), Out.Y) &&
                Out.X >= -1000000 && Out.X <= 1000000 && Out.Y >= -1000000 && Out.Y <= 1000000;
        }

        FObject ObjectAt(const FObject& Object, const TCHAR* Key)
        {
            const FObject* Value = nullptr;
            return Object->TryGetObjectField(Key, Value) ? *Value : nullptr;
        }

        bool Point(const FObject& Object, const TCHAR* Key, FIntPoint& Out)
        {
            return Point(ObjectAt(Object, Key), Out);
        }

        bool Vector(const FObject& Object, const TCHAR* X, const TCHAR* Y, const TCHAR* Z, FVector& Out)
        {
            float A, B, C;
            if (!Real(Object, X, A) || !Real(Object, Y, B) || !Real(Object, Z, C)) return false;
            Out = FVector(A, B, C);
            return true;
        }

        template<class TValue, class TRead>
        bool Array(const FObject& Object, const TCHAR* Key, TArray<TValue>& Out,
            TRead ReadItem, FString& Error, bool bOptional = false)
        {
            const FValues* Values = nullptr;
            if (!Object->TryGetArrayField(Key, Values))
            {
                if (bOptional && !Object->HasField(Key)) return true;
                Error = FString::Printf(TEXT("Expected a pool route array named %s."), Key);
                return false;
            }
            Out.Reserve(Values->Num());
            for (int32 Index = 0; Index < Values->Num(); ++Index)
            {
                const auto& Value = (*Values)[Index];
                FObject Row = Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
                if (!Row || !ReadItem(Row, Out.AddDefaulted_GetRef()))
                {
                    if (Error.IsEmpty()) Error = FString::Printf(TEXT("Invalid pool route %s record %d."), Key, Index);
                    return false;
                }
            }
            return true;
        }

        bool ReadStandIn(const FObject& Row, FStandIn& Out)
        {
            return Row->TryGetStringField(TEXT("kit"), Out.Kit) && !Out.Kit.IsEmpty() &&
                Vector(Row, TEXT("x"), TEXT("y"), TEXT("z"), Out.Position) &&
                Real(Row, TEXT("yaw"), Out.Yaw) && Real(Row, TEXT("length"), Out.Length) &&
                Row->TryGetBoolField(TEXT("collider"), Out.bCollider) && Row->TryGetBoolField(TEXT("fromBase"), Out.bFromBase);
        }

        bool ReadColumn(const FObject& Row, FColumn& Out)
        {
            return Point(Row, Out.Corner) && Row->TryGetBoolField(TEXT("large"), Out.bLarge);
        }

        bool ReadRoom(const FObject& Row, FRoom& Out, FString& Error)
        {
            if (!Int(Row, TEXT("index"), Out.Index) || Out.Index < 0 ||
                !Row->TryGetStringField(TEXT("id"), Out.Id) || Out.Id.IsEmpty() ||
                !Row->TryGetStringField(TEXT("part"), Out.Part) || Out.Part.IsEmpty() ||
                !Point(Row, TEXT("origin"), Out.Origin) ||
                !Int(Row, TEXT("width"), Out.Width) || Out.Width < 1 || Out.Width > MapConstants::ChunkCells ||
                !Int(Row, TEXT("depth"), Out.Depth) || Out.Depth < 1 || Out.Depth > MapConstants::ChunkCells)
                return false;

            if (!Enum(Row, TEXT("theme"), ZoneTheme::PoolDark, Out.Theme) ||
                !Enum(Row, TEXT("ceiling"), Geometry::Ceiling::Rig, Out.Ceiling) ||
                !Enum(Row, TEXT("lampKit"), Geometry::LampKit::Windows, Out.LampKit) ||
                !Enum(Row, TEXT("upper"), Geometry::Upper::Block, Out.Upper) ||
                !Real(Row, TEXT("baseY"), Out.BaseY) || !Real(Row, TEXT("ceilingY"), Out.CeilingY) || Out.CeilingY <= Out.BaseY ||
                !Real(Row, TEXT("tileTop"), Out.TileTop) || !Real(Row, TEXT("bandLow"), Out.BandLow) ||
                !Real(Row, TEXT("bandHigh"), Out.BandHigh) || !Row->TryGetBoolField(TEXT("bandOnFloor"), Out.bBandOnFloor))
                return false;

            if (Row->HasField(TEXT("columns")) && !Int(Row, TEXT("columns"), Out.ColumnMode)) return false;
            return Array(Row, TEXT("standIns"), Out.StandIns, ReadStandIn, Error) &&
                Array(Row, TEXT("customColumns"), Out.Columns, ReadColumn, Error, true);
        }

        bool ReadCell(const FObject& Row, FCell& Out)
        {
            auto& Height = Out.Terrain;
            if (!Point(Row, Out.Coord) || !Int(Row, TEXT("room"), Out.Room) || Out.Room < 0 ||
                !Enum(Row, TEXT("lamp"), ModuleLamp::Off, Out.Lamp) ||
                !Enum(Row, TEXT("water"), Geometry::Water::Wade, Height.water) ||
                !Enum(Row, TEXT("connector"), Geometry::Connector::Void, Height.connector) ||
                Height.connector == Geometry::Connector::Void)
                return false;
            if (!Real(Row, TEXT("floorY"), Height.floorY) || !Real(Row, TEXT("slopeX"), Height.slopeX) ||
                !Real(Row, TEXT("slopeZ"), Height.slopeZ) || !Real(Row, TEXT("waterY"), Height.waterY) ||
                !Row->TryGetBoolField(TEXT("beach"), Height.beach))
                return false;
            if (!Int(Row, TEXT("stairDir"), Height.stairDir) || Height.stairDir < 0 || Height.stairDir > 3 ||
                !Int(Row, TEXT("stairRisers"), Height.stairRisers) || Height.stairRisers < 0 || Height.stairRisers > 64 ||
                !Real(Row, TEXT("stairFrom"), Height.stairFrom) || !Real(Row, TEXT("stairRise"), Height.stairRise) ||
                !Real(Row, TEXT("stairRun"), Height.stairRun))
                return false;
            return !Height.HasStair() || (Height.stairFrom >= 0.f && Height.stairRise > 0.f && Height.stairRun > 0.f &&
                Geometry::StairRamp(Height).end <= Geometry::CellMeters + KINDA_SMALL_NUMBER);
        }

        bool ReadRole(const FObject& Row, FName& Out)
        {
            if (!Row->HasField(TEXT("role"))) return true;
            FString Name;
            if (!Row->TryGetStringField(TEXT("role"), Name)) return false;
            Out = FName(*Name);
            return true;
        }

        bool ReadEdge(const FObject& Row, FEdge& Out)
        {
            int32 Trim;
            if (!Point(Row, TEXT("a"), Out.A) || !Point(Row, TEXT("b"), Out.B) ||
                !Enum(Row, TEXT("kind"), EdgeKind::Window, Out.Kind) ||
                !Enum(Row, TEXT("style"), Geometry::EdgeStyle::Gate, Out.Style) ||
                !Real(Row, TEXT("width"), Out.Width) || Out.Width < 0.f || Out.Width > Geometry::CellMeters ||
                !Real(Row, TEXT("crown"), Out.Crown) || !Int(Row, TEXT("trim"), Trim) || Trim < 0 || Trim > 255)
                return false;
            Out.Trim = static_cast<uint8>(Trim);
            return ReadRole(Row, Out.Role);
        }

        bool ReadOutsideCell(const FObject& Row, FOutsideCell& Out)
        {
            return Point(Row, Out.Coord) && Enum(Row, TEXT("theme"), ZoneTheme::PoolDark, Out.Theme) &&
                Enum(Row, TEXT("height"), ZoneHeight::Tall, Out.Height) &&
                Enum(Row, TEXT("lamp"), ModuleLamp::Off, Out.Lamp) && Row->TryGetBoolField(TEXT("reserved"), Out.bReserved);
        }

        bool ReadOutsideEdge(const FObject& Row, FOutsideEdge& Out)
        {
            if (!Point(Row, TEXT("a"), Out.A) || !Point(Row, TEXT("b"), Out.B) ||
                !Enum(Row, TEXT("kind"), EdgeKind::Window, Out.Kind) ||
                !Enum(Row, TEXT("cacheKind"), EdgeKind::Window, Out.CacheKind) ||
                !Real(Row, TEXT("height"), Out.Height) || Out.Height <= 0.f ||
                !Real(Row, TEXT("openingWidth"), Out.OpeningWidth) ||
                !Real(Row, TEXT("openingCenter"), Out.OpeningCenter) ||
                !Real(Row, TEXT("openingTop"), Out.OpeningTop) ||
                !Real(Row, TEXT("sill"), Out.Sill) || !ReadRole(Row, Out.Role))
                return false;

            if (Out.Kind == EdgeKind::Open || Out.Kind == EdgeKind::Wall)
                return Out.OpeningWidth == 0.f && Out.OpeningCenter == 0.f &&
                    Out.OpeningTop == 0.f && Out.Sill == 0.f;
            const float HalfWidth = Out.OpeningWidth * 0.5f;
            return HalfWidth > 0.f && Out.OpeningCenter >= HalfWidth &&
                Out.OpeningCenter + HalfWidth <= Geometry::CellMeters + UE_KINDA_SMALL_NUMBER &&
                Out.Sill >= 0.f && Out.OpeningTop > Out.Sill &&
                Out.OpeningTop <= Out.Height + UE_KINDA_SMALL_NUMBER;
        }

        bool ReadFloorProbe(const FObject& Row, FFloorProbe& Out)
        {
            return Point(Row, Out.Cell) && Real(Row, TEXT("u"), Out.U) && Real(Row, TEXT("v"), Out.V) &&
                Out.U >= 0.f && Out.U <= Geometry::CellMeters && Out.V >= 0.f && Out.V <= Geometry::CellMeters &&
                Real(Row, TEXT("floorY"), Out.FloorY) && Real(Row, TEXT("stepY"), Out.StepY);
        }

        bool ReadFocus(const FObject& Row, FFocus& Out)
        {
            return Row->TryGetStringField(TEXT("name"), Out.Name) && !Out.Name.IsEmpty() &&
                Point(Row, TEXT("cell"), Out.Cell) && Vector(Row, TEXT("x"), TEXT("y"), TEXT("z"), Out.Position) &&
                Vector(Row, TEXT("lookX"), TEXT("lookY"), TEXT("lookZ"), Out.Look);
        }

        bool ReadLanding(const FObject& Row, FLanding& Out)
        {
            return Row && Point(Row, TEXT("head"), Out.Head) && Point(Row, TEXT("foot"), Out.Foot) &&
                Point(Row, TEXT("gateInside"), Out.GateInside) && Point(Row, TEXT("gateOutside"), Out.GateOutside);
        }

        bool ReadExit(const FObject& Row, FExit& Out)
        {
            const FObject Area = Row ? ObjectAt(Row, TEXT("area")) : nullptr;
            FIntPoint Size;
            if (!Area || !Point(Area, Out.Area.Min) || !Int(Area, TEXT("width"), Size.X) ||
                !Int(Area, TEXT("depth"), Size.Y) || Size.X <= 0 || Size.X > 64 || Size.Y <= 0 || Size.Y > 64 ||
                !Point(Row, TEXT("nextDoor"), Out.NextDoor) || !Int(Row, TEXT("distance"), Out.Distance))
                return false;
            Out.Area.Max = Out.Area.Min + Size;
            return true;
        }

        bool IsHex(const FString& Value, int32 Length)
        {
            if (Value.Len() != Length) return false;
            for (const TCHAR Glyph : Value)
                if (!FChar::IsHexDigit(Glyph)) return false;
            return true;
        }

        bool IsAdjacent(FIntPoint Delta)
        {
            return FMath::Abs(Delta.X) + FMath::Abs(Delta.Y) == 1;
        }

        bool VerifyWalk(const FPlan& Plan, const TArray<FIntPoint>& Path, const TCHAR* Name, FString& Error, bool bCheckFloor)
        {
            for (int32 Index = 0; Index < Path.Num(); ++Index)
            {
                const FIntPoint At = Path[Index];
                if (Index == 0)
                {
                    if (!bCheckFloor || Plan.FindCell(At)) continue;
                    Error = FString::Printf(TEXT("Pool %s starts outside the authored floor."), Name);
                    return false;
                }

                const FIntPoint Previous = Path[Index - 1];
                const FIntPoint Step = At - Previous;
                bool bCanStep = IsAdjacent(Step);
                if (bCanStep && bCheckFloor)
                {
                    const auto* From = Plan.FindCell(Previous);
                    const auto* To = Plan.FindCell(At);
                    const auto* Edge = Plan.FindEdge(Previous, At);
                    bCanStep = From && To && Edge &&
                        Geometry::CanStep(From->Terrain, To->Terrain, Edge->Kind, {Step.X, Step.Y});
                }
                if (!bCanStep)
                {
                    Error = FString::Printf(TEXT("Pool %s cannot walk from %s to %s at step %d."),
                        Name, *Previous.ToString(), *At.ToString(), Index);
                    return false;
                }
            }
            return true;
        }

        struct FEdgeKey
        {
            FIntPoint A, B;
            bool operator==(const FEdgeKey& Other) const { return A == Other.A && B == Other.B; }
            friend uint32 GetTypeHash(const FEdgeKey& Edge)
            {
                return HashCombine(GetTypeHash(Edge.A), GetTypeHash(Edge.B));
            }
        };

        bool VerifyOutside(const FPlan& Plan, const TSet<FIntPoint>& InnerCells, FString& Error)
        {
            if (Plan.OutsideCells.IsEmpty() && Plan.OutsideEdges.IsEmpty()) return true;
            TSet<FIntPoint> Cells;
            for (const auto& Cell : Plan.OutsideCells)
            {
                if (Cells.Contains(Cell.Coord) || InnerCells.Contains(Cell.Coord) ||
                    Cell.bReserved != (Cell.Coord == Plan.ArrivalCell))
                {
                    Error = FString::Printf(TEXT("Invalid reservation, duplicate or overlapping exterior pool cell %s."),
                        *Cell.Coord.ToString());
                    return false;
                }
                Cells.Add(Cell.Coord);
            }

            TSet<FEdgeKey> Edges;
            for (const auto& Edge : Plan.OutsideEdges)
            {
                const FIntPoint Delta = Edge.B - Edge.A;
                const FEdgeKey Key{Edge.A, Edge.B};
                if (!IsAdjacent(Delta) || Delta.X < 0 || Delta.Y < 0 || Edges.Contains(Key) ||
                    (!Cells.Contains(Key.A) && !Cells.Contains(Key.B)))
                {
                    Error = FString::Printf(TEXT("Invalid or duplicate exterior pool edge %s to %s."),
                        *Key.A.ToString(), *Key.B.ToString());
                    return false;
                }
                Edges.Add(Key);
            }
            for (const auto& Cell : Cells)
            {
                for (const auto Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
                {
                    if (Edges.Contains({Cell - Step, Cell}) && Edges.Contains({Cell, Cell + Step})) continue;
                    Error = FString::Printf(TEXT("The exported approach is missing a boundary at %s."), *Cell.ToString());
                    return false;
                }
            }
            if (!Cells.Contains(Plan.ArrivalCell) || Plan.ApproachRoute.IsEmpty() ||
                Plan.ApproachRoute[0] != Plan.ArrivalDoor || Plan.ApproachRoute.Last() != Plan.EntranceOutside)
            {
                Error = TEXT("The exterior pool route must retain the original arrival cell and walk from its north door to the entrance.");
                return false;
            }
            const auto* ArrivalWall = Plan.FindOutsideEdge(Plan.ArrivalCell, Plan.ArrivalDoor);
            const auto* Entrance = Plan.FindOutsideEdge(Plan.EntranceOutside, Plan.EntranceIn);
            if (!ArrivalWall || ArrivalWall->Kind != EdgeKind::Wall || ArrivalWall->Role != TEXT("arrivalWall") ||
                !Entrance || Entrance->Kind != EdgeKind::Arch || Entrance->Role != TEXT("entrance"))
            {
                Error = TEXT("The exported approach is missing its sealed arrival wall or its open district arch.");
                return false;
            }
            for (int32 Index = 0; Index < Plan.ApproachRoute.Num(); ++Index)
            {
                const FIntPoint At = Plan.ApproachRoute[Index];
                if (!Cells.Contains(At))
                {
                    Error = FString::Printf(TEXT("The exterior walk leaves the exported approach at %s."), *At.ToString());
                    return false;
                }
                if (Index == 0) continue;
                const auto* Edge = Plan.FindOutsideEdge(Plan.ApproachRoute[Index - 1], At);
                if (Edge && Geometry::Walkable(Edge->Kind)) continue;
                Error = FString::Printf(TEXT("The exterior walk crosses a closed edge at %s."), *At.ToString());
                return false;
            }
            return true;
        }

        bool VerifyFloorProbes(const FPlan& Plan, FString& Error)
        {
            if (Plan.FloorProbes.IsEmpty()) return true;
            TSet<FIntPoint> Sampled;
            for (const auto& Probe : Plan.FloorProbes)
            {
                const auto* Cell = Plan.FindCell(Probe.Cell);
                constexpr float FloorToleranceMetres = .0005f;
                if (!Cell || !FMath::IsNearlyEqual(Cell->Terrain.FloorAt(Probe.U, Probe.V), Probe.FloorY, FloorToleranceMetres) ||
                    !FMath::IsNearlyEqual(Cell->Terrain.StepAt(Probe.U, Probe.V), Probe.StepY, FloorToleranceMetres))
                {
                    Error = FString::Printf(TEXT("Native floor or tread disagrees with Unity at %s (%.3f, %.3f)."),
                        *Probe.Cell.ToString(), Probe.U, Probe.V);
                    return false;
                }
                Sampled.Add(Probe.Cell);
            }
            if (Sampled.Num() == Plan.Cells.Num()) return true;
            Error = TEXT("The Unity floor samples do not cover every occupied pool cell.");
            return false;
        }

        bool VerifyGuidePaths(const FPlan& Plan, FString& Error)
        {
            TMap<FIntPoint, const FCell*> Cells;
            TMap<FEdgeKey, EdgeKind> Edges;
            for (const FCell& Cell : Plan.Cells) Cells.Add(Cell.Coord, &Cell);
            for (const FEdge& Edge : Plan.Edges) Edges.Add({Edge.A, Edge.B}, Edge.Kind);
            const auto CanTraverse = [&](frontrooms::migration::GridCoord From, frontrooms::migration::GridCoord To)
            {
                FIntPoint A(From.x, From.y), B(To.x, To.y);
                const auto* FromCell = Cells.FindRef(A);
                const auto* ToCell = Cells.FindRef(B);
                if (!FromCell || !ToCell) return false;
                const FIntPoint Step = B - A;
                if (B.X < A.X || B.Y < A.Y) Swap(A, B);
                const auto* Edge = Edges.Find({A, B});
                return Edge && Geometry::CanStep(FromCell->Terrain, ToCell->Terrain, *Edge, {Step.X, Step.Y});
            };
            const auto Append = [&](TArray<FIntPoint>& Walk, FIntPoint Goal)
            {
                const FIntPoint Start = Walk.Last();
                if (Start == Goal) return true;
                const auto Path = Geometry::WalkTree::Search({Start.X, Start.Y}, CanTraverse).PathTo({Goal.X, Goal.Y});
                if (!Path) return false;
                for (size_t Index = 1; Index < Path->size(); ++Index)
                    Walk.Emplace((*Path)[Index].x, (*Path)[Index].y);
                return true;
            };
            TArray<FIntPoint> Guide{Plan.EntranceIn};
            for (int32 Index = 0; Index < Plan.Focus.Num(); ++Index)
                if (!Append(Guide, Plan.Focus[Index].Cell) || (Index == 11 && !Append(Guide, Plan.FrontCell)))
                {
                    Error = FString::Printf(TEXT("Native pool walk cannot reach guide stop %d."), Index + 1);
                    return false;
                }
            TArray<FIntPoint> Return{Guide.Last()};
            if (Guide == Plan.Route &&
                (Plan.ReturnRoute.IsEmpty() || (Append(Return, Plan.EntranceIn) && Return == Plan.ReturnRoute)))
                return true;
            Error = TEXT("The native ordered pool walk differs from the Unity guide or return route.");
            return false;
        }

        bool VerifyIdentity(const FObject& Root, const FPlan& Plan, FString& Error)
        {
            if (!Root->HasField(TEXT("hashEdges"))) return true;
            struct FHashEdge
            {
                FIntPoint A, B;
                EdgeKind Kind = EdgeKind::Wall;
            };
            TArray<FHashEdge> Ordered;
            const auto ReadHashEdge = [](const FObject& Row, FHashEdge& Edge)
            {
                return Point(Row, TEXT("a"), Edge.A) && Point(Row, TEXT("b"), Edge.B) &&
                    Enum(Row, TEXT("kind"), EdgeKind::Window, Edge.Kind) && Edge.Kind != EdgeKind::Wall;
            };
            int32 RequestedSeed, Attempt;
            constexpr int32 Side = frontrooms::migration::MapConstants::ChunkCells;
            if (!Int(Root, TEXT("requestedSeed"), RequestedSeed) || !Int(Root, TEXT("acceptedAttempt"), Attempt) ||
                Attempt < 1 || Attempt > 24 || static_cast<uint32>(RequestedSeed) + static_cast<uint32>(Attempt - 1) !=
                    static_cast<uint32>(Plan.Seed) || Plan.Origin.X % Side != 0 || Plan.Origin.Y % Side != 0)
            {
                Error = TEXT("The Unity pool identity is missing a valid requested seed, attempt or block chunk origin.");
                return false;
            }
            if (!Array(Root, TEXT("hashEdges"), Ordered, ReadHashEdge, Error)) return false;

            Geometry::PlanIdentity Identity;
            Identity.Mix(Plan.Seed);
            Identity.Mix(Plan.Origin.X / Side);
            Identity.Mix(Plan.Origin.Y / Side);
            for (const FRoom& Room : Plan.Rooms)
            {
                for (const TCHAR Ch : Room.Id) Identity.Mix(static_cast<uint32>(Ch));
                Identity.Mix(Room.Origin.X);
                Identity.Mix(Room.Origin.Y);
            }
            TSet<FEdgeKey> Seen;
            for (const FHashEdge& Edge : Ordered)
            {
                const FIntPoint Delta = Edge.B - Edge.A;
                const FEdgeKey Key{Edge.A, Edge.B};
                const auto* Visible = Plan.FindEdge(Edge.A, Edge.B);
                if (!IsAdjacent(Delta) || Delta.X < 0 || Delta.Y < 0 || Seen.Contains(Key) ||
                    (Visible && Edge.Kind != Visible->Kind))
                {
                    Error = TEXT("The Unity pool identity contains a duplicate or inconsistent raw edge.");
                    return false;
                }
                Seen.Add(Key);
                Identity.MixEdge({Edge.A.X, Edge.A.Y}, Delta.X > 0, Edge.Kind);
            }
            const FString Actual = FString::Printf(TEXT("%08x"), Identity.Value());
            if (Actual.Equals(Plan.PlanHash, ESearchCase::IgnoreCase)) return true;
            Error = FString::Printf(TEXT("Native pool identity %s differs from Unity %s."), *Actual, *Plan.PlanHash);
            return false;
        }

        bool VerifyPlan(const FPlan& Plan, FString& Error)
        {
            if (Plan.Rooms.IsEmpty() || Plan.Cells.IsEmpty() || Plan.Edges.IsEmpty() ||
                Plan.Focus.Num() != 17 || Plan.Route.IsEmpty() || Plan.Route[0] != Plan.EntranceIn ||
                !Plan.FindCell(Plan.EntranceIn) || !Plan.FindCell(Plan.FrontCell) ||
                !IsAdjacent(Plan.EntranceOutside - Plan.EntranceIn) || !IsAdjacent(Plan.ExitCell - Plan.FrontCell))
            {
                Error = TEXT("The pool route does not contain the authored entrance, exit, 17 focus points and walk.");
                return false;
            }
            TSet<int32> RoomIds;
            for (const auto& Room : Plan.Rooms)
            {
                if (RoomIds.Contains(Room.Index))
                {
                    Error = FString::Printf(TEXT("Duplicate pool room index %d."), Room.Index);
                    return false;
                }
                RoomIds.Add(Room.Index);
            }
            TSet<FIntPoint> Cells;
            for (const auto& Cell : Plan.Cells)
            {
                const FRoom* Room = Plan.FindRoom(Cell.Room);
                const FIntPoint Local = Room ? Cell.Coord - Room->Origin : FIntPoint(-1, -1);
                if (Cells.Contains(Cell.Coord) || !Room || Local.X < 0 || Local.Y < 0 || Local.X >= Room->Width || Local.Y >= Room->Depth)
                {
                    Error = FString::Printf(TEXT("Invalid owner or duplicate pool cell %s."), *Cell.Coord.ToString());
                    return false;
                }
                Cells.Add(Cell.Coord);
            }
            TSet<FEdgeKey> Edges;
            for (const auto& Edge : Plan.Edges)
            {
                const FIntPoint Delta = Edge.B - Edge.A;
                const FEdgeKey Key{Edge.A, Edge.B};
                if (!IsAdjacent(Delta) || Delta.X < 0 || Delta.Y < 0 || Edges.Contains(Key) ||
                    (!Cells.Contains(Key.A) && !Cells.Contains(Key.B)))
                {
                    Error = FString::Printf(TEXT("Invalid or duplicate pool edge %s → %s."), *Key.A.ToString(), *Key.B.ToString());
                    return false;
                }
                Edges.Add(Key);
            }
            for (const auto& Cell : Cells)
            {
                for (const auto Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
                {
                    if (Edges.Contains({Cell - Step, Cell}) && Edges.Contains({Cell, Cell + Step})) continue;
                    Error = FString::Printf(TEXT("The pool floor is missing a boundary at %s."), *Cell.ToString());
                    return false;
                }
            }
            return VerifyWalk(Plan, Plan.Route, TEXT("forward route"), Error, true) &&
                VerifyWalk(Plan, Plan.ReturnRoute, TEXT("return route"), Error, true) &&
                VerifyWalk(Plan, Plan.ApproachRoute, TEXT("approach"), Error, false) &&
                VerifyOutside(Plan, Cells, Error) && VerifyFloorProbes(Plan, Error) && VerifyGuidePaths(Plan, Error);
        }
    }

    const FCell* FPlan::FindCell(FIntPoint Coord) const
    {
        return Cells.FindByPredicate([Coord](const FCell& Cell) { return Cell.Coord == Coord; });
    }

    const FRoom* FPlan::FindRoom(int32 Index) const
    {
        return Rooms.FindByPredicate([Index](const FRoom& Room) { return Room.Index == Index; });
    }

    const FEdge* FPlan::FindEdge(FIntPoint A, FIntPoint B) const
    {
        if (B.X < A.X || B.Y < A.Y) Swap(A, B);
        return Edges.FindByPredicate([A, B](const FEdge& Edge) { return Edge.A == A && Edge.B == B; });
    }

    const FOutsideCell* FPlan::FindOutsideCell(FIntPoint Coord) const
    {
        return OutsideCells.FindByPredicate([Coord](const FOutsideCell& Cell) { return Cell.Coord == Coord; });
    }

    const FOutsideEdge* FPlan::FindOutsideEdge(FIntPoint A, FIntPoint B) const
    {
        if (B.X < A.X || B.Y < A.Y) Swap(A, B);
        return OutsideEdges.FindByPredicate([A, B](const FOutsideEdge& Edge) { return Edge.A == A && Edge.B == B; });
    }

    bool ParsePlan(const FString& Json, FPlan& Out, FString& Error)
    {
        Error.Reset();
        FObject Root;
        FPlan Parsed;
        FString Schema;
        int32 Version;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root ||
            !Root->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("frontrooms.unity.pool-route") ||
            !Int(Root, TEXT("schemaVersion"), Version) || Version != 1 ||
            !Root->TryGetStringField(TEXT("sourceCommit"), Parsed.SourceCommit) || !IsHex(Parsed.SourceCommit, 40) ||
            !Root->TryGetStringField(TEXT("unityVersion"), Parsed.UnityVersion) || Parsed.UnityVersion.IsEmpty() ||
            !Root->TryGetStringField(TEXT("planHash"), Parsed.PlanHash) || !IsHex(Parsed.PlanHash, 8) ||
            !Int(Root, TEXT("seed"), Parsed.Seed) || !Int(Root, TEXT("variant"), Parsed.Variant) ||
            Parsed.Variant < 0 || Parsed.Variant > 1 || !Int(Root, TEXT("floor"), Parsed.Floor) || Parsed.Floor != 3)
        {
            Error = TEXT("Expected a version 1 Unity pool route with source provenance, two supported variants and floor 3.");
            return false;
        }
        if (!Point(Root, TEXT("origin"), Parsed.Origin) || !Point(Root, TEXT("arrivalCell"), Parsed.ArrivalCell) ||
            !Point(Root, TEXT("arrivalDoor"), Parsed.ArrivalDoor) || !Point(Root, TEXT("entranceOutside"), Parsed.EntranceOutside) ||
            !Point(Root, TEXT("entranceIn"), Parsed.EntranceIn) || !Point(Root, TEXT("frontCell"), Parsed.FrontCell) ||
            !Point(Root, TEXT("exitCell"), Parsed.ExitCell))
        {
            Error = TEXT("The Unity pool route is missing an authored arrival, entrance or exit cell.");
            return false;
        }
        const auto ReadPoint = [](const FObject& Row, FIntPoint& Value) { return Point(Row, Value); };
        if (!Array(Root, TEXT("rooms"), Parsed.Rooms,
                [&Error](const FObject& Row, FRoom& Room) { return ReadRoom(Row, Room, Error); }, Error) ||
            !Array(Root, TEXT("cells"), Parsed.Cells, ReadCell, Error) ||
            !Array(Root, TEXT("edges"), Parsed.Edges, ReadEdge, Error) ||
            !Array(Root, TEXT("outsideCells"), Parsed.OutsideCells, ReadOutsideCell, Error, true) ||
            !Array(Root, TEXT("outsideEdges"), Parsed.OutsideEdges, ReadOutsideEdge, Error, true) ||
            !Array(Root, TEXT("floorProbes"), Parsed.FloorProbes, ReadFloorProbe, Error, true) ||
            !Array(Root, TEXT("focus"), Parsed.Focus, ReadFocus, Error) ||
            !Array(Root, TEXT("route"), Parsed.Route, ReadPoint, Error) ||
            !Array(Root, TEXT("returnRoute"), Parsed.ReturnRoute, ReadPoint, Error, true) ||
            !Array(Root, TEXT("approachRoute"), Parsed.ApproachRoute, ReadPoint, Error, true))
            return false;
        if (Root->HasField(TEXT("landing")))
        {
            FLanding Landing;
            if (!ReadLanding(ObjectAt(Root, TEXT("landing")), Landing))
            {
                Error = TEXT("Invalid authored pool fire-stair landing.");
                return false;
            }
            Parsed.Landing = Landing;
        }
        if (Root->HasField(TEXT("exit")))
        {
            FExit Exit;
            if (!ReadExit(ObjectAt(Root, TEXT("exit")), Exit))
            {
                Error = TEXT("Invalid authored pool EXIT reservation.");
                return false;
            }
            Parsed.Exit = Exit;
        }
        if (!VerifyPlan(Parsed, Error) || !VerifyIdentity(Root, Parsed, Error)) return false;
        Out = MoveTemp(Parsed);
        return true;
    }

    bool Load(const FString& Path, FPlan& Out, FString& Error)
    {
        FString Json;
        if (!FFileHelper::LoadFileToString(Json, *Path))
        {
            Error = FString::Printf(TEXT("Could not read the Unity pool route %s."), *Path);
            return false;
        }
        return ParsePlan(Json, Out, Error);
    }
}
