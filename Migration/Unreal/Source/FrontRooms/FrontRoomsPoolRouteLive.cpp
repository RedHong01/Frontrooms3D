#include "FrontRoomsPoolRouteLive.h"

#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsPoolRouteNative.h"
#include "../../../UnrealCore/FrontRoomsMapArch.hpp"
#include "../../../UnrealCore/FrontRoomsPoolPlanner.hpp"

namespace FrontRoomsPoolRoute
{
    namespace
    {
        using namespace frontrooms::migration;
        namespace Pool = frontrooms::migration::pool;
        constexpr CellRect ArrivalArea{4, 4, 1, 1};
        constexpr GridCoord Arrival{4, 4};
        constexpr GridCoord ArrivalDoor{4, 5};
        constexpr TCHAR StructuresProfileGuid[] = TEXT("726f5ecc3eaf749f3a6b366658c4638c");

        FIntPoint Point(GridCoord At) { return {At.x, At.y}; }
        bool ByCell(FIntPoint A, FIntPoint B) { return A.Y != B.Y ? A.Y < B.Y : A.X < B.X; }

        int32 Local(GridCoord Cell, GridCoord Chunk)
        {
            const auto Origin = MapGenerator::Cell(Chunk, 0, 0);
            return LocalIndex(Cell.x - Origin.x, Cell.y - Origin.y);
        }

        bool ReadApproach(Pool::PoolMapCache& Cache, const Pool::PoolPlan& Source,
            TArray<FIntPoint>& Out, FString& Error)
        {
            const auto Distances = Pool::pool_planner_detail::WalkDistances(
                Cache, ArrivalArea, ArrivalDoor, Source.exit, Pool::PoolBandMax);
            auto At = Source.entranceOutside;
            const auto Found = Distances.find(Pool::pool_planner_detail::Key(At));
            if (Found == Distances.end() || Found->second != Source.walkToEntrance)
            {
                Error = TEXT("The runtime pool cache could not reproduce the accepted outside walk distance.");
                return false;
            }
            TArray<FIntPoint> Reverse;
            Reverse.Add(Point(At));
            for (int32 Steps = Found->second; At != ArrivalDoor; --Steps)
            {
                bool bFound = false;
                for (const auto Side : Pool::WalkSteps)
                {
                    const GridCoord Next{At.x + Side.x, At.y + Side.y};
                    const auto Shorter = Distances.find(Pool::pool_planner_detail::Key(Next));
                    if (Shorter == Distances.end() || Shorter->second != Steps - 1 ||
                        !Pool::Walkable(Cache.Edge(At, Next)))
                        continue;
                    At = Next;
                    Reverse.Add(Point(At));
                    bFound = true;
                    break;
                }
                if (!bFound)
                {
                    Error = TEXT("The runtime pool approach has no predecessor on the original outward walk.");
                    return false;
                }
            }
            for (int32 Index = Reverse.Num() - 1; Index >= 0; --Index) Out.Add(Reverse[Index]);
            return true;
        }

        FOutsideEdge ReadOutsideEdge(Pool::PoolMapCache& Cache, const Pool::PoolPlan& Source, GridCoord A, GridCoord B)
        {
            FOutsideEdge Edge;
            Edge.A = Point(A);
            Edge.B = Point(B);
            Edge.Kind = Edge.CacheKind = Cache.Edge(A, B);
            const auto AChunk = MapGenerator::ChunkOf(A);
            const auto HeightA = Cache.Get(AChunk).height[Local(A, AChunk)];
            Edge.Height = FMath::Max(MapConstants::CeilingMeters(HeightA), MapConstants::CeilingMeters(Cache.ZoneOf(B).height));
            if (A == Arrival || B == Arrival)
            {
                Edge.Kind = EdgeKind::Wall;
                const bool bNorthWall = A == Arrival && B == ArrivalDoor;
                Edge.Height = bNorthWall ? MapConstants::CeilingMeters(ZoneHeight::Standard)
                    : MapConstants::CeilingMeters(Cache.ZoneOf(A == Arrival ? B : A).height);
                Edge.Role = FName(bNorthWall ? TEXT("arrivalWall") : TEXT("startWall"));
                return Edge;
            }
            if (A == Source.entranceOutside && B == Source.entranceIn)
                Edge.Role = FName(TEXT("entrance"));

            switch (Edge.Kind)
            {
            case EdgeKind::Arch:
            {
                const auto* PlanEdge = Source.edges.Find(A, B);
                const float Width = PlanEdge && PlanEdge->record ? PlanEdge->record->archWidth : 0.f;
                const auto Span = MapArchOpening(Cache.Seed(), A, B, Width);
                Edge.OpeningWidth = Span.width;
                Edge.OpeningCenter = Span.center;
                Edge.OpeningTop = FMath::Min(2.2f, Edge.Height - .2f);
                break;
            }
            case EdgeKind::Door:
                Edge.OpeningCenter = MapConstants::CellSizeMeters * .5f;
                Edge.OpeningWidth = 1.f;
                Edge.OpeningTop = 2.1f;
                break;
            case EdgeKind::Window:
                Edge.OpeningCenter = MapConstants::CellSizeMeters * .5f;
                Edge.OpeningWidth = 1.4f;
                Edge.OpeningTop = 2.f;
                Edge.Sill = .35f;
                break;
            default:
                break;
            }
            return Edge;
        }

        void ReadOutside(Pool::PoolMapCache& Cache, const Pool::PoolPlan& Source, FPlan& Plan)
        {
            TSet<FIntPoint> Chunks;
            for (const auto At : Plan.ApproachRoute)
            {
                const auto Chunk = MapGenerator::ChunkOf({At.X, At.Y});
                if (std::find(Source.recipe.chunks.begin(), Source.recipe.chunks.end(), Chunk) == Source.recipe.chunks.end())
                    Chunks.Add(Point(Chunk));
            }
            TSet<uint64> Seen;
            constexpr int32 Side = MapConstants::ChunkCells;
            for (const auto At : Chunks)
            {
                const GridCoord Chunk{At.X, At.Y};
                const auto& Snapshot = Cache.Get(Chunk);
                for (int32 Y = 0; Y < Side; ++Y)
                for (int32 X = 0; X < Side; ++X)
                {
                    const auto Cell = MapGenerator::Cell(Chunk, X, Y);
                    const int32 Index = LocalIndex(X, Y);
                    Plan.OutsideCells.Add({Point(Cell), Cache.ZoneOf(Cell).theme, Snapshot.height[Index],
                        Snapshot.lamp[Index], ArrivalArea.Contains(Cell.x, Cell.y)});
                    for (const auto Step : Pool::WalkSteps)
                    {
                        GridCoord A = Cell, B{Cell.x + Step.x, Cell.y + Step.y};
                        if (B.x < A.x || B.y < A.y) std::swap(A, B);
                        const uint64 Key = MapGenerator::EdgeId(A, B.x > A.x);
                        if (Seen.Contains(Key)) continue;
                        Seen.Add(Key);
                        Plan.OutsideEdges.Add(ReadOutsideEdge(Cache, Source, A, B));
                    }
                }
            }
            Plan.OutsideCells.Sort([](const FOutsideCell& A, const FOutsideCell& B) { return ByCell(A.Coord, B.Coord); });
            Plan.OutsideEdges.Sort([](const FOutsideEdge& A, const FOutsideEdge& B)
            {
                return A.A != B.A ? ByCell(A.A, B.A) : ByCell(A.B, B.B);
            });
        }
    }

    bool BuildNativeScene4(const FString& LibraryJson, const FString& CatalogJson, int32 Requested,
        FPlan& A, FPlan& B, int32& Attempts, FString& Error)
    {
        FFrontRoomsPoolRuntimeLibrary Library;
        FFrontRoomsModuleCatalog Catalog;
        if (!FFrontRoomsPoolRuntimeLibrary::Parse(LibraryJson, Library, Error) ||
            !FFrontRoomsModuleCatalog::Parse(CatalogJson, Catalog, Error))
            return false;
        if (!Catalog.SourceCommit.Equals(Library.SourceCommit, ESearchCase::IgnoreCase) ||
            Catalog.UnityVersion != Library.UnityVersion ||
            !Catalog.ProfileGuid.Equals(StructuresProfileGuid, ESearchCase::IgnoreCase))
        {
            Error = TEXT("The pool module library and Scene 4 base catalog must share the original Unity version and source revision.");
            return false;
        }
        const auto MakeCache = [&Catalog](int32 Seed, int32 Tier)
        {
            return Pool::PoolMapCache(MapGenerator(Catalog.Settings(Seed), Catalog.Modules), Tier);
        };
        const auto Search = Pool::FindScene4PoolSeed(MakeCache, Library.RecipeModules,
            Library.Modules, Requested, ArrivalArea, ArrivalDoor);
        if (!Search.variants)
        {
            Error = UTF8_TO_TCHAR(Search.error.c_str());
            return false;
        }

        FPlan BuiltA, BuiltB;
        const auto Build = [&](const Pool::PoolPlan& Source, int32 Variant, FPlan& Out)
        {
            if (!BuildNativeInterior(Source.recipe, Source.edges, Library, Source.seed, Variant,
                    Source.walkToEntrance, Out, Error))
                return false;
            if (!Out.Exit || Out.Exit->Distance != Source.exitDistance ||
                Out.PlanHash != FString::Printf(TEXT("%08x"), Source.identity))
            {
                Error = TEXT("The rendered pool interior and accepted topology disagree on the EXIT or plan hash.");
                return false;
            }
            auto Cache = MakeCache(Source.seed, Pool::PoolFloor);
            Cache.SetPool(Source.overlay);
            if (!ReadApproach(Cache, Source, Out.ApproachRoute, Error)) return false;
            ReadOutside(Cache, Source, Out);
            return true;
        };
        if (!Build(Search.variants->first, 0, BuiltA) || !Build(Search.variants->second, 1, BuiltB))
            return false;
        Attempts = static_cast<int32>(Search.attempts.size());
        A = MoveTemp(BuiltA);
        B = MoveTemp(BuiltB);
        return true;
    }

    bool VerifyNativeScene4(const FPlan& Unity, const FPlan& Native, FString& Error)
    {
        if (!VerifyNativeInterior(Unity, Native, Error)) return false;
        if (!Unity.SourceCommit.Equals(Native.SourceCommit, ESearchCase::IgnoreCase) ||
            Unity.UnityVersion != Native.UnityVersion || Unity.ApproachRoute != Native.ApproachRoute ||
            Unity.OutsideCells.Num() != Native.OutsideCells.Num() || Unity.OutsideEdges.Num() != Native.OutsideEdges.Num())
        {
            Error = FString::Printf(TEXT("Native pool variant %d differs from Unity in its outside walk or provenance."), Unity.Variant);
            return false;
        }
        for (int32 Index = 0; Index < Unity.OutsideCells.Num(); ++Index)
        {
            const auto& A = Unity.OutsideCells[Index];
            const auto& B = Native.OutsideCells[Index];
            if (A.Coord == B.Coord && A.Theme == B.Theme && A.Height == B.Height &&
                A.Lamp == B.Lamp && A.bReserved == B.bReserved) continue;
            Error = FString::Printf(TEXT("Native pool outside cache cell %s differs from Unity."), *A.Coord.ToString());
            return false;
        }
        constexpr float Tolerance = .00005f;
        for (int32 Index = 0; Index < Unity.OutsideEdges.Num(); ++Index)
        {
            const auto& A = Unity.OutsideEdges[Index];
            const auto& B = Native.OutsideEdges[Index];
            if (A.A == B.A && A.B == B.B && A.Kind == B.Kind && A.CacheKind == B.CacheKind && A.Role == B.Role &&
                FMath::IsNearlyEqual(A.Height, B.Height, Tolerance) && FMath::IsNearlyEqual(A.Sill, B.Sill, Tolerance) &&
                FMath::IsNearlyEqual(A.OpeningWidth, B.OpeningWidth, Tolerance) &&
                FMath::IsNearlyEqual(A.OpeningCenter, B.OpeningCenter, Tolerance) &&
                FMath::IsNearlyEqual(A.OpeningTop, B.OpeningTop, Tolerance)) continue;
            Error = FString::Printf(TEXT("Native pool outside cache edge %s-%s differs from Unity."),
                *A.A.ToString(), *A.B.ToString());
            return false;
        }
        return true;
    }
}
