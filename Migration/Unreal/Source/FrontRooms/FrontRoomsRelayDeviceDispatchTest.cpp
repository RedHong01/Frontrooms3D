#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDeviceTest, "FrontRooms.Relay.DeviceRedispatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayDeviceTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    namespace Relay = frontrooms::migration::relay;
    using State = EFrontRoomsRelayRigState;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay device world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    const FVector Origin(1000, 1000, 1000);
    const auto Position = [&](int32 Cell) { return Origin + FVector(150, 300 * Cell + 150, 0); };
    const auto Cell = [&](FVector Point) { return FMath::FloorToInt32((Point.Y - Origin.Y) / 300.); };
    const auto Loaded = [](GridCoord At) { return At.y == 0 && At.x >= 0 && At.x <= 70; };
    const auto Passage = [](GridCoord A, GridCoord B)
    {
        if (A.y != 0 || B.y != 0 || FMath::Abs(A.x - B.x) != 1) return Relay::AcousticPassage{};
        if (FMath::Min(A.x, B.x) == 22) return Relay::AcousticPassage{EdgeKind::Door, Relay::ShutOpening};
        return Relay::AcousticPassage{EdgeKind::Open, 0.f};
    };
    const auto Spawn = [&](UClass* Class, FVector At)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        return World->SpawnActor<AActor>(Class, At, FRotator::ZeroRotator, Params);
    };

    AActor* Map = Spawn(AActor::StaticClass(), Origin);
    auto* Hunter = Cast<AFrontRoomsRelayActor>(Spawn(AFrontRoomsRelayActor::StaticClass(), Position(15)));
    if (!TestNotNull(TEXT("Map origin"), Map) || !TestNotNull(TEXT("Native Relay rig"), Hunter) ||
        !TestTrue(TEXT("Original imported Relay body loads"), Hunter->PrepareBody(290))) return false;
    auto* MapRoot = NewObject<USceneComponent>(Map);
    Map->AddInstanceComponent(MapRoot);
    Map->SetRootComponent(MapRoot);
    MapRoot->RegisterComponent();
    Map->SetActorLocation(Origin);

    auto* Blocker = NewObject<UBoxComponent>(Map);
    Map->AddInstanceComponent(Blocker);
    Blocker->SetupAttachment(MapRoot);
    Blocker->SetRelativeLocation(FVector(150, 300 * 40, 160));
    Blocker->SetBoxExtent(FVector(250, 300 * 40, 500));
    Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
    Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Blocker->RegisterComponent();

    auto* Runtime = NewObject<UFrontRoomsRelayRuntimeComponent>(Map);
    Map->AddInstanceComponent(Runtime);
    Runtime->RegisterComponent();
    TArray<FString> Trace;
    Runtime->OnPolicyEvent.AddLambda([&](const Relay::Event& Event)
    {
        if (!Event.call) return;
        const TCHAR* Cause = Event.call->cause == Relay::Cause::Handoff ? TEXT("Handoff") : TEXT("Device");
        if (Event.kind == Relay::EventKind::DeviceTriggered) Trace.Add(TEXT("trip"));
        if (Event.kind == Relay::EventKind::Called)
            Trace.Add(FString::Printf(TEXT("call:%s%s"), Cause, Event.call->queued ? TEXT(":queued") : TEXT("")));
        if (Event.kind == Relay::EventKind::DispatchRequested)
            Trace.Add(FString::Printf(TEXT("dispatch:%s"), Cause));
    });
    Runtime->OnRedispatched.AddLambda([&](const Relay::Call& Call)
    {
        Trace.Add(Call.cause == Relay::Cause::Handoff ? TEXT("redispatch:handoff") : TEXT("redispatch:walk"));
    });
    int32 AwayCount = 0;
    Runtime->OnWentAway.AddLambda([&AwayCount] { ++AwayCount; });
    ON_SCOPE_EXIT
    {
        Runtime->OnPolicyEvent.Clear();
        Runtime->OnRedispatched.Clear();
        Runtime->OnWentAway.Clear();
        Runtime->Park();
    };

    Relay::PlacementQueries Grid;
    Grid.built = Loaded;
    Grid.sanctuary = [](GridCoord) { return false; };
    Grid.passage = Passage;
    Grid.center = [](GridCoord At) { return Relay::Point{3.f * At.x + 1.5f, 0, 1.5f}; };
    Grid.nearStation = Grid.sanctuary;
    Grid.fitsUnseen = [&](Relay::Point At)
    {
        const FVector Feet = Origin + FVector(100 * At.z, 100 * At.x, 100 * At.y);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontRoomsDeviceRedispatch), false, Hunter);
        return !World->OverlapBlockingTestByChannel(Feet + FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm,
            FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm,
                AFrontRoomsRelayActor::ProbeHalfCm), Params);
    };

    Relay::DeviceRedirectView View;
    FFrontRoomsRelayMapQueries MapQuery;
    MapQuery.IsLoaded = [&](FIntPoint At) { return Loaded({At.X, At.Y}); };
    MapQuery.Passage = [&](FIntPoint A, FIntPoint B) { return Passage({A.X, A.Y}, {B.X, B.Y}); };
    MapQuery.DeviceRedirect = [&](FVector Device)
    {
        return Relay::RedispatchKind(View, {Cell(Hunter->GetActorLocation()), 0}, {Cell(Device), 0}, Grid);
    };
    MapQuery.WalkToDevice = [&](const Relay::Call&)
    {
        Trace.Add(TEXT("walk"));
        Hunter->SetState(State::Hunt);
        Runtime->UpdateRig(Hunter->RigFrame());
    };
    MapQuery.HandoffDevice = [&](const Relay::Call& Call)
    {
        Trace.Add(TEXT("try"));
        Relay::PlacementRequest Request;
        Request.playerCell = {0, 0};
        Request.playerFeet = Grid.center(Request.playerCell);
        Request.playerForward = {-1, 0, 0};
        Request.estimate = Call.estimate;
        Request.estimateCell = {FMath::FloorToInt32(Call.estimate.x / 3.f), 0};
        uint32 Random = 20656951;
        const auto Arrival = Relay::ChooseArrival(Grid, Request, Random);
        if (!Arrival) return false;
        const FVector Feet = Origin + FVector(Arrival->feet.z * 100, Arrival->feet.x * 100, Arrival->feet.y * 100);
        Hunter->StageAt(Feet, FVector::RightVector, 290);
        return Runtime->UpdateRig(Hunter->RigFrame());
    };
    Runtime->BindMap(Map, MoveTemp(MapQuery));

    const auto StartOnMap = [&]
    {
        Runtime->Park();
        Runtime->ArmFloor(1, false);
        Hunter->StageAt(Position(15), FVector::RightVector, 290);
        if (!Runtime->ReportDevice(Position(15), TEXT("initial")) || !Runtime->CommitPlacement(Hunter, Hunter->RigFrame()))
            return false;
        Hunter->ShowStepIn(290, false);
        if (!Runtime->UpdateRig(Hunter->RigFrame())) return false;
        FFrontRoomsRelayPlayerFrame Player;
        Player.Feet = Position(0);
        Player.Eye = Player.Feet + FVector::UpVector * 160;
        Player.Forward = -FVector::RightVector;
        Runtime->Advance(1.f, 1, Player);
        View = {};
        View.motion = Relay::PursuitMotion::Listen;
        View.playerSeesRelay = Runtime->ReadSight().bPlayerSeesRelay;
        View.warningMetres = 45;
        Trace.Reset();
        return true;
    };

    const auto CheckTrace = [&](const TCHAR* Case, const TCHAR* Expected)
    {
        const FString Actual = FString::Join(Trace, TEXT(","));
        AddInfo(FString::Printf(TEXT("V3b %s=%s"), Case, *Actual));
        return TestEqual(Case, Actual, FString(Expected));
    };

    if (!TestTrue(TEXT("Real Relay begins released"), StartOnMap())) return false;
    const auto Before = Runtime->ReadDirector();
    TestTrue(TEXT("Exactly 20 walking cells takes the door route on foot"), Runtime->ReportDevice(Position(35), TEXT("run")));
    CheckTrace(TEXT("walk"), TEXT("trip,call:Device,dispatch:Device,walk,redispatch:walk"));
    TestEqual(TEXT("Original encounter age"), Runtime->ReadDirector().encounterTime, Before.encounterTime);
    TestEqual(TEXT("Only one re-dispatch spent"), Runtime->ReadDirector().redispatches, 1);
    TestTrue(TEXT("Redirect keeps real rig at its feet"), Hunter->GetActorLocation().Equals(Position(15)));

    Trace.Reset();
    TestFalse(TEXT("Exhausted budget queues the next foil call"), Runtime->ReportDevice(Position(36), TEXT("foil-1")));
    CheckTrace(TEXT("spent"), TEXT("trip"));

    if (!TestTrue(TEXT("Fresh encounter for handoff"), StartOnMap())) return false;
    TestTrue(TEXT("Far device accepts a real hidden placement"), Runtime->ReportDevice(Position(36), TEXT("run")));
    CheckTrace(TEXT("handoff"), TEXT("try,trip,call:Handoff,dispatch:Handoff,redispatch:handoff"));
    TestTrue(TEXT("Handoff moves the same rig while hidden and nonblocking"), Hunter->IsHidden() &&
        !Hunter->GetActorEnableCollision() && !Hunter->GetActorLocation().Equals(Position(15)));
    TestFalse(TEXT("Hidden Arrive is not released"), Runtime->IsReleased());
    TestEqual(TEXT("Handoff never resets the Run alarm through Away"), AwayCount, 0);
    Trace.Reset();
    TestFalse(TEXT("Another device while Arrive waits"), Runtime->ReportDevice(Position(37), TEXT("foil-1")));
    CheckTrace(TEXT("arrive"), TEXT("trip"));

    if (!TestTrue(TEXT("Fresh encounter for blocked re-placement"), StartOnMap())) return false;
    Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TestTrue(TEXT("Blocked placement falls back to walking"), Runtime->ReportDevice(Position(36), TEXT("run")));
    CheckTrace(TEXT("fallback"), TEXT("try,trip,call:Device,dispatch:Device,walk,redispatch:walk"));
    TestTrue(TEXT("Placement failure did not move or hide the rig"), !Hunter->IsHidden() &&
        Hunter->GetActorLocation().Equals(Position(15)));
    Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    if (!TestTrue(TEXT("Fresh encounter for queued calls"), StartOnMap())) return false;
    View.motion = Relay::PursuitMotion::Chase;
    Hunter->SetState(State::Chase);
    Runtime->UpdateRig(Hunter->RigFrame());
    TestFalse(TEXT("Chase hears the Run device without redispatch"), Runtime->ReportDevice(Position(35), TEXT("run")));
    View.motion = Relay::PursuitMotion::BreakDoor;
    Hunter->SetState(State::BreakDoor);
    Runtime->UpdateRig(Hunter->RigFrame());
    TestFalse(TEXT("Breaking queues the later foil device"), Runtime->ReportDevice(Position(36), TEXT("foil-1")));
    CheckTrace(TEXT("noise"), TEXT("trip,trip"));
    TestEqual(TEXT("Chase and break have not spent budget"), Runtime->ReadDirector().redispatches, 0);
    TestTrue(TEXT("Run call is replaced by the latest foil slot"),
        Runtime->ReadDirector().queuedDeviceId == "foil-1");
    Trace.Reset();
    Runtime->NotifyAway(Relay::AwayReason::Test);
    TestEqual(TEXT("True Away reaches the Run alarm reset"), AwayCount, 1);
    TestTrue(TEXT("The original foil point survives until next placement"), Runtime->ReadDirector().pending &&
        Runtime->ReadDirector().pending->queued && Runtime->ReadDirector().pending->estimate.x == 109.5f);
    TestTrue(TEXT("Away still has not dispatched the waiting call"), Trace.IsEmpty());
    Hunter->StageAt(Position(15), FVector::RightVector, 290);
    TestTrue(TEXT("Queued call can place again"), Runtime->CommitPlacement(Hunter, Hunter->RigFrame()));
    CheckTrace(TEXT("queued"), TEXT("call:Device:queued,dispatch:Device"));

    // The policy's pressure can enter FADE independently of these two outer clocks.
    if (!TestTrue(TEXT("Fresh timed encounter"), StartOnMap())) return false;
    const auto& Timing = Runtime->ReadEncounterTiming();
    const auto SetState = [&](State Next)
    {
        Hunter->SetState(Next);
        Runtime->UpdateRig(Hunter->RigFrame());
    };
    const auto Advance = [&](int32 QuarterFrames)
    {
        FFrontRoomsRelayPlayerFrame Player;
        Player.Feet = Position(0);
        Player.Eye = Player.Feet + FVector::UpVector * 160;
        Player.Forward = -FVector::RightVector;
        for (int32 Frame = 0; Frame < QuarterFrames; ++Frame)
            Runtime->Advance(.25f, 1, Player);
    };

    SetState(State::Arrive);
    Advance(12);
    TestEqual(TEXT("Three seconds of hidden Arrive count toward the hard end"), Timing.PresentSeconds(), 4.f);
    SetState(State::BreakDoor);
    Advance(120);
    TestEqual(TEXT("Break during a hunt never counts as a chase"), Timing.LoseCapSeconds(), -1.f);
    SetState(State::Chase);
    Advance(99);
    TestEqual(TEXT("Chase stays uncapped just before 25 seconds"), Timing.LoseCapSeconds(), -1.f);
    SetState(State::BreakDoor);
    Advance(1);
    TestEqual(TEXT("Breaking in a chase crosses the original 25-second cap"), Timing.LoseCapSeconds(), 1.f);
    SetState(State::Search);
    Advance(1);
    TestEqual(TEXT("Leaving the chase clears only the chase cap"), Timing.LoseCapSeconds(), -1.f);
    Advance(123);
    TestEqual(TEXT("Presence continues through policy fade"), Timing.PresentSeconds(), 90.f);
    TestTrue(TEXT("Tier 1 hard end at 75 + 15 seconds"), Timing.HardEnded());
    Runtime->NotifyAway(Relay::AwayReason::Test);
    TestFalse(TEXT("True Away resets the encounter clock"), Timing.HardEnded());
    TestEqual(TEXT("True Away clears prior time"), Timing.PresentSeconds(), 0.f);

    Runtime->Park();
    Runtime->ArmFloor(1, false);
    Trace.Reset();
    TestTrue(TEXT("A new device creates a pending call while Away"), Runtime->ReportDevice(Position(36), TEXT("foil-1")));
    Hunter->StageAt(Position(71), FVector::RightVector, 290);
    TestFalse(TEXT("The unbuilt destination cannot materialize a pending call"), Runtime->CommitPlacement(Hunter, Hunter->RigFrame()));
    Advance(40);
    TestTrue(TEXT("Exactly ten pending seconds still allow placement"), Runtime->ReadDirector().pending.has_value());
    Advance(1);
    TestTrue(TEXT("Failed placement puts the original unplaced device back in the queue"),
        Runtime->ReadDirector().hasQueuedDevice && !Runtime->ReadDirector().pending);
    Advance(39);
    TestTrue(TEXT("The blocked device remains queued until ten whole seconds after the drop"),
        Runtime->ReadDirector().hasQueuedDevice && !Runtime->ReadDirector().pending);
    Advance(1);
    const auto Retry = Runtime->ReadDirector().pending;
    TestTrue(TEXT("The ten-second retry restores the original device point and marks it queued"),
        Retry && Retry->queued && Retry->cause == Relay::Cause::Device && Retry->estimate.x == 109.5f);
    CheckTrace(TEXT("pending-retry-is-silent"), TEXT("trip"));
    Trace.Reset();
    Hunter->StageAt(Position(15), FVector::RightVector, 290);
    TestTrue(TEXT("A now-loaded destination places the retried device exactly once"),
        Runtime->CommitPlacement(Hunter, Hunter->RigFrame()));
    CheckTrace(TEXT("pending-retry-called"), TEXT("call:Device:queued,dispatch:Device"));
    return !HasAnyErrors();
}

#endif
