#include "FrontRoomsProceduralWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneRelayNoiseTest, "FrontRooms.Phone.Interaction.RelayNoise",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneRelayNoiseTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create the isolated campaign world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Player = World->SpawnActor<ACharacter>();
    if (!Runtime || !Controller || !Player) return false;
    World->AddController(Controller);
    Controller->Possess(Player);
    if (!TestTrue(TEXT("The real player owns the pawn capsule"),
        World->GetFirstPlayerController() == Controller && Controller->GetPawn() == Player)) return false;

    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the campaign topology and exit stair reservation"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation())
        && Runtime->Opening->Reservation.exit.has_value())) return false;
    Runtime->BindRelay();

    const auto& Layout = Runtime->Opening->Plan.layout;
    const auto& Stairs = Runtime->Opening->Reservation;
    const auto Point = [Runtime](GridCoord Cell, double Z)
    {
        constexpr double Tile = MapConstants::CellSizeMeters * 100.;
        return Runtime->GetActorTransform().TransformPosition({(Cell.y + .5) * Tile, (Cell.x + .5) * Tile, Z});
    };
    TOptional<GridCoord> RoomCell;
    for (const auto& Chunk : Runtime->Chunks)
    {
        for (const auto& Fixture : Chunk.Value.Lighting.Fixtures)
        {
            const GridCoord Cell{Fixture.Cell.X, Fixture.Cell.Y};
            if (Stairs.IsReserved(Cell) || Layout.InStrip(Cell) || Layout.station.Contains(Cell.x, Cell.y)) continue;
            const FVector Socket = Point(Cell, 145.);
            if (World->LineTraceTestByChannel(Socket + FVector(58., 0., 0.), Socket, ECC_Visibility)) continue;
            RoomCell = Cell;
            break;
        }
        if (RoomCell) break;
    }
    if (!TestTrue(TEXT("A real streamed room has clear USE aim for a test outlet"), RoomCell.IsSet())) return false;

    const FVector Outlet = Point(RoomCell.GetValue(), 145.);
    const FVector Feet = Point(RoomCell.GetValue(), 0.);
    const auto MovePlayer = [&](FVector At)
    {
        Player->SetActorLocation(At + FVector::UpVector * Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
            false, nullptr, ETeleportType::TeleportPhysics);
    };
    MovePlayer(Feet);

    auto* Phone = Runtime->GetPhone();
    auto* Relay = Runtime->GetRelay();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    Relay->ArmFloor(1, false);
    FFrontRoomsRelayPlayerFrame PlayerFrame;
    PlayerFrame.Actor = Player;
    PlayerFrame.Feet = Feet;
    PlayerFrame.Eye = Feet + FVector::UpVector * 162.;
    for (int32 Step = 0; Step < 300 && Relay->ReadDirector().phase == relay::Phase::Relax; ++Step)
        Relay->Advance(1.f, 1, PlayerFrame);
    if (!TestTrue(TEXT("The armed original director reaches BuildUp before dispatch"),
        Relay->ReadDirector().phase == relay::Phase::BuildUp)) return false;
    const float BaseAttention = Relay->ReadDirector().attention;

    auto* Charger = NewObject<USceneComponent>(Runtime);
    Runtime->AddInstanceComponent(Charger);
    Charger->RegisterComponent();
    Charger->SetWorldLocation(Outlet);
    Phone->SetChargerPickup(Charger, Outlet);
    const auto Use = [&] { return Phone->HandleUse(nullptr, Outlet + FVector(58., 0., 0.), FVector::BackwardVector); };
    if (!TestTrue(TEXT("Take the real phone charger using the normal interaction"), Use() && Phone->HasCharger())) return false;

    Phone->RegisterOutlet(TEXT("PhoneRelayNoiseTest"), EFrontRoomsPhoneOutletKind::Plate, FTransform(Outlet));
    if (!TestTrue(TEXT("Normal USE docks the phone"), Use() && Phone->IsDocked())) return false;
    TestEqual(TEXT("The dock click adds one Attention while away"), Relay->ReadDirector().attention, BaseAttention + 1.f);
    Runtime->TickPhoneRelayNoise(2.f);
    TestEqual(TEXT("The dock hum adds zero Attention"), Relay->ReadDirector().attention, BaseAttention + 1.f);
    if (!TestTrue(TEXT("Undock and raise through the regular phone inputs"),
        Use() && !Phone->IsDocked() && Phone->HandlePhoneInput(true, true))) return false;
    Phone->TickPhone(Feet, 80.f, .4f, true);
    TestTrue(TEXT("The real warning threshold is crossed while the phone is alive"),
        Phone->IsLowBatteryShown() && !Phone->IsDead());
    TestEqual(TEXT("The low-battery warning adds one Attention"), Relay->ReadDirector().attention, BaseAttention + 2.f);

    const GridCoord ExitCell = Stairs.exit->exit;
    const FVector StairFeet = Point(ExitCell, 0.);
    MovePlayer(StairFeet);
    Runtime->PhoneDockedRelayNoise({Outlet});
    TestEqual(TEXT("An outside dock point does not add Attention when the player is actually in the stairs"),
        Relay->ReadDirector().attention, BaseAttention + 2.f);
    MovePlayer(Feet);
    Runtime->PhoneDockedRelayNoise({Point(ExitCell, 145.)});
    TestEqual(TEXT("A source inside the staircase also adds no Attention when the player is outside"),
        Relay->ReadDirector().attention, BaseAttention + 2.f);

    auto* Rig = World->SpawnActor<AFrontRoomsRelayActor>();
    FFrontRoomsRelayRigFrame RigFrame;
    RigFrame.Feet = Feet;
    RigFrame.State = EFrontRoomsRelayRigState::Listen;
    if (!TestTrue(TEXT("Release a real listening Relay into the actual streamed acoustic graph"),
        Rig && Relay->ForceCall(Feet, 0, relay::Cause::Device, true) && Relay->CommitPlacement(Rig, RigFrame))) return false;
    TArray<FFrontRoomsRelayNoise> Sounds;
    const FDelegateHandle Listener = Relay->OnNoiseReported.AddLambda(
        [&](const FFrontRoomsRelayNoise& Sound) { Sounds.Add(Sound); });
    ON_SCOPE_EXIT { Relay->OnNoiseReported.Remove(Listener); };

    Phone->StartPhoneRun();
    Charger->SetVisibility(true);
    Phone->SetChargerPickup(Charger, Outlet);
    Phone->TickPhone({}, 0.f, 0.f, true);
    Phone->RegisterOutlet(TEXT("PhoneRelayNoiseTest"), EFrontRoomsPhoneOutletKind::Plate, FTransform(Outlet));
    if (!TestTrue(TEXT("The restarted phone uses the same real dock and produces an audible click"),
        Use() && Use() && Phone->IsDocked() && Sounds.Num() == 1)) return false;
    const FVector Dock = Phone->GetDockPose().Point;
    const float DockRange = Sounds[0].Hearing.range;
    TestTrue(TEXT("Relay hears the click at the exact dock point through the current cell"),
        Sounds[0].Position.Equals(Dock, .01) && Sounds[0].Hearing.result == relay::Hearing::Heard && DockRange > 0.f);

    Runtime->TickPhoneRelayNoise(1.75f);
    TestEqual(TEXT("No hum before two running seconds"), Sounds.Num(), 1);
    Runtime->TickPhoneRelayNoise(.25f);
    if (TestEqual(TEXT("One hum at two running seconds"), Sounds.Num(), 2))
        TestTrue(TEXT("Hum and click share the same position and the same tier-adjusted range"),
            Sounds[1].Position.Equals(Dock, .01) && FMath::IsNearlyEqual(Sounds[1].Hearing.range, DockRange));
    Runtime->TickPhoneRelayNoise(4.5f);
    TestEqual(TEXT("A long frame emits one hum and retains its missed period"), Sounds.Num(), 3);
    Runtime->TickPhoneRelayNoise(.1f);
    TestEqual(TEXT("The next running update consumes retained timing debt"), Sounds.Num(), 4);
    Runtime->EmitPhoneRelayNoise(Point(ExitCell, 145.), relay::NoiseKind::PhoneHum);
    TestEqual(TEXT("Sound from inside the real exit reservation never reaches the Relay graph"), Sounds.Num(), 4);

    if (!TestTrue(TEXT("Undock a second time and raise"), Use() && Phone->HandlePhoneInput(true, true))) return false;
    Phone->TickPhone(Feet, 80.f, .4f, true);
    if (TestEqual(TEXT("One real low-battery beep reaches the Relay"), Sounds.Num(), 5))
        TestTrue(TEXT("The received beep starts at the actual player feet with twice the dock's tier-adjusted range"),
            Sounds.Last().Position.Equals(Feet, .01) && Sounds.Last().Hearing.result == relay::Hearing::Heard
            && FMath::IsNearlyEqual(Sounds.Last().Hearing.range, 2.f * DockRange));
    return true;
}

#endif
