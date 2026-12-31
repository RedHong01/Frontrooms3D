#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsRunRecords.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsRelayPace.hpp"
#include "../../../UnrealCore/FrontRoomsRelayTraces.hpp"
#include "../../../UnrealCore/FrontRoomsRelayWay.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsWarnLook.hpp"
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

// The black and white look on a built floor. A visit of the Relay turns the squares round it, lets the lamps fail lens by lens, points the
// arrows at it and gives it a light of its own in the dark it makes. When it has gone all of that comes back, and nothing goes on to a new floor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnLookOfAWorldTest, "FrontRooms.WarnLook.World",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnLookOfAWorldTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    constexpr float Step = FRelayFloor::Step;
    constexpr GridCoord Called{143, 79}, Stand{134, 70};

    FRelayFloor Floor;
    if (!Floor.Open(*this, FFrontRoomsGameRules::Current(), Stand)) return false;
    auto* Map = Floor.Map;
    auto* Relay = Floor.Relay;
    auto* Picture = Floor.World->GetSubsystem<UFrontRoomsWarnLookSubsystem>();
    if (!TestNotNull(TEXT("The picture's host"), Picture)) return false;
    const auto Tick = [&]
    {
        Floor.Tick();
        Picture->Tick(Step);
    };
    const auto Call = [&]
    {
        Relay->HoldFirstCall(false);
        if (!Relay->ForceCall(Floor.Middle(Called), 0, relay::Cause::Device, true)) return false;
        for (int32 Count = 0; Count < 400 && !Relay->IsReleased(); ++Count) Tick();
        return Relay->IsReleased();
    };
    const auto OwnLight = [Map]() -> const UPointLightComponent*
    {
        TInlineComponentArray<UPointLightComponent*> Lights(Map);
        for (const auto* Light : Lights)
            if (Light->GetClass() == UPointLightComponent::StaticClass() && Light->AttenuationRadius == 240.f && Light->IsVisible()) return Light;
        return nullptr;
    };
    const auto LampsHeld = [Map]
    {
        int32 Held = 0;
        for (const auto& Chunk : Map->Chunks)
            for (const auto& Lamp : Chunk.Value.Lighting.Fixtures)
                Held += Lamp.bLook || Lamp.LookLight != 1.f || Lamp.LookLens != 1.f || Lamp.LookNorthLens != 1.f;
        return Held;
    };

    for (int32 Count = 0; Count < 10; ++Count) Tick();
    const auto* Look = Map->ReadWarnLook();
    if (!TestTrue(TEXT("A run has the look, and with the Relay away there is nothing of it"),
        Look && !Look->Busy() && !Picture->IsShown() && !OwnLight() && LampsHeld() == 0)) return false;

    if (!TestTrue(TEXT("The call brings the Relay in"), Call())) return false;
    Floor.StepAside(Stand, Called);
    int32 Ticks = 0, MostGrey = 0, MostArrows = 0, Real = 0, Unshown = 0, Foreign = 0, Astray = 0, Asked = 0, Apart = 0, Out = 0, Lit = 0, WrongLight = 0;
    // What a frame of it takes on the game thread, and what comes only every few frames: a step of three metres and the distances built anew.
    double RulesMs = 0., LampsMs = 0., RecordMs = 0., StepMs = 0., WayMs = 0.;
    int32 Timed = 0;
    const auto MsOf = [](int32 Times, auto&& Work)
    {
        const double Began = FPlatformTime::Seconds();
        for (int32 Count = 0; Count < Times; ++Count) Work();
        return (FPlatformTime::Seconds() - Began) * 1000. / Times;
    };
    for (; Ticks < 2400 && !Map->IsRelayCaught(); ++Ticks)
    {
        Tick();
        bool bWalks = false;
        const auto* Body = Map->GetRelayOnFloor(&bWalks);
        if (!Body) break;
        const auto& Now = Look->Now();
        const FIntPoint At = Floor.CellAt(Body->GetActorLocation());
        MostGrey = FMath::Max(MostGrey, Look->Squares());
        MostArrows = FMath::Max(MostArrows, static_cast<int32>(Now.arrows.size()));
        Unshown += Picture->IsShown() != (Now.inUse > 0 || Now.HasScreen());
        if (Ticks >= 30) Real += !Look->IsGrey({At.X, At.Y});
        Look->ForEach([&](const auto& Square)
        {
            Foreign += !Map->RelayCellLoaded({Square.cell.x, Square.cell.y}) || Map->RelaySanctuary({Square.cell.x, Square.cell.y});
        });
        if (const auto* Way = Map->ReadRelayWay(); Way && !bWalks)
            for (const auto& Arrow : Now.arrows)
            {
                ++Asked;
                Astray += !(Way->Body(wayfinding::Next(Arrow.cell, Arrow.direction)) < Way->Body(Arrow.cell));
            }
        for (const auto& Chunk : Map->Chunks)
            for (const auto& Lamp : Chunk.Value.Lighting.Fixtures)
            {
                Apart += Lamp.IsPair() && FMath::Abs(Lamp.LookLens - Lamp.LookNorthLens) > .1f;
                Out += Lamp.bLook && Lamp.LookLight <= 0.f;
            }
        const auto* Light = OwnLight();
        Lit += Light != nullptr;
        WrongLight += (Now.relayLight > 0.f) != (Light != nullptr) ||
            (Light && !FMath::IsNearlyEqual(Light->Intensity, Now.relayLight * FrontRoomsPhotometry::CandelaPerUnityIntensity, .001f));
        if (Look->Squares() == MostGrey && Timed < 40)
        {
            // The rules on a copy that runs on from here.
            auto Twin = *Look;
            warn_look::Input In;
            In.seconds = 1.f / 60.f;
            const FVector Feet = Map->GetActorTransform().InverseTransformPosition(Body->GetActorLocation()) * .01, Heading = Body->GetActorForwardVector();
            In.relayAt = relay::Point{float(Feet.Y), 0.f, float(Feet.X)};
            In.playerAt = *In.relayAt;
            In.walking = bWalks;
            for (int32 Count = 0; Count < 12; ++Count) Twin.Tick(In);  // It reads the building anew first.
            RulesMs += MsOf(10, [&] { Twin.Tick(In); });
            In.relayAt->x += warn_look::Tuning::roomStep + .1f;
            StepMs += MsOf(1, [&] { Twin.Tick(In); });
            LampsMs += MsOf(10, [&] { Map->TickLampsNearRelay(1e-4f); });
            RecordMs += MsOf(4, [&] { Map->ShowWarnLook(0.f); });
            const FFrontRoomsWarnMap Read(*Map);
            relay::RelayWay Anew;
            WayMs += MsOf(1, [&]
            {
                Anew.Build({float(Feet.Y), 0.f, float(Feet.X)}, true, {float(Heading.Y), 0.f, float(Heading.X)},
                    [&](GridCoord Cell) { return Read.IsBuilt({Cell.x, Cell.y}); },
                    [&](GridCoord From, GridCoord To) { return Read.PassageOf({From.x, From.y}, {To.x, To.y}); });
            });
            ++Timed;
        }
    }
    AddInfo(FString::Printf(TEXT("A visit of %.0f s: at most %d squares grey and %d arrows turned; %d frames in which the Relay's own square was still the real place; ")
        TEXT("its light on in %d frames, lamps wholly out %d times, lenses of a pair apart %d times"),
        Ticks * Step, MostGrey, MostArrows, Real, Lit, Out, Apart));
    const double Share = 1. / FMath::Max(Timed, 1);
    AddInfo(FString::Printf(TEXT("On the game thread, mean of %d frames: the rules %.3f ms, the lamps %.3f ms, the picture's record %.3f ms; ")
        TEXT("a step of 3 m %.3f ms, the distances built anew %.3f ms"),
        Timed, RulesMs * Share, LampsMs * Share, RecordMs * Share, StepMs * Share, WayMs * Share));
    TestFalse(TEXT("The Relay ends its visit on its own"), Relay->IsReleased() || Map->IsRelayCaught());
    TestTrue(TEXT("Squares turn, arrows point at it and lamps go out round it"), MostGrey > 10 && MostArrows > 10 && Out > 0);
    TestTrue(TEXT("The two lenses of a pair fail each by itself"), Apart > 0);
    TestTrue(TEXT("Its own square is nearly always black and white"), Real * 20 <= Ticks);
    TestEqual(TEXT("Frames in which the picture shows another thing than the rules say"), Unshown, 0);
    TestEqual(TEXT("Squares that are not built or are reserved"), Foreign, 0);
    TestTrue(TEXT("While it stands every turned arrow leads nearer to it"), Asked > 0 && Astray == 0);
    TestTrue(TEXT("It has a light of its own in the dark it makes, as bright as the rules say"), Lit > 0 && WrongLight == 0);

    int32 Back = 0;
    for (; Back < 600 && (Look->Busy() || Map->IsRelayInLamps() || Picture->IsShown()); ++Back) Tick();
    AddInfo(FString::Printf(TEXT("%.1f s after it had gone all was the real place again"), Back * Step));
    TestTrue(TEXT("Once it has gone the place, the lamps and the picture come back"),
        Back < 600 && !Look->Busy() && !Picture->IsShown() && !OwnLight() && LampsHeld() == 0);

    if (!TestTrue(TEXT("A second call brings it back"), Call())) return false;
    for (int32 Count = 0; Count < 60; ++Count) Tick();
    TestTrue(TEXT("The place turns again"), Look->Squares() > 10 && Picture->IsShown());
    auto* Settings = Floor.World->GetWorldSettings();
    Settings->SetPauserPlayerState(Floor.World->SpawnActor<APlayerState>());
    for (int32 Count = 0; Count < 3; ++Count) Tick();
    TestTrue(TEXT("While the game is paused the last picture stands"), Floor.World->IsPaused() && Picture->IsShown());
    Settings->SetPauserPlayerState(nullptr);
    Tick();
    TestTrue(TEXT("And goes on after it"), !Floor.World->IsPaused() && Picture->IsShown());
    if (auto* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.WarnLook")))
    {
        // An earlier test may have set it from the console, over which code has no say.
        const FString Before = Switch->GetString();
        Switch->SetWithCurrentPriority(0);
        for (int32 Count = 0; Count < 3; ++Count) Tick();
        TestTrue(TEXT("Switched off nothing is drawn and its light is out, but the rules go on"),
            !Picture->IsShown() && !OwnLight() && Look->Squares() > 10 && Map->IsRelayInLamps());
        Switch->SetWithCurrentPriority(*Before);
        Tick();
        TestTrue(TEXT("Switched on again it is there at once"), Picture->IsShown());
    }
    Map->ResetRelay(false);
    TestTrue(TEXT("A new floor knows nothing of the old one"), Look->Squares() == 0 && Look->Now().inUse == 0 && !Look->Busy() && !Picture->IsShown() && !OwnLight());
    Map->ResetRelay(true);
    TestNull(TEXT("The look of a run that is over"), Map->ReadWarnLook());

    // Without the rule there is no look, and the arrows are chosen as before it.
    auto Older = FFrontRoomsGameRules::Current();
    Older.bWarnLook = false;
    FRelayFloor Plain;
    if (!Plain.Open(*this, Older, Stand)) return false;
    Plain.Tick();
    Plain.Relay->HoldFirstCall(false);
    if (!TestTrue(TEXT("The call brings it to a floor without the look"), Plain.Relay->ForceCall(Plain.Middle(Called), 0, relay::Cause::Device, true))) return false;
    int32 Chosen = 0;
    for (int32 Count = 0; Count < 460; ++Count)
    {
        Plain.Tick();
        if (const auto* Squares = Plain.Map->GetWarnSquares()) Chosen = FMath::Max(Chosen, static_cast<int32>(Squares->Size()));
    }
    TestTrue(TEXT("Without the rule there is no look, and the arrows have squares of their own"), !Plain.Map->ReadWarnLook() && Chosen > 10);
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
