#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsWalkableStairScene.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairKeyPickupTest, "FrontRooms.Stair.AuthoredKeyPickup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairKeyPickupTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a private campaign world"), World)) return false;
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
    if (!Runtime || !Player || !Pawn) return false;
    World->AddController(Player);
    Player->Possess(Pawn);
    if (!TestTrue(TEXT("The real preview pawn provides the first-person camera"), Player->GetPawn() == Pawn)) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the real reception and its separate stair key"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation()))) return false;
    auto* Exit = Runtime->GetExitInteraction();

    int32 Contacts = 0;
    int32 Announced = 0;
    const FDelegateHandle OnContact = Exit->OnStairKeyTaken.AddLambda([&](FVector) { ++Contacts; });
    const FDelegateHandle OnAnnounced = Exit->OnStairKeyAnnounced.AddLambda([&] { ++Announced; });
    ON_SCOPE_EXIT
    {
        Exit->OnStairKeyTaken.Remove(OnContact);
        Exit->OnStairKeyAnnounced.Remove(OnAnnounced);
    };

    const auto Ray = [&](FVector Eye, FVector At)
    {
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsStairKeyPickupFixture), false, Pawn);
        World->LineTraceSingleByChannel(Hit, Eye, Eye + (At - Eye).GetSafeNormal() * AFrontRoomsStreamedDoor::Reach,
            ECC_Visibility, Query);
        return Hit;
    };
    const auto ExercisePickup = [&](int32 Floor)
    {
        const auto* Environment = Runtime->GetExitEnvironment();
        const auto* Station = Runtime->GetOpeningStation();
        if (!Environment || !Station || !Environment->StairKeyPresentation.IsValid() ||
            !Environment->StairKeyTarget.IsValid() || !Exit->HasFloorKeyRule()) return false;
        auto* Root = Environment->StairKeyPresentation.Get();
        const auto* Target = Environment->StairKeyTarget.Get();
        UStaticMeshComponent* Tag = nullptr;
        bool bNickel = false, bRing = false;
        for (USceneComponent* Child : Root->GetAttachChildren())
        {
            auto* Mesh = Cast<UStaticMeshComponent>(Child);
            const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
            if (!Asset) continue;
            const FString Name = Asset->GetName();
            bNickel |= Name.StartsWith(TEXT("Kit_Key_Zone_Nickel_"));
            bRing |= Name.StartsWith(TEXT("Kit_KeyRing_"));
            if (Name.StartsWith(TEXT("Kit_KeyTag_Long_White_"))) Tag = Mesh;
        }
        if (!TestTrue(TEXT("The actual station supplies the nickel blank, ring and 1.5x long white stair tag"),
            bNickel && bRing && Tag && Tag->GetRelativeScale3D().Equals(FVector(1.5), .001))) return false;

        const FVector At = Target->Bounds.Origin;
        const FVector Facing = Station->FloorKeyPose.GetRotation().GetForwardVector();
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing).GetSafeNormal();
        FVector Eye = FVector::ZeroVector;
        FHitResult Hit;
        for (const FVector Dir : {Facing, -Facing, Right, -Right})
        {
            Eye = At + Dir * 75.;
            Eye.Z = 162.;
            Hit = Ray(Eye, At);
            if (Hit.GetComponent() == Target) break;
        }
        if (!TestTrue(TEXT("USE reaches the genuine station key trigger"), Hit.GetComponent() == Target))
            return false;
        Pawn->SetActorLocation(Eye - FVector::UpVector * 74.5, false, nullptr, ETeleportType::TeleportPhysics);
        Player->SetControlRotation((At - Eye).Rotation());
        if (!TestTrue(TEXT("The real floor key is held and station take fires before presentation"),
            Exit->HandleUse(Player, Eye, Hit) && Exit->HasStairKey() && Exit->IsStairKeyPresenting() &&
            Contacts == Floor && Announced == Floor - 1 && Runtime->GetCaughtRunStats().KeysTaken == Floor - 1 &&
            Target->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Exit->IsStairKeyReadyForHud() &&
            !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored())) return false;
        Exit->HandleUse(Player, Eye, Hit);
        Exit->TickPlayer(Player, .1f);
        Exit->TickPlayer(Player, .1f);
        Exit->TickPlayer(Player, .04f);
        TestTrue(TEXT("Before the .25s arrival no attempted duplicate or tally increment"),
            Contacts == Floor && Announced == Floor - 1 && Runtime->GetCaughtRunStats().KeysTaken == Floor - 1);
        Exit->TickPlayer(Player, .01f);
        TestTrue(TEXT("The .25s arrival uses the source-size tag and announces the held key once"),
            Tag->GetRelativeScale3D().Equals(FVector::OneVector, .002) &&
            Root->IsVisible() && Announced == Floor && Runtime->GetCaughtRunStats().KeysTaken == Floor);
        for (int32 Frame = 0; Frame < 4; ++Frame) Exit->TickPlayer(Player, .1f);
        Exit->TickPlayer(Player, .09f);
        TestTrue(TEXT("At .74s the actual key remains visible and the HUD is still held"),
            Root->IsVisible() && !Exit->IsStairKeyReadyForHud());
        Exit->TickPlayer(Player, .01f);
        TestTrue(TEXT("At .75s the existing HUD is eligible as the authored model hides"),
            !Root->IsVisible() && Exit->IsStairKeyReadyForHud() && Exit->IsStairKeyPresenting());
        Exit->TickPlayer(Player, .1f);
        Exit->TickPlayer(Player, .1f);
        TestTrue(TEXT("At .95s the shot has ended with no duplicate announcement"),
            !Exit->IsStairKeyPresenting() && Announced == Floor && Contacts == Floor);
        return !HasAnyErrors();
    };

    if (!ExercisePickup(1)) return false;

    auto* Door = Runtime->FindLoadedDoor(Runtime->GetExitDoorEdge());
    const auto* Stair = Runtime->GetWalkableStair();
    if (!Door || !Stair) return false;
    const FTransform Axis = Door->GetActorTransform();
    const FVector Leaf = Axis.TransformPosition(FVector(55., 0., 110.));
    const FVector Eye = Leaf - Runtime->GetActorForwardVector() * 105. + FVector::UpVector * 52.;
    const FHitResult Lock = Ray(Eye, Leaf);
    if (!TestTrue(TEXT("The existing EXIT unlock accepts the floor key through the real leaf"),
        Lock.GetActor() == Door && Exit->HandleUse(Player, Eye, Lock) && Exit->IsUnlockInProgress())) return false;
    Exit->TickPlayer(Player, 1.55f);
    const auto FinishLeaf = [&]
    {
        for (int32 Step = 0; Step < 240 && Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Step)
            Door->AdvanceMotion(1.0f / 60.f);
    };
    for (const double Side : {1., -1.})
    {
        if (!Door->TryBodyOpen(Axis.TransformPosition(FVector(50., Side * 40., 0.)),
            Axis.TransformVectorNoScale(FVector(0., -Side * 25., 0.)), .1f, false, 1.f)) continue;
        FinishLeaf();
        break;
    }
    if (!TestTrue(TEXT("The existing native body door remains passable"), Door->IsPassable())) return false;
    Pawn->SetActorLocation(Stair->ToWorld({.70f, 0.f, 1.42f}) +
        FVector::UpVector * Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
        false, nullptr, ETeleportType::TeleportPhysics);
    Runtime->UpdateWalkableStair(*Pawn, .016f);
    FinishLeaf();
    Runtime->UpdateWalkableStair(*Pawn, .25f);
    Runtime->UpdateWalkableStair(*Pawn, .06f);
    if (!TestTrue(TEXT("The actual stair rebase builds the pinned Floor 2 station with a fresh key"),
        Runtime->GetOpeningFloor() == 2 && Runtime->GetOpeningFloorSeed() == -1444133316 &&
        Runtime->GetOpeningPlanHash() == 0x3c766d3d13e719b9ULL &&
        !Exit->HasStairKey() && !Exit->IsStairKeyReadyForHud() && Runtime->GetCaughtRunStats().KeysTaken == 1)) return false;
    return ExercisePickup(2);
}

#endif
