#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsProceduralWorld.h"

#include "../../../UnrealCore/FrontRoomsRelaySteering.hpp"
#include "../../../UnrealCore/FrontRoomsRoomFurnishing.hpp"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayTestAccess.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace frontrooms::migration;
    using FPursuer = FFrontRoomsRelayBraceTestAccess;
    namespace Relay = frontrooms::migration::relay;
    constexpr double Tile = MapConstants::CellSizeMeters * 100.0;
    constexpr float Frame = 1.f / 60.f;
    constexpr float ChaseSpeedCm = 430.f;

    FIntPoint CellAt(FVector Where) { return {FMath::FloorToInt32(Where.Y / Tile), FMath::FloorToInt32(Where.X / Tile)}; }
    FVector Middle(FIntPoint Cell) { return {(Cell.Y + .5) * Tile, (Cell.X + .5) * Tile, 0.0}; }
    FVector Toward(FIntPoint From, FIntPoint To) { return (Middle(To) - Middle(From)).GetSafeNormal2D(); }
    Relay::Point Metres(FVector Where) { return {float(Where.Y * .01), float(Where.Z * .01), float(Where.X * .01)}; }
    FVector Centimetres(Relay::Point Where) { return {Where.z * 100.0, Where.x * 100.0, Where.y * 100.0}; }

    // A furnished cell, the opening it comes in by and the one it leaves by, with furniture across the straight line.
    struct FBlockedWay
    {
        FIntPoint From, Room, To;
        FString Furniture;
        double StraightCm = 0.0;
    };

    struct FPassage
    {
        bool bThrough = false;
        float Seconds = 0.f, StoodStill = 0.f;
        int32 PassedThrough = 0;
        float DepthCm = 0.f, SlowestMs = 0.f;
        FString Into;
        FVector Deepest = FVector::ZeroVector;
        bool bInWall = false, bTooFast = false;
    };

    FPassage Cross(AFrontRoomsProceduralWorld& Map, AFrontRoomsRelayActor& Body, const FBlockedWay& Way)
    {
        const FVector In = Toward(Way.From, Way.Room), Out = Toward(Way.Room, Way.To);
        FPassage Result;
        FPursuer::StageWalk(Map, Body, FPursuer::Crossing(Map, Way.From, Way.Room) + In * 35.0, In);
        FPursuer::PlanWalk(Map, FPursuer::Crossing(Map, Way.Room, Way.To) + Out * 60.0);
        FVector Held = Body.GetActorLocation();
        float Still = 0.f;
        for (; Result.Seconds < 6.f; Result.Seconds += Frame)
        {
            const FVector Before = Body.GetActorLocation();
            const double Started = FPlatformTime::Seconds();
            FPursuer::Walk(Map, ChaseSpeedCm, Frame);
            Result.SlowestMs = FMath::Max(Result.SlowestMs, float((FPlatformTime::Seconds() - Started) * 1000.));
            const FVector Now = Body.GetActorLocation();
            Result.bTooFast |= FVector::Dist2D(Before, Now) > ChaseSpeedCm * Frame + .1;
            Result.bInWall |= !FPursuer::Fits(Map, Now, false);
            FString Into;
            if (const float Depth = FPursuer::IsPassingThrough(Map) ? 0.f : FPursuer::DepthCm(Map, Now, &Into); Depth > Result.DepthCm)
            {
                Result.DepthCm = Depth;
                Result.Into = Into;
                Result.Deepest = Now;
            }
            Still = FVector::Dist2D(Held, Now) < 10.0 ? Still + Frame : 0.f;
            if (Still == 0.f) Held = Now;
            Result.StoodStill = FMath::Max(Result.StoodStill, Still);
            if (CellAt(Now) == Way.To)
            {
                Result.bThrough = true;
                break;
            }
        }
        Result.PassedThrough = FPursuer::CountPassesThrough(Map);
        return Result;
    }

    TArray<GridCoord> FindOffices(const FFrontRoomsModuleCatalog& Catalog, int32 Seed, int32 Count)
    {
        MapGenerator Generator(Catalog.Settings(Seed), Catalog.Modules);
        TArray<GridCoord> Found;
        for (int32 Y = -5; Y <= 5 && Found.Num() < Count; ++Y)
            for (int32 X = -5; X <= 5 && Found.Num() < Count; ++X)
            {
                const auto Chunk = Generator.Generate({X, Y}, 0, 1);
                for (size_t Index = 0; Index < Chunk.rooms.size(); ++Index)
                    if (PlanRoomFurnishing(Generator, Chunk, Index).kind == RoomFillKind::Office)
                    {
                        Found.Add({X, Y});
                        break;
                    }
            }
        return Found;
    }

    TArray<FBlockedWay> FindBlockedWays(const AFrontRoomsProceduralWorld& Map, GridCoord Chunk)
    {
        TArray<FBlockedWay> Ways;
        constexpr int32 Cells = MapConstants::ChunkCells;
        const FIntPoint Steps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int32 Index = 0; Index < Cells * Cells; ++Index)
        {
            const FIntPoint Room{Chunk.x * Cells + Index % Cells, Chunk.y * Cells + Index / Cells};
            for (const FIntPoint A : Steps)
                for (const FIntPoint B : Steps)
                {
                    if (A == B || !FPursuer::CanWalk(Map, Room + A, Room) || !FPursuer::CanWalk(Map, Room, Room + B)) continue;
                    const FVector From = FPursuer::Crossing(Map, Room + A, Room) + Toward(Room + A, Room) * 35.0;
                    const FVector To = FPursuer::Crossing(Map, Room, Room + B) + Toward(Room, Room + B) * 35.0;
                    FBlockedWay Way{Room + A, Room, Room + B};
                    if (!FPursuer::Fits(Map, From, true) || FPursuer::IsClear(Map, From, To, true, &Way.Furniture)) continue;
                    // The furniture is in the way, not the wall beside the opening.
                    if (!FPursuer::IsClear(Map, From, To, false)) continue;
                    Way.StraightCm = FVector::Dist2D(From, To);
                    Ways.Add(MoveTemp(Way));
                }
        }
        return Ways;
    }

    // Someone who runs a way through the rooms and steps round the furniture as well as the pursuer does.
    struct FRunner
    {
        TArray<FIntPoint> Way;
        int32 Next = 1;
        FVector Feet = FVector::ZeroVector;
        Relay::RelaySteering Steering;
        float SpeedCm = 0.f;

        // False at the end of its way.
        bool Step(const AFrontRoomsProceduralWorld& Map)
        {
            const Relay::SteeringProbe Probe{
                [&](Relay::Point At, bool bFurniture) { return FPursuer::Fits(Map, Centimetres(At), bFurniture); },
                [&](Relay::Point From, Relay::Point To, bool bFurniture)
                {
                    return FPursuer::IsClear(Map, Centimetres(From), Centimetres(To), bFurniture);
                },
                [](GridCoord) { return true; }};
            while (Way.IsValidIndex(Next) && Way[Next] == CellAt(Feet)) ++Next;
            if (!Way.IsValidIndex(Next)) return false;
            const FIntPoint From = Way[Next - 1], To = Way[Next];
            Relay::Point At = Metres(Feet);
            Steering.Move(At, Metres(FPursuer::Crossing(Map, From, To) + Toward(From, To) * 35.0), SpeedCm * Frame * .01f,
                Frame, false, GridCoord{To.X, To.Y}, Probe);
            Feet = Centimetres(At);
            return true;
        }
    };

    struct FChases
    {
        int32 Run = 0, Caught = 0;
        double GapCm = 0.0;
    };

    void Chase(AFrontRoomsProceduralWorld& Map, AFrontRoomsRelayActor& Body, const TArray<FIntPoint>& Way, float RunnerCm,
        FChases& Tally)
    {
        FRunner Runner;
        Runner.Way = Way;
        Runner.SpeedCm = RunnerCm;
        const FVector Start = FPursuer::Crossing(Map, Way[0], Way[1]) + Toward(Way[0], Way[1]) * 35.0;
        Runner.Feet = Start;
        FPursuer::StageWalk(Map, Body, Start, Toward(Way[0], Way[1]));
        // It sets out when the runner has a lead of a room and a half.
        double Lead = 0.0;
        FIntPoint Seen = Way[0];
        bool bCaught = false;
        for (float Seconds = 0.f; Seconds < 40.f && !bCaught; Seconds += Frame)
        {
            const FVector Before = Runner.Feet;
            if (!Runner.Step(Map)) break;
            Lead += FVector::Dist2D(Before, Runner.Feet);
            if (Lead < 450.0) continue;
            if (const FIntPoint Now = CellAt(Runner.Feet); Now != Seen)
            {
                Seen = Now;
                FPursuer::PlanWalk(Map, Runner.Feet);
            }
            FPursuer::Walk(Map, ChaseSpeedCm, Frame);
            bCaught = FVector::Dist2D(Body.GetActorLocation(), Runner.Feet) < 70.0;
        }
        // One that had to run through furniture itself tells nothing.
        if (Runner.Steering.Ghosts() > 0) return;
        ++Tally.Run;
        Tally.Caught += bCaught;
        Tally.GapCm += bCaught ? 0.0 : FVector::Dist2D(Body.GetActorLocation(), Runner.Feet);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayFurnitureTest, "FrontRooms.Relay.Furniture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayFurnitureTest::RunTest(const FString&)
{
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!TestTrue(FString::Printf(TEXT("Load the authored room catalog: %s"), *Error),
        FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))) return false;
    auto* Plain = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Relay.PlainWalk"));
    if (!TestNotNull(TEXT("The walk without a way round furniture is there to compare"), Plain)) return false;
    ON_SCOPE_EXIT { Plain->Set(0, ECVF_SetByCode); };

    // Between two free nodes of the way round, a quarter of a metre apart, the corner of a desk may stand this far into the body
    // (30 cm - sqrt(30^2 - 12.5^2)): the original takes such a step without a second look.
    constexpr float TouchCm = 2.7f;
    int32 Ways = 0, Offices = 0, Stopped[2] = {}, Walls = 0, Inside = 0, Fast = 0, PassedThrough = 0;
    float Slowest = 0.f, SlowestMs = 0.f, Deepest = 0.f;
    TMap<FString, int32> Stoppers;
    FChases Chases[2][2];
    constexpr float RunnerCm[] = {360.f, 480.f};
    for (const int32 Seed : {2554, 20656951})
    {
        for (const GridCoord Office : FindOffices(Catalog, Seed, 3))
        {
            UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!TestNotNull(TEXT("Office world"), World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            ON_SCOPE_EXIT
            {
                World->DestroyWorld(false);
                GEngine->DestroyWorldContext(World);
            };
            auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
            auto* Body = World->SpawnActor<AFrontRoomsRelayActor>();
            if (!TestTrue(TEXT("The map and the pursuer stand"), Map && Body)) return false;
            Map->Seed = Seed;
            Map->ChunkRadius = 1;
            Map->bUseAuthoredModules = true;
            Map->bFollowPlayer = false;
            const FIntPoint Centre{Office.x * MapConstants::ChunkCells + MapConstants::ChunkCells / 2,
                Office.y * MapConstants::ChunkCells + MapConstants::ChunkCells / 2};
            if (!TestTrue(TEXT("The office and the rooms round it stream"), Map->RefreshAtWorldLocation(Middle(Centre)))) return false;
            ++Offices;
            FPursuer::StageWalk(*Map, *Body, Middle(Centre), FVector::ForwardVector);

            for (const FBlockedWay& Way : FindBlockedWays(*Map, Office))
            {
                ++Ways;
                Plain->Set(1, ECVF_SetByCode);
                const FPassage Before = Cross(*Map, *Body, Way);
                Plain->Set(0, ECVF_SetByCode);
                const FPassage After = Cross(*Map, *Body, Way);
                Stopped[0] += !Before.bThrough;
                Stopped[1] += !After.bThrough;
                if (!Before.bThrough) ++Stoppers.FindOrAdd(Way.Furniture);
                Walls += After.bInWall;
                Inside += After.DepthCm >= TouchCm;
                Deepest = FMath::Max(Deepest, After.DepthCm);
                SlowestMs = FMath::Max(SlowestMs, After.SlowestMs);
                Fast += After.bTooFast;
                PassedThrough += After.PassedThrough > 0;
                if (After.bThrough) Slowest = FMath::Max(Slowest, After.Seconds - float(Way.StraightCm) / ChaseSpeedCm);
                if (!After.bThrough || After.bInWall || After.DepthCm > 0.f)
                    AddInfo(FString::Printf(TEXT("seed %d, %s to %s to %s past %s: through %d, still %.1f s, wall %d, %.3f cm into %s at %s"),
                        Seed, *Way.From.ToString(), *Way.Room.ToString(), *Way.To.ToString(), *Way.Furniture, After.bThrough,
                        After.StoodStill, After.bInWall, After.DepthCm, *After.Into, *After.Deepest.ToCompactString()));
            }

            // Chases of a dozen rooms from the office on, the same ones with and without the way round.
            FRandomStream Random(Seed + Office.x * 31 + Office.y);
            const FIntPoint Steps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int32 Attempt = 0, Good = 0; Attempt < 200 && Good < 12; ++Attempt)
            {
                TArray<FIntPoint> Way{Centre + FIntPoint(Random.RandRange(-3, 3), Random.RandRange(-3, 3))};
                while (Way.Num() < 13)
                {
                    TArray<FIntPoint, TInlineAllocator<4>> Open;
                    for (const FIntPoint Step : Steps)
                        if (!Way.Contains(Way.Last() + Step) && FPursuer::CanWalk(*Map, Way.Last(), Way.Last() + Step)) Open.Add(Way.Last() + Step);
                    if (Open.IsEmpty()) break;
                    Way.Add(Open[Random.RandHelper(Open.Num())]);
                }
                if (Way.Num() < 13 || !FPursuer::Fits(*Map, FPursuer::Crossing(*Map, Way[0], Way[1]) + Toward(Way[0], Way[1]) * 35.0, true)) continue;
                ++Good;
                for (int32 Runner = 0; Runner < 2; ++Runner)
                    for (int32 Mode = 0; Mode < 2; ++Mode)
                    {
                        Plain->Set(Mode == 0, ECVF_SetByCode);
                        Chase(*Map, *Body, Way, RunnerCm[Runner], Chases[Runner][Mode]);
                    }
                Plain->Set(0, ECVF_SetByCode);
            }
        }
    }

    Stoppers.ValueSort([](int32 A, int32 B) { return A > B; });
    FString Names;
    for (const auto& Stopper : Stoppers) Names += FString::Printf(TEXT(" %s %d"), *Stopper.Key, Stopper.Value);
    AddInfo(FString::Printf(TEXT("%d ways through the rooms of %d offices have furniture across them. Sliding alone stops at %d (%s ). "
        "With the way round it stops at %d, passes through at %d, and loses at most %.2f s and grazes a corner by at most %.2f cm. Its slowest step takes %.2f ms."), Ways,
        Offices, Stopped[0], *Names, Stopped[1], PassedThrough, Slowest, Deepest, SlowestMs));
    for (int32 Runner = 0; Runner < 2; ++Runner)
    {
        const auto& Before = Chases[Runner][0];
        const auto& After = Chases[Runner][1];
        AddInfo(FString::Printf(TEXT("Runner at %.1f m/s: caught %d of %d before, %d of %d after; the others are %.1f m ahead before, %.1f m after."),
            RunnerCm[Runner] * .01f, Before.Caught, Before.Run, After.Caught, After.Run,
            Before.GapCm * .01 / FMath::Max(1, Before.Run - Before.Caught), After.GapCm * .01 / FMath::Max(1, After.Run - After.Caught)));
    }
    TestTrue(TEXT("The offices have furniture between their openings"), Ways >= 10);
    TestEqual(TEXT("It gets past every piece of furniture"), Stopped[1], 0);
    TestEqual(TEXT("It never stands in a wall"), Walls, 0);
    TestEqual(TEXT("It stands in furniture only where there is no way round"), Inside, 0);
    TestEqual(TEXT("A way round is no faster than the straight one"), Fast, 0);
    return true;
}
#endif
