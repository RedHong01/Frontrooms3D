#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsProceduralWorld.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayCampaignTest, "FrontRooms.Relay.CampaignArrival",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayCampaignTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    namespace Relay = frontrooms::migration::relay;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Campaign fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Native streamed campaign"), Map)) return false;
    Map->Seed = 20656951;
    Map->ChunkRadius = 2;
    Map->bFollowPlayer = false;
    Map->bUseAuthoredModules = true;
    Map->bUseReceptionOpening = true;
    Map->bUseExitSequence = true;
    Map->BindRelay();

    if (!TestTrue(TEXT("Original campaign start group streams"), Map->PrepareOpening() &&
        Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;
    const FVector Door = Map->GetEntranceWorldLocation();
    const FVector North = Map->GetActorForwardVector();
    Map->UpdateOpeningEntrance(Door - North * 130, .1f);
    Map->UpdateOpeningEntrance(Door - North * 90, .1f);
    for (int32 Step = 0; Step < 10; ++Step) Map->UpdateOpeningEntrance(Door - North * 45, .1f);
    for (int32 Step = 0; Step < 12; ++Step) Map->UpdateOpeningEntrance(Door + North * 410, .1f);
    if (!TestTrue(TEXT("Title entrance sealed"), Map->IsEntranceSealed())) return false;

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Player = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Door + North * 440 + FVector(0, 0, 88),
        North.Rotation(), Spawn);
    if (!TestNotNull(TEXT("Real first person pawn"), Player)) return false;
    Map->TickRelay(*Player, .1f);
    auto* Runtime = Map->GetRelay();
    TestTrue(TEXT("First call held at arrival"), Runtime->ReadDirector().armed && Runtime->ReadDirector().firstCallHeld);
    Map->ReportRelayStationTake(Door + North * 440);
    TestTrue(TEXT("Station take queued until gate"), Runtime->ReadDirector().hasQueuedDevice && !Runtime->ReadDirector().pending);
    Map->TickRelay(*Player, 181.f);
    TestTrue(TEXT("An unopened reception keeps the gate held after 180 wall-clock seconds"), Runtime->ReadDirector().firstCallHeld);

    auto* Gate = Map->GetReception();
    const auto* Station = Map->GetOpeningStation();
    auto* E1 = Map->FindLoadedDoor(Map->GetReceptionEdge(0));
    if (!TestTrue(TEXT("Actual reception interaction targets"), Gate && Station && Station->PlacardTarget.IsValid() &&
        Station->KeyTarget.IsValid() && E1)) return false;
    FHitResult Aim;
    const auto Use = [&](FVector Eye, FVector Point)
    {
        const FVector Axis = (Point - Eye).GetSafeNormal();
        World->LineTraceSingleByChannel(Aim, Eye, Eye + Axis * AFrontRoomsStreamedDoor::Reach, ECC_Visibility);
        return Gate->HandleUse(nullptr, Eye, Axis, Aim);
    };
    const FVector Plan = Station->PlacardTarget->Bounds.Origin;
    const FVector PlanNormal = Station->PlacardPose.GetRotation().GetForwardVector();
    if (!Use(Plan + PlanNormal * 140, Plan)) return false;
    const auto BeforeReading = Map->GetCaughtRunStats();
    for (int32 Frame = 0; Frame < 8; ++Frame) Map->TickRelay(*Player, .1f);
    TestTrue(TEXT("The real placard close-up holds both the run clock and the zone tally"),
        Gate->IsCloseUpOpen() && Map->GetCaughtRunStats().Seconds == BeforeReading.Seconds &&
        Map->GetCaughtRunStats().ZonesVisited == BeforeReading.ZonesVisited);
    Gate->TickPlayer(nullptr, Plan + PlanNormal * 140, -PlanNormal, Aim, 0.f, 5.f);
    if (!Use(Plan + PlanNormal * 140, Plan)) return false;
    const FVector Key = Station->KeyTarget->Bounds.Origin;
    if (!Use(Key + FVector(-75, 0, 55), Key) || !Gate->HasKey()) return false;
    const FTransform Pose = E1->GetActorTransform();
    const FVector Leaf = Pose.TransformPosition(FVector(50, 0, 110));
    FVector UnlockEye = Pose.TransformPosition(FVector(50, -105, 162));
    if (!Use(UnlockEye, Leaf) || !Gate->IsUnlockInProgress())
    {
        UnlockEye = Pose.TransformPosition(FVector(50, 105, 162));
        if (!Use(UnlockEye, Leaf) || !Gate->IsUnlockInProgress()) return false;
    }
    const FVector UnlockDirection = (Leaf - UnlockEye).GetSafeNormal();
    Gate->TickPlayer(nullptr, UnlockEye, UnlockDirection, Aim, .86f, .86f);
    if (!TestTrue(TEXT("Original key turn starts the onboarding clock"), Gate->IsUnlocked())) return false;
    Gate->TickPlayer(nullptr, UnlockEye, UnlockDirection, Aim, 179.f, 179.f);
    Map->TickRelay(*Player, .01f);
    TestTrue(TEXT("Before 180 unlocked seconds the first call is held"), Runtime->ReadDirector().firstCallHeld);
    Gate->TickPlayer(nullptr, UnlockEye, UnlockDirection, Aim, 1.01f, 1.01f);
    Map->TickRelay(*Player, .01f);
    TestFalse(TEXT("The gate releases after 180 unlocked seconds"), Runtime->ReadDirector().firstCallHeld);

    AFrontRoomsRelayActor* Rig = nullptr;
    const auto FindRig = [&]
    {
        TArray<AActor*> Children;
        Map->GetAttachedActors(Children);
        for (AActor* Child : Children)
            if (auto* Found = Cast<AFrontRoomsRelayActor>(Child)) return Found;
        return static_cast<AFrontRoomsRelayActor*>(nullptr);
    };
    for (int32 Poll = 0; Poll < 10; ++Poll)
    {
        Rig = FindRig();
        if (Rig) break;
        Map->TickRelay(*Player, .25f);
    }
    if (!TestNotNull(TEXT("A real rig was staged outside sight in the streamed layout"), Rig)) return false;
    TestTrue(TEXT("Staged rig is hidden and has no collision"), Rig->IsHidden() && !Rig->GetActorEnableCollision());
    TestEqual(TEXT("Rig enters through Arrive"), Rig->RigFrame().State, EFrontRoomsRelayRigState::Arrive);

    for (int32 Frame = 0; Frame < 40 && !Runtime->IsReleased(); ++Frame)
        Map->TickRelay(*Player, .1f);
    TestTrue(TEXT("A rechecked step-in enables the imported rig"), Runtime->IsReleased() && !Rig->IsHidden() &&
        Rig->GetActorEnableCollision() && Rig->RigFrame().State == EFrontRoomsRelayRigState::Listen);

    if (!Runtime->IsReleased()) return false;

    const FVector ListenFeet = Rig->GetActorLocation();
    for (int32 Frame = 0; Frame < 14; ++Frame) Map->TickRelay(*Player, .1f);
    TestTrue(TEXT("Step-in holds the original 1.5 second listen"), Rig->RigFrame().State == EFrontRoomsRelayRigState::Listen &&
        Rig->GetActorLocation().Equals(ListenFeet, 1.0));
    for (int32 Frame = 0; Frame < 12; ++Frame) Map->TickRelay(*Player, .1f);
    TestTrue(TEXT("The released rig searches or walks towards the estimate"),
        Rig->RigFrame().State == EFrontRoomsRelayRigState::Hunt || Rig->RigFrame().State == EFrontRoomsRelayRigState::Search);

    // Enter the normal break state using a real streamed leaf. Path/license
    // selection is outside this fixture; every blow and the commit use map ticks.
    AFrontRoomsStreamedDoor* BreakDoor = nullptr;
    double NearestDistance = TNumericLimits<double>::Max();
    for (const auto& Loaded : Map->LoadedDoors)
    {
        auto* Candidate = Loaded.Value.Get();
        if (!IsValid(Candidate) || !Candidate->RelayMayBreak() || Candidate->IsOpeningLocked() ||
            Candidate->IsPassable() || Candidate->GetDoorMotion() != EFrontRoomsDoorMotion::Rest) continue;
        const double Distance = FVector::DistSquared2D(Candidate->GetActorLocation(), Rig->GetActorLocation());
        if (Distance >= NearestDistance) continue;
        BreakDoor = Candidate;
        NearestDistance = Distance;
    }
    if (!TestNotNull(TEXT("A real ordinary loaded leaf is eligible for Relay breakage"), BreakDoor)) return false;
    const int32 BeforeBreaks = Map->GetCaughtRunStats().DoorsBroken;
    Map->BeginRelayDoorBreak(*BreakDoor, BreakDoor->GetActorLocation());
    for (int32 Frame = 0; Frame < 12; ++Frame) Map->TickRelay(*Player, .05f);
    TestTrue(TEXT("The Relay has dealt damage without recording a door broken"),
        !BreakDoor->IsBroken() && BreakDoor->GetKeptRelayBlows() > 0 &&
        Map->GetCaughtRunStats().DoorsBroken == BeforeBreaks);
    for (int32 Frame = 0; Frame < 72 && !BreakDoor->IsBroken(); ++Frame) Map->TickRelay(*Player, .05f);
    if (!TestTrue(TEXT("The actual leaf breaks and the run adds one committed break"),
        BreakDoor->IsBroken() && Map->GetCaughtRunStats().DoorsBroken == BeforeBreaks + 1)) return false;
    for (int32 Frame = 0; Frame < 7; ++Frame) Map->TickRelay(*Player, .05f);
    TestEqual(TEXT("The remaining fall frames cannot count the same broken door again"),
        Map->GetCaughtRunStats().DoorsBroken, BeforeBreaks + 1);

    // In the same built cell, contact can acquire with no prior warning or sight.
    const FVector Feet = Rig->GetActorLocation();
    const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Player->SetActorLocation(Feet + Rig->GetActorRightVector() * 55.0 + FVector::UpVector * HalfHeight,
        false, nullptr, ETeleportType::TeleportPhysics);
    bool bLocked = false;
    for (int32 Frame = 0; Frame < 50 && !Map->IsRelayCaught(); ++Frame)
    {
        Map->TickRelay(*Player, .05f);
        bLocked |= Runtime->ReadRigFrame().bLockingOn;
    }
    TestTrue(TEXT("Physical contact acquires and catches in the real streamed world"), bLocked && Map->IsRelayCaught());
    const auto Frozen = Map->GetCaughtRunStats();
    for (int32 Frame = 0; Frame < 12; ++Frame) Map->TickRelay(*Player, .1f);
    const auto AfterCaught = Map->GetCaughtRunStats();
    TestTrue(TEXT("Caught freezes the live clock, zones and both committed action tallies"),
        Frozen.Floor == 1 && Frozen.Seconds > 0 && Frozen.ZonesVisited > 0 && Frozen.KeysTaken == 1 &&
        Frozen.DoorsBroken == BeforeBreaks + 1 && AfterCaught.Seconds == Frozen.Seconds &&
        AfterCaught.ZonesVisited == Frozen.ZonesVisited && AfterCaught.KeysTaken == Frozen.KeysTaken &&
        AfterCaught.DoorsBroken == Frozen.DoorsBroken);
    Map->ResetRelay(false);
    TestTrue(TEXT("Floor transfer parks the rig and disarms its director"), !IsValid(Rig) && !Runtime->ReadDirector().armed);
    const FVector NewFocus = Map->GetPreviewSpawnWorldLocation() + Map->GetActorRightVector() * 2400.0;
    TestTrue(TEXT("A normal streaming frame builds one of the five newly visible chunks"),
        Map->RefreshStream(NewFocus, 1) && Map->GetLoadedChunkCount() == 21);
    for (int32 Frame = 0; Frame < 4; ++Frame) Map->RefreshStream(NewFocus, 1);
    TestEqual(TEXT("The streamed neighbourhood finishes at 25 chunks"), Map->GetLoadedChunkCount(), 25);
    Map->ResetRelay(true);
    const auto NewRun = Map->GetCaughtRunStats();
    TestTrue(TEXT("The new-run reset clears all four values and starts at floor one"),
        NewRun.Floor == 1 && NewRun.Seconds == 0 && NewRun.ZonesVisited == 0 &&
        NewRun.KeysTaken == 0 && NewRun.DoorsBroken == 0);
    return !HasAnyErrors();
}
#endif
