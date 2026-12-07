#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsReceptionKeyPickupTest, "FrontRooms.Reception.AuthoredKeyPickup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsReceptionKeyPickupTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a private campaign fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    auto* Player = World->SpawnActor<APlayerController>(Spawn);
    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    if (!Runtime || !Pawn || !Player) return false;
    World->AddController(Player);
    Player->Possess(Pawn);
    if (!TestTrue(TEXT("The actual first-person campaign pawn is possessed"), Player->GetPawn() == Pawn))
        return false;

    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the real authored reception"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation()))) return false;
    auto* Gate = Runtime->GetReception();
    auto* Door = Runtime->FindLoadedDoor(Runtime->GetReceptionEdge(0));
    const auto* Station = Runtime->GetOpeningStation();
    if (!TestTrue(TEXT("The shipped reception has its real O-bow key, aim target and E1 leaf"),
        Gate && Door && Station && Station->KeyTarget.IsValid() && Station->KeyPresentation.IsValid())) return false;
    auto* Visual = Station->KeyPresentation.Get();
    auto* Target = Station->KeyTarget.Get();
    const FTransform Rest = Visual->GetComponentTransform();

    const auto ResetGate = [&](bool bDressed)
    {
        if (!Gate->StartReception(Runtime->GetReceptionEdge(0), Runtime->GetReceptionEdge(1), false)) return false;
        Gate->SetTargets(Station->PlacardPose, Station->PlacardTarget.Get(), Target, bDressed ? Visual : nullptr);
        // Only the target is attached to the model fixture. A missing presenter exercises the instant path.
        Visual->SetVisibility(true, true);
        return true;
    };

    struct FAim
    {
        FVector Eye;
        FVector Forward;
        FHitResult Hit;
    };
    const auto Aim = [&](FVector Eye, FVector At)
    {
        FAim Pose{Eye, (At - Eye).GetSafeNormal(), {}};
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ReceptionKeyPickupFixture), false, Pawn);
        World->LineTraceSingleByChannel(Pose.Hit, Eye, Eye + Pose.Forward * AFrontRoomsStreamedDoor::Reach,
            ECC_Visibility, Query);
        return Pose;
    };
    const auto Look = [&](const FAim& Pose)
    {
        const FVector At = Pose.Eye - FVector::UpVector * 74.5;
        Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
        Player->SetControlRotation(Pose.Forward.Rotation());
        return Pawn->GetActorLocation().Equals(At, .01);
    };
    const auto AtKey = [&]
    {
        const FVector At = Target->Bounds.Origin;
        return Aim(At + FVector(-75., 0., 55.), At);
    };
    const auto Use = [&](const FAim& Pose) { return Gate->HandleUse(Player, Pose.Eye, Pose.Forward, Pose.Hit); };

    int32 Announcements = 0;
    const FDelegateHandle Observer = Gate->OnDoorKeyTaken.AddLambda([&] { ++Announcements; });
    ON_SCOPE_EXIT { Gate->OnDoorKeyTaken.Remove(Observer); };
    if (!ResetGate(true)) return false;
    const FAim KeyAim = AtKey();
    if (!TestTrue(TEXT("Regular USE strikes the real key's original trace target"),
        KeyAim.Hit.GetComponent() == Target && Look(KeyAim) && Use(KeyAim))) return false;
    TestTrue(TEXT("Contact owns the key and spends its collider immediately, but does not announce it or lock motion"),
        Gate->HasKey() && Gate->IsKeyTaken() && Gate->IsDoorKeyPresenting() && Announcements == 0 &&
        Target->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored());
    Use(KeyAim);
    TestEqual(TEXT("Reusing the spent key cannot duplicate the physical pickup"), Announcements, 0);

    const auto Step = [&](float Seconds)
    {
        Gate->TickPlayer(Player, KeyAim.Eye, KeyAim.Forward, FHitResult(), Seconds, Seconds);
    };
    Step(0.f);
    TestTrue(TEXT("A zero gameplay step leaves the key at its authored rest anchor"), Visual->GetComponentTransform().Equals(Rest, .001));
    Step(.1f);
    Step(.1f);
    Step(.04f);
    Gate->UpdateKeyHud(false, 1, .25f);
    TestTrue(TEXT("At .24 s the real assembly has left the desk and the pickup signal and HUD still wait"),
        FVector::Dist(Visual->GetComponentLocation(), Rest.GetLocation()) > 10. &&
        Announcements == 0 && Gate->GetDoorKeyOpacity() == 0.f);
    Step(.01f);
    TestTrue(TEXT("At the .25 s held pose the existing KeyTaken delegate fires exactly once without hiding the assembly"),
        Visual->IsVisible() && Announcements == 1 && Runtime->GetCaughtRunStats().KeysTaken == 1);
    for (int32 Index = 0; Index < 4; ++Index) Step(.1f);
    Step(.09f);
    TestTrue(TEXT("The original .74 s held pose still precedes HUD handoff"), Visual->IsVisible() && Gate->GetDoorKeyOpacity() == 0.f);
    Step(.01f);
    Gate->UpdateKeyHud(false, 1, .10f);
    TestTrue(TEXT("At .75 s the original key parts hide and the existing HUD becomes eligible"),
        !Visual->IsVisible() && Gate->IsDoorKeyPresenting() && Gate->GetDoorKeyOpacity() > 0.f);
    Step(.1f);
    Step(.1f);
    TestTrue(TEXT("At .95 s no presentation object keeps a stale input or notification"),
        !Gate->IsDoorKeyPresenting() && Announcements == 1 &&
        !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored() &&
        Visual->GetComponentTransform().Equals(Rest, .001));

    if (!ResetGate(true)) return false;
    const FAim EarlyKeyAim = AtKey();
    if (!TestTrue(TEXT("The same authored key can be presented in a new reception"),
        EarlyKeyAim.Hit.GetComponent() == Target && Look(EarlyKeyAim) && Use(EarlyKeyAim))) return false;
    const FTransform LeafPose = Door->GetActorTransform();
    const FVector Leaf = LeafPose.TransformPosition(FVector(50., 0., 110.));
    FAim LockAim = Aim(LeafPose.TransformPosition(FVector(50., -105., 162.)), Leaf);
    if (LockAim.Hit.GetActor() != Door) LockAim = Aim(LeafPose.TransformPosition(FVector(50., 105., 162.)), Leaf);
    if (!TestTrue(TEXT("A normal E1 unlock cuts a pending presentation and announces its key once"),
        LockAim.Hit.GetActor() == Door && Use(LockAim) && Gate->IsUnlockInProgress() &&
        !Gate->IsDoorKeyPresenting() && Announcements == 2)) return false;

    if (!ResetGate(false)) return false;
    const FAim Immediate = AtKey();
    TestTrue(TEXT("The ordinary instant path remains when no usable key rig is supplied"),
        Immediate.Hit.GetComponent() == Target && Use(Immediate) &&
        !Gate->IsDoorKeyPresenting() && Gate->HasKey() && Announcements == 3);
    return !HasAnyErrors();
}

#endif
