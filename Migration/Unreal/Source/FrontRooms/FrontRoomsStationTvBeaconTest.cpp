#if PLATFORM_WINDOWS && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsFmodRuntime.h"
#include "FrontRoomsStationTv.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationTvBeaconTest, "FrontRooms.Station.BeaconFmod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationTvBeaconTest::RunTest(const FString&)
{
    using namespace FrontRoomsFmodRuntime;
    constexpr const TCHAR* BroadcastEvent = TEXT("event:/Screen/TitleTV");
    constexpr const TCHAR* WhineEvent = TEXT("event:/Screen/Whine");
    constexpr const TCHAR* PowerOn = TEXT("event:/Screen/PowerOn");
    constexpr const TCHAR* PowerOff = TEXT("event:/Screen/PowerOff");

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A separate world for the bank's live station voices"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Player = World->SpawnActor<APlayerController>();
    auto* OriginalCabinet = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CRTTV_Station/"
        "Kit_CRTTV_Station_Kit_CRTTV_Station_LOD0.Kit_CRTTV_Station_Kit_CRTTV_Station_LOD0"));
    if (!TestNotNull(TEXT("The actual imported station CRT"), OriginalCabinet) || !Owner || !Player) return false;

    if (!Player->PlayerCameraManager)
    {
        FActorSpawnParameters ManagerSpawn;
        ManagerSpawn.Owner = Player;
        Player->PlayerCameraManager = World->SpawnActor<APlayerCameraManager>(ManagerSpawn);
        if (!Player->PlayerCameraManager) return false;
        Player->PlayerCameraManager->InitializeFor(Player);
    }
    Player->SetAsLocalPlayerController();
    World->AddController(Player);
    auto* Cabinet = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Cabinet);
    Cabinet->SetStaticMesh(OriginalCabinet);
    Cabinet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Cabinet->RegisterComponent();
    Cabinet->SetWorldLocationAndRotation(FVector(1240., -750., 211.), FRotator(-20., 35., 0.));
    const FVector Source = Cabinet->GetComponentTransform().TransformPosition(FVector(2.8, 0., -12.0631578947));
    const FVector Eye = Source + FVector(450., 140., 15.);
    const FRotator ViewRotation = (Source - Eye).Rotation();
    FMinimalViewInfo View;
    View.Location = Eye;
    View.Rotation = ViewRotation;
    Player->PlayerCameraManager->FillCameraCache(View);
    if (!TestTrue(TEXT("Open the original banks and install a real Studio listener"),
        SetListener(World, {Eye, ViewRotation.Quaternion()}))) return false;

    // Keep the mesh, world trace, audio component and Studio runtime real. Control
    // the route through the same optional path and door-count input as the map.
    auto* WallActor = World->SpawnActor<AActor>();
    if (!WallActor) return false;
    auto* Wall = NewObject<UBoxComponent>(WallActor);
    WallActor->SetRootComponent(Wall);
    Wall->SetBoxExtent(FVector(40.));
    Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
    Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Wall->RegisterComponent();
    Wall->SetWorldLocation((Eye + Source) * .5);

    auto* Tv = NewObject<UFrontRoomsStationTvComponent>(Owner);
    Owner->AddInstanceComponent(Tv);
    Tv->RegisterComponent();
    if (!TestTrue(TEXT("Connect the real CRT player, lamps and broadcast component"), Tv->Configure(*Cabinet))) return false;
    ON_SCOPE_EXIT { Tv->Shutdown(); };
    Tv->SetArchitectureQuery([Wall](const UPrimitiveComponent& Part) { return &Part == Wall; });
    const auto Advance = [Tv](float Seconds, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
            static_cast<UActorComponent*>(Tv)->TickComponent(Seconds, LEVELTICK_All, &Tv->PrimaryComponentTick);
    };
    const auto Read = [this, World](const TCHAR* Event, int32 Expected, FScreenVoiceProbe* Observation = nullptr)
    {
        TArray<FScreenVoiceProbe> Voices;
        if (!TestTrue(FString::Printf(TEXT("Read Studio instances for %s"), Event), ReadScreenVoicesForTest(*World, Event, Voices))) return false;
        if (!TestEqual(FString::Printf(TEXT("Live voice count for %s"), Event), Voices.Num(), Expected)) return false;
        if (Expected == 1 && Observation) *Observation = Voices[0];
        return true;
    };

    FFrontRoomsStationBeaconPath Path{30.f, 2, FVector(1785., -910., 25.)};
    Tv->SetBeaconPath(Path, false, 0.f);
    Advance(.10f, 1);
    if (!Read(BroadcastEvent, 0) || !Read(WhineEvent, 0)) return false;
    Tv->SetStartLampsNorth(1.f);
    Advance(.10f, 25);
    FScreenVoiceProbe Loop, Whine;
    if (!Read(BroadcastEvent, 1, &Loop) || !Read(WhineEvent, 1, &Whine) || !Read(PowerOn, 0)) return false;
    const uint64 LoopId = Loop.Id;
    const uint64 WhineId = Whine.Id;
    const FVector Ears = FVector::UpVector * 140.;
    TestTrue(TEXT("The Studio event is actually running and uses the two stock far distance overrides"),
        Loop.bPlaying && !Loop.bPaused && Loop.Volume > .99f &&
        FMath::IsNearlyEqual(Loop.MinMetres, 95.f, .01f) && FMath::IsNearlyEqual(Loop.MaxMetres, 100.f, .01f));
    TestTrue(TEXT("Broadcast travels to the actual portal with the source ear offset while whine stays at the screen mount"),
        Loop.Emitter.Equals(Path.FirstPortal + Ears, .2) && Whine.Emitter.Equals(Source, .05));
    TestTrue(TEXT("Vision and sound origins retain the two separately authored sockets"),
        FVector::Distance(Tv->ScreenWorldPosition(), Whine.Emitter) > 40.);

    const auto ExpectPath = [&](const TCHAR* State, int32 ShutDoors, float Duck, float Gain, float Cutoff)
    {
        Path.ShutDoors = ShutDoors;
        Tv->SetBeaconPath(Path, false, Duck);
        Advance(.10f, 25);
        if (!Read(BroadcastEvent, 1, &Loop)) return false;
        AddInfo(FString::Printf(TEXT("%s read from Studio, %.3f dB / %.2f Hz"), State, Loop.GainDb, Loop.CutoffHz));
        return TestTrue(State, Loop.Id == LoopId && Loop.bPlaying &&
            FMath::IsNearlyEqual(Loop.GainDb, Gain, .02f) && FMath::IsNearlyEqual(Loop.CutoffHz, Cutoff, .1f));
    };
    ExpectPath(TEXT("Both shut portals"), 2, 0.f, -26.5f, 288.f);
    ExpectPath(TEXT("One open portal"), 1, 0.f, -21.5f, 480.f);
    ExpectPath(TEXT("Both open portals"), 0, 0.f, -16.5f, 800.f);
    ExpectPath(TEXT("Shut again while a warning ducks the live event"), 2, -6.f, -32.5f, 288.f);
    ExpectPath(TEXT("The same path during a chase"), 2, -12.f, -38.5f, 288.f);

    const FVector Previous = Loop.Emitter;
    Path.FirstPortal += FVector(340., 200., 0.);
    Tv->SetBeaconPath(Path, false, 0.f);
    Advance(.13f, 1);
    if (!Read(BroadcastEvent, 1, &Loop)) return false;
    TestTrue(TEXT("A new portal glides rather than jumping or restarting the event"), Loop.Id == LoopId &&
        Loop.Emitter.Equals(FMath::Lerp(Previous, Path.FirstPortal + Ears, 1. - FMath::Exp(-1.)), .2));

    Tv->SetBeaconPath({}, false, 0.f);
    Advance(.10f, 25);
    if (!Read(BroadcastEvent, 1, &Loop) || !Read(WhineEvent, 1, &Whine)) return false;
    TestTrue(TEXT("No path fades both voices to silence and retains the playing broadcast instance"),
        Loop.Id == LoopId && Whine.Id == WhineId && Loop.bPlaying && !Loop.bPaused &&
        Loop.Volume == 0.f && Whine.Volume == 0.f && Loop.Emitter.Equals(Source, .05));

    // The source's station carve uses direct sound from the set even if a trace is obstructed.
    Tv->SetBeaconPath(Path, true, 0.f);
    Advance(.10f, 25);
    if (!Read(BroadcastEvent, 1, &Loop)) return false;
    TestTrue(TEXT("Inside the station hears the set at the stock distances despite the wall"), Loop.Id == LoopId &&
        Loop.bPlaying && Loop.Volume > .99f && Loop.Emitter.Equals(Source, .05) &&
        FMath::IsNearlyEqual(Loop.GainDb, 0.f, .01f) && FMath::IsNearlyEqual(Loop.CutoffHz, 22000.f, 2.f) &&
        Loop.MinMetres == -1.f && Loop.MaxMetres == -1.f);

    Tv->SetBeaconPath(Path, false, 0.f);
    Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Advance(.10f, 10);
    if (!Read(BroadcastEvent, 1, &Loop)) return false;
    TestTrue(TEXT("The real clear architecture trace keeps direct sound outside the station"),
        Loop.Emitter.Equals(Source, .05) && Loop.MinMetres == -1.f);
    Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Advance(.10f, 25);
    if (!Read(BroadcastEvent, 1, &Loop)) return false;
    TestTrue(TEXT("Occlusion restores the remote path on the same FMOD instance"),
        Loop.Id == LoopId && Loop.Emitter.Equals(Path.FirstPortal + Ears, .2) && Loop.MinMetres == 95.f);

    Tv->TakeKey();
    FScreenVoiceProbe SwitchOff;
    if (!Read(BroadcastEvent, 0) || !Read(WhineEvent, 0) || !Read(PowerOff, 1, &SwitchOff)) return false;
    TestTrue(TEXT("Taking the source floor key immediately stops the set and clicks once at its own mount"),
        SwitchOff.Emitter.Equals(Source, .05));
    Tv->SetStartLampsNorth(1.f);
    Tv->TakeKey();
    Advance(.10f, 25);
    Read(BroadcastEvent, 0);
    Read(WhineEvent, 0);
    return !HasAnyErrors();
}

#endif
