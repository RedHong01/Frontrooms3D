#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsWalkableStairScene.h"
#include "FrontRoomsStreamedDoor.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWalkableStairFarDoorTest, "FrontRooms.Stair.AutomaticFarDoor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWalkableStairFarDoorTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Stair test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AActor* Owner = World->SpawnActor<AActor>();
    APlayerController* Controller = World->SpawnActor<APlayerController>();
    ACharacter* Player = World->SpawnActor<ACharacter>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Owner || !Controller || !Player || !Cube) return false;
    Player->GetCapsuleComponent()->SetCapsuleSize(30.f, 87.5f);
    // This fixture spawns actors into its own world without InitializeActorsForPlay.
    World->AddController(Controller);
    Controller->Possess(Player);
    if (!TestTrue(TEXT("The fixture world registers its actual player controller"),
        World->GetFirstPlayerController() == Controller)) return false;
    if (!TestTrue(TEXT("The active PlayerController owns the actual collision capsule"),
        Controller->GetPawn() == Player)) return false;

    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FFrontRoomsWalkableStairScene Stair;
    if (!TestTrue(TEXT("The real authored staircase builds"), Stair.Build(*Owner, *Root, *Cube, FTransform::Identity, 2.9f)))
        return false;
    ON_SCOPE_EXIT { Stair.Destroy(*Owner); };

    AFrontRoomsStreamedDoor* Door = Stair.GetFarDoor();
    if (!TestNotNull(TEXT("The native far leaf"), Door)) return false;
    const auto SetPlayer = [&](FVector DoorLocal)
    {
        const FVector Centre = Door->GetActorTransform().TransformPosition(DoorLocal);
        Player->SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
        return Player->GetActorLocation().Equals(Centre, .01);
    };
    const auto FinishMotion = [&]
    {
        for (int32 Step = 0; Step < 120 && Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Step)
            Door->AdvanceMotion(1.f / 60.f);
    };

    if (!SetPlayer({260., 200., 87.5})) return false;
    Stair.HoldFarDoor();
    Door->AdvanceMotion(.15f);
    const float Held = Door->GetDoorOpenAngle();
    TestTrue(TEXT("The hold leaves a 1.5mm give without latching, opening, or offering use"),
        FMath::IsNearlyEqual(Held, .0877f, .00001f) && !Door->IsOpeningLocked() &&
        !Stair.FarDoorPassable() && !Stair.FarDoorLatched() && !Door->TryLegacyUse(Player->GetActorLocation(), false));

    // The same body placement is clear of the nearly shut leaf, but intersects its proposed .25s pose.
    if (!SetPlayer({32., 64., 87.5})) return false;
    const FVector OpeningBlock = Player->GetActorLocation();
    Stair.OpenFarDoor();
    for (int32 Step = 0; Step < 5; ++Step) Door->AdvanceMotion(.25f);
    TestTrue(TEXT("The capsule freezes the opening clock at the held leaf pose without moving the player"),
        FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), Held, .00001f) &&
        Door->GetDoorMotion() == EFrontRoomsDoorMotion::Swing && Player->GetActorLocation().Equals(OpeningBlock, .01));

    if (!SetPlayer({260., 200., 87.5})) return false;
    Door->AdvanceMotion(.25f);
    const float Resumed = Door->GetDoorOpenAngle();
    TestTrue(TEXT("Once clear the fixed inward leaf resumes its first .25s of authored travel"),
        Resumed > 50.f && Resumed < 85.f && Door->GetLeafSwingDirection() == 1.f);
    FinishMotion();
    TestTrue(TEXT("The original 95 degree stop is passable"), Stair.FarDoorPassable() &&
        FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), 95.f, .00001f));

    if (!SetPlayer({48., 56., 87.5})) return false;
    Stair.CloseFarDoor();
    for (int32 Step = 0; Step < 5; ++Step) Door->AdvanceMotion(.25f);
    TestTrue(TEXT("An actual capsule occupying the proposed shut pose delays latching"),
        FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), 95.f, .00001f) && !Stair.FarDoorLatched() &&
        Door->GetDoorMotion() == EFrontRoomsDoorMotion::Shut);
    if (!SetPlayer({260., 200., 87.5})) return false;
    FinishMotion();
    Stair.OpenFarDoor();
    Door->AdvanceMotion(1.f);
    TestTrue(TEXT("The latched lower door remains closed and cannot be reopened"),
        Stair.FarDoorLatched() && Door->IsOpeningLocked() && FMath::IsNearlyZero(Door->GetDoorOpenAngle()));
    return !HasAnyErrors();
}
#endif
