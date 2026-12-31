#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsRunRecords.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsRelayPace.hpp"
#include "../../../UnrealCore/FrontRoomsRelayTraces.hpp"
#include "../../../UnrealCore/FrontRoomsRelayWay.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsWayCueToward.hpp"

namespace
{
    // Floor 1 of the campaign's seed in a world of its own, and a first person player in it, moved on by hand.
    struct FRelayFloor
    {
        using GridCoord = frontrooms::migration::GridCoord;
        static constexpr double Tile = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
        static constexpr float Step = .1f;

        UWorld* World = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        AFrontRoomsProceduralPreviewCharacter* Player = nullptr;
        UFrontRoomsRelayRuntimeComponent* Relay = nullptr;

        ~FRelayFloor()
        {
            if (!World) return;
            // A broken door holds on to its own materials until its play ends.
            World->EndPlay(EEndPlayReason::Quit);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Open(FAutomationTestBase& Test, const FFrontRoomsGameRules& Rules, GridCoord Stand)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("World for a visit"), World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            World->InitializeActorsForPlay(FURL());
            World->GetWorldSettings()->NotifyBeginPlay();
            Map = World->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(), FTransform::Identity);
            if (!Test.TestNotNull(TEXT("Streamed campaign"), Map)) return false;
            Map->Seed = 20656951;
            Map->ChunkRadius = 2;
            Map->bUseAuthoredModules = Map->bUseReceptionOpening = Map->bUseExitSequence = true;
            Map->Rules = Rules;
            Map->FinishSpawning(FTransform::Identity);
            if (!Test.TestEqual(TEXT("Chunks of floor 1"), Map->GetLoadedChunkCount(), 25)) return false;
            const FVector Door = Map->GetEntranceWorldLocation(), North = Map->GetActorForwardVector();
            for (const double At : {-130., -90.}) Map->UpdateOpeningEntrance(Door + North * At, Step);
            for (const double At : {-45., 410.})
                for (int32 Count = 0; Count < 12; ++Count) Map->UpdateOpeningEntrance(Door + North * At, Step);
            if (!Test.TestTrue(TEXT("The entrance is sealed behind the player"), Map->IsEntranceSealed())) return false;

            FActorSpawnParameters Always;
            Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Middle(Stand) + FVector(0., 0., 88.), FRotator::ZeroRotator, Always);
            auto* Controller = World->SpawnActor<APlayerController>();
            if (!Test.TestTrue(TEXT("First person player"), Player && Controller)) return false;
            World->AddController(Controller);
            Controller->Possess(Player);
            Relay = Map->GetRelay();
            return Test.TestTrue(TEXT("The floor builds round the player"), Relay && Map->RefreshAtWorldLocation(Middle(Stand)));
        }

        FVector Middle(GridCoord Cell) const
        {
            return Map->GetActorTransform().TransformPosition(FVector(Cell.y + .5, Cell.x + .5, 0.) * Tile);
        }
        FIntPoint CellAt(FVector At) const
        {
            const FVector Local = Map->GetActorTransform().InverseTransformPosition(At) / Tile;
            return FIntPoint(FMath::FloorToInt32(Local.Y), FMath::FloorToInt32(Local.X));
        }

        void Tick() const
        {
            Map->TickActor(Step, LEVELTICK_All, Map->PrimaryActorTick);
            for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It) It->TickActor(Step, LEVELTICK_All, It->PrimaryActorTick);
        }

        // To the cell furthest along the Relay's way and from where it was called to.
        GridCoord StepAside(GridCoord From, GridCoord Called) const
        {
            GridCoord Hidden = From;
            double Furthest = 0.;
            for (int32 Y = From.y - 14; Y <= From.y + 14; ++Y)
                for (int32 X = From.x - 14; X <= From.x + 14; ++X)
                {
                    const float Metres = Map->RelayWayMetres({X, Y}, false);
                    const double Away = Metres + 3. * FMath::Sqrt(FMath::Square(double(X - Called.x)) + FMath::Square(double(Y - Called.y)));
                    if (Metres < frontrooms::migration::relay::Unreachable && Away > Furthest)
                    {
                        Furthest = Away;
                        Hidden = {X, Y};
                    }
                }
            Player->SetActorLocation(Middle(Hidden) + FVector(0., 0., 88.), false, nullptr, ETeleportType::TeleportPhysics);
            return Hidden;
        }
    };
}

// What a visit of the Relay leaves in a built floor: the lamps and arrows round it, the traces behind it, the rules a player keeps.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayOfAWorldTest, "FrontRooms.Rules.Relay.World",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayOfAWorldTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    using ERule = run_records::Rule;
    constexpr float Step = FRelayFloor::Step;
    // On floor 1 of the seed: a hall the Relay is called to, and one 38 m away where the player waits for it to step in.
    constexpr GridCoord Called{143, 79}, Stand{134, 70};

    FRelayFloor Floor;
    if (!Floor.Open(*this, FFrontRoomsGameRules::Current(), Stand)) return false;
    auto* Map = Floor.Map;
    auto* Relay = Floor.Relay;
    auto* Player = Floor.Player;
    const auto Middle = [&](GridCoord Cell) { return Floor.Middle(Cell); };
    const auto CellAt = [&](FVector At) { return Floor.CellAt(At); };
    const auto Tick = [&] { Floor.Tick(); };
    const auto CountRestless = [&]
    {
        int32 Restless = 0;
        for (int32 Y = -20; Y <= 20; ++Y)
            for (int32 X = -20; X <= 20; ++X)
            {
                using EMeaning = lamps::LampMeaning;
                const auto Meaning = Map->GetLampNow({Stand.x + X, Stand.y + Y}).meaning;
                Restless += Meaning != EMeaning::None && Meaning != EMeaning::Steady && Meaning != EMeaning::Dim;
            }
        return Restless;
    };
    const auto IsOut = [&] { return Map->ReadRelayWay() == nullptr; };
    const auto CallAndWait = [&]
    {
        Relay->HoldFirstCall(false);
        if (!Relay->ForceCall(Middle(Called), 0, relay::Cause::Device, true)) return false;
        for (int32 Count = 0; Count < 400 && !Relay->IsReleased(); ++Count) Tick();
        return Relay->IsReleased();
    };

    Tick();
    const auto* Records = Map->GetRunRecords();
    const auto* Traces = Map->GetRelayTraces();
    if (!TestTrue(TEXT("Records and traces are kept"), Records && Traces)) return false;
    TestTrue(TEXT("A first run knows no rule and has been on no other floor"), Records->Learned().empty() && Records->Deepest() == 1);
    TestTrue(TEXT("With the Relay away nothing points at it"), IsOut() && CountRestless() == 0 && !Traces->Live());

    TArray<relay::TraceEvent> Left;
    TSet<FIntPoint> Walked;
    TArray<TPair<EFrontRoomsRelayRigState, float>> States;
    int32 Strangers = 0;
    const FDelegateHandle Listener = Map->OnRelayTrace.AddLambda([&](const relay::TraceEvent& Event)
    {
        if (Event.kind != relay::TraceEvent::Kind::Left) return;
        Left.Add(Event);
        const auto Area = Traces->Areas().find(Event.area);
        Strangers += Area == Traces->Areas().end() || std::none_of(Area->second.cells.begin(), Area->second.cells.end(),
            [&](GridCoord Cell) { return Walked.Contains({Cell.x, Cell.y}); });
    });
    ON_SCOPE_EXIT { Map->OnRelayTrace.Remove(Listener); };

    if (!TestTrue(TEXT("The call brings the Relay in"), CallAndWait())) return false;
    // The first visit begins near the player. Out of its way it finds nobody and has to leave by itself.
    const GridCoord Hidden = Floor.StepAside(Stand, Called);
    int32 Ticks = 0, Lost = 0, NoSquare = 0, MostLamps = 0, MostSquares = 0;
    for (; Ticks < 2400 && Relay->IsReleased() && !Map->IsRelayCaught(); ++Ticks)
    {
        const FIntPoint At = CellAt(Relay->ReadRigFrame().Feet);
        Walked.Add(At);
        if (States.IsEmpty() || States.Last().Key != Relay->ReadRigFrame().State) States.Emplace(Relay->ReadRigFrame().State, Ticks * Step);
        Tick();
        if (!Relay->IsReleased()) break;
        Lost += !(Map->RelayWayMetres(CellAt(Relay->ReadRigFrame().Feet), false) <= 3.f);
        if (Ticks % 10 == 9) MostLamps = FMath::Max(MostLamps, CountRestless());
        if (const auto* Squares = Map->GetWarnSquares())
        {
            NoSquare += !Squares->Contains({At.X, At.Y});
            MostSquares = FMath::Max(MostSquares, static_cast<int32>(Squares->Size()));
        }
    }
    AddInfo(FString::Printf(TEXT("A visit of %.0f s over %d cells, the player at %d,%d: %d traces left, at most %d lamps restless and %d squares gray"),
        Ticks * Step, Walked.Num(), Hidden.x, Hidden.y, Left.Num(), MostLamps, MostSquares));
    AddInfo(TEXT("What it did, by second: ") + FString::JoinBy(States, TEXT(", "), [](const auto& Entry)
    {
        constexpr const TCHAR* Names[] = {TEXT("dormant"), TEXT("listen"), TEXT("hunt"), TEXT("search"), TEXT("chase"),
            TEXT("break door"), TEXT("wander"), TEXT("away"), TEXT("arrive"), TEXT("withdraw")};
        return FString::Printf(TEXT("%.0f %s"), Entry.Value, Names[static_cast<int32>(Entry.Key)]);
    }));
    TestFalse(TEXT("The Relay ends its visit on its own"), Relay->IsReleased() || Map->IsRelayCaught());
    TestEqual(TEXT("Frames in which its way does not start where it stands"), Lost, 0);
    TestTrue(TEXT("Lamps near its way tell of it"), MostLamps > 0);
    TestTrue(TEXT("It leaves a trace where it lingered, and no more than the floor may hold"),
        !Left.IsEmpty() && Traces->Fresh().size() <= static_cast<std::size_t>(relay::Traces::Cap));
    TestEqual(TEXT("Traces in rooms it never entered"), Strangers, 0);
    if (Map->GetWarnSquares())
    {
        TestTrue(TEXT("The arrows round it are chosen while it walks"), MostSquares > 0);
        TestEqual(TEXT("Frames in which the Relay stood outside those squares"), NoSquare, 0);
        TestEqual(TEXT("Squares left once it is away"), static_cast<int32>(Map->GetWarnSquares()->Size()), 0);
    }
    // A lamp remembers the Relay for 3 s, takes 4 s to let go of it and then burns up slowly.
    for (int32 Count = 0; Count < 140; ++Count) Tick();
    TestTrue(TEXT("Once it is away every lamp is calm again"), IsOut() && CountRestless() == 0);

    Map->LearnRule(ERule::CloseDoors);
    Map->LearnRule(ERule::CloseDoors);
    TestTrue(TEXT("A rule is learned once and held from the screens"),
        std::count(Records->Learned().begin(), Records->Learned().end(), ERule::CloseDoors) == 1 && Records->HeldCount() > 0 && !Map->GetCaughtRule());
    if (!TestTrue(TEXT("A second call brings it back"), CallAndWait())) return false;
    Player->SetActorLocation(Relay->ReadRigFrame().Feet + Relay->ReadRigFrame().BodyForward.GetSafeNormal2D() * 60. + FVector(0., 0., 88.),
        false, nullptr, ETeleportType::TeleportPhysics);
    for (int32 Count = 0; Count < 100 && !Map->IsRelayCaught(); ++Count) Tick();
    TestTrue(TEXT("The catch names the newest rule and holds none back"), Map->IsRelayCaught() && Records->HeldCount() == 0 &&
        Map->GetCaughtRule() == Records->Learned().back());
    return !HasAnyErrors();
}

// Nobody calls the Relay here: the campaign's own clock sends it, by the older pace and by the present one. The player is quiet
// and keeps out of its way, so that every visit runs to its own end.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayMinutesTest, "FrontRooms.Rules.Relay.Minutes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayMinutesTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    constexpr int32 Minutes = 12;
    constexpr GridCoord Stand{134, 70};
    // An arrival is given up and asked for again after 10 s, and the step-in takes 3 s.
    constexpr float Arrival = 15.f;
    int32 Visits[2]{};
    for (const bool bPaced : {false, true})
    {
        auto Rules = FFrontRoomsGameRules::Current();
        Rules.bEncounterPace = Rules.bGuaranteedEncounter = Rules.bGentleFirstMeeting = bPaced;
        FRelayFloor Floor;
        if (!Floor.Open(*this, Rules, Stand)) return false;
        // Without the locked reception the first send is counted from the start of the floor.
        Floor.Map->GetReception()->ResetReception();

        const relay::PaceRules Pace{bPaced, bPaced, bPaced};
        const auto Tier = Pace.Numbers().At(1);
        float First = 0.f, Left = 0.f, Longest = 0.f;
        bool bHere = false;
        FString Times;
        for (int32 Count = 1; Count <= Minutes * 600 && !Floor.Map->IsRelayCaught(); ++Count)
        {
            Floor.Tick();
            const float Now = Count * FRelayFloor::Step;
            const FIntPoint At = Floor.CellAt(Floor.Player->GetActorLocation());
            if (Floor.Relay->IsReleased() != bHere)
            {
                bHere = !bHere;
                Times += !bHere ? TEXT("-") : Times.IsEmpty() ? TEXT("") : TEXT(", ");
                Times += FString::Printf(TEXT("%.0f"), Now);
                if (bHere && ++Visits[bPaced] == 1) First = Now;
                else if (bHere) Longest = FMath::Max(Longest, Now - Left);
                else Left = Now;
            }
            if (bHere && Floor.Map->RelayWayMetres(At, false) < 24.f) Floor.StepAside({At.X, At.Y}, {At.X, At.Y});
        }
        AddInfo(FString::Printf(TEXT("%s pace, %d minutes: %d visits, longest quiet %.0f s. From and to, in seconds: %s"),
            bPaced ? TEXT("Present") : TEXT("Older"), Minutes, Visits[bPaced], Longest, *Times));
        TestFalse(TEXT("A player out of its way is not caught"), Floor.Map->IsRelayCaught());
        TestTrue(TEXT("The first visit comes when the first send is due"),
            First >= Pace.FirstSendSeconds() && First <= Pace.FirstSendSeconds() + Arrival);
        TestTrue(TEXT("No quiet lasts longer than the pace allows"),
            Visits[bPaced] > 1 && Longest <= Tier.relaxSeconds + Tier.drySpellSeconds + Arrival);
    }
    TestTrue(TEXT("The present pace sends it more often"), Visits[1] > Visits[0]);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRecordWordsTest, "FrontRooms.Rules.Records.Words",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRecordWordsTest::RunTest(const FString&)
{
    using namespace FrontRoomsRunRecords;
    using ERule = Core::Rule;
    const FString English = TEXT("en");
    Core::RunRecords Records;
    Records.Load({"0,7", 0, 3, 5});
    Records.BeginRun();
    const auto Land = [&](int32 Floor)
    {
        Records.Reach(Floor);
        Records.Landing(Floor);
        TArray<FString> Lines;
        while (const auto Line = Records.Next()) Lines.Add(LandingLine(*Line, English));
        return FString::Join(Lines, TEXT("|"));
    };
    Records.Learn(ERule::CloseDoors);
    TestEqual(TEXT("A landing short of the record, with a rule just learned"), Land(4),
        FString(TEXT("B3 \u00b7 RECORD B4|RULE \u00b7 CLOSE DOORS BEHIND YOU.")));
    TestEqual(TEXT("A landing deeper than any before"), Land(6), FString(TEXT("B5 \u00b7 NEW RECORD")));
    TestEqual(TEXT("The caught card"), CaughtLine(ERule::ComesToSound, English), FString(TEXT("RULE: IT COMES TO SOUND.")));
    TestEqual(TEXT("Under the page's title"), PagePlace(Records, English), FString(TEXT("3 OF 9 \u00b7 RECORD B5")));
    TestTrue(TEXT("The page lists the rules as they were learned"), PageBody(Records, English).StartsWith(
        TEXT("1 IT COMES TO SOUND.\n2 WHEN THE LIGHTS FLICKER, IT IS NEAR.\n3 CLOSE DOORS BEHIND YOU.\n4 ? ? ?\n")));
    return !HasAnyErrors();
}

#endif
