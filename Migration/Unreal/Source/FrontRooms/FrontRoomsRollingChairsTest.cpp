#include "FrontRoomsRollingChairs.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetCompilingManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRollingChairsTest, "FrontRooms.Office.RollingChairs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The rule itself has its own test (frontrooms_caster_chair_test). Here real meshes, a real door and a real walker feed it.
bool FFrontRoomsRollingChairsTest::RunTest(const FString& Parameters)
{
    constexpr float FrameSeconds = 1.f / 60.f;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Rolling chair world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Rule = World->GetSubsystem<UFrontRoomsRollingChairs>();
    auto* Mesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_TaskChair/Kit_TaskChair_Kit_TaskChair_LOD0.Kit_TaskChair_Kit_TaskChair_LOD0"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("The rule runs in a game world"), Rule) || !TestNotNull(TEXT("Task chair"), Mesh) || !TestNotNull(TEXT("Cube"), Cube))
        return false;
    // A mesh that the editor still prepares has no collision yet.
    FAssetCompilingManager::Get().FinishAllCompilation();

    auto* Room = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Room);
    Room->SetRootComponent(Root);
    Root->RegisterComponent();
    const auto Put = [&](UStaticMesh* What, FVector At, FVector Scale, FName Profile)
    {
        auto* Part = NewObject<UStaticMeshComponent>(Room);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetupAttachment(Root);
        Part->SetStaticMesh(What);
        Part->SetCollisionProfileName(Profile);
        Part->SetRelativeLocation(At);
        Part->SetRelativeScale3D(Scale);
        Part->RegisterComponent();
        return Part;
    };
    const auto PutChair = [&](FVector At)
    {
        auto* Chair = Put(Mesh, At, FVector::OneVector, UCollisionProfile::BlockAllDynamic_ProfileName);
        Chair->ComponentTags.Add(TEXT("FrontRooms.OfficeFurniture"));
        return Chair;
    };
    Put(Cube, FVector(0., 0., -50.), FVector(40., 40., 1.), UCollisionProfile::BlockAll_ProfileName);
    constexpr double WallFace = 300.;
    Put(Cube, FVector(WallFace + 10., 0., 125.), FVector(.2, 20., 2.5), UCollisionProfile::BlockAll_ProfileName);

    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Walker = World->SpawnActor<ACharacter>(FVector(-200., 0., 88.), FRotator::ZeroRotator);
    if (!TestTrue(TEXT("A walker"), Controller && Walker)) return false;
    World->AddController(Controller);
    Controller->Possess(Walker);

    // What stays between the walker's body and the chair's box; below zero they stand in each other.
    const auto Gap = [&](const UStaticMeshComponent& Chair)
    {
        FVector Near;
        const float Away = Chair.GetClosestPointOnCollision(Walker->GetActorLocation() * FVector(1., 1., 0.) + FVector(0., 0., 45.), Near);
        return (Away > 0.f ? Away : 0.f) - Walker->GetCapsuleComponent()->GetScaledCapsuleRadius();
    };
    const auto Walk = [&](FVector Velocity, float Seconds, const UStaticMeshComponent* Chair, float& Least)
    {
        for (int32 Frame = FMath::RoundToInt32(Seconds / FrameSeconds); Frame > 0; --Frame)
        {
            Walker->GetCharacterMovement()->Velocity = Velocity;
            Walker->SetActorLocation(Walker->GetActorLocation() + Velocity * FrameSeconds, false, nullptr, ETeleportType::TeleportPhysics);
            Rule->Tick(FrameSeconds);
            if (Chair) Least = FMath::Min(Least, Gap(*Chair));
        }
    };

    // In a pile of furniture, which has not the office's mark, one lies upside down beside the walker's way.
    auto* Heaped = Put(Mesh, FVector(-150., -150., 110.), FVector::OneVector, UCollisionProfile::BlockAllDynamic_ProfileName);
    Heaped->SetRelativeRotation(FRotator(12., 40., 180.));
    const FTransform Lying = Heaped->GetComponentTransform();

    // Walked into at 1.4 m/s: it is pushed along, told once, and rolls on for a hand's breadth or two when they stop.
    const FVector Start(0., 4., 0.);
    auto* Pushed = PutChair(Start);
    float Least = 100.f;
    Walk(FVector::ZeroVector, .5f, nullptr, Least);
    TestTrue(TEXT("A chair that nobody touches stays exactly where it was put up"), Pushed->GetComponentLocation().Equals(Start, 0.));
    Walk(FVector(140., 0., 0.), 1.6f, Pushed, Least);
    const double Carried = Pushed->GetComponentLocation().X;
    auto Proof = Rule->ReadForTest(*Pushed);
    TestTrue(TEXT("It gives way to a body and is pushed along"), Proof.bRolls && Carried > 40. && !Proof.bSettled);
    TestTrue(TEXT("and the body does not stand in it"), Least > -4.f);
    TestEqual(TEXT("A push is told once"), Proof.Pushes, 1);
    Walk(FVector::ZeroVector, 2.f, nullptr, Least);
    const FTransform Rest = Pushed->GetComponentTransform();
    Proof = Rule->ReadForTest(*Pushed);
    AddInfo(FString::Printf(TEXT("Pushed %.0f cm, rolled on %.0f cm, body at most %.1f cm in it, turned %.0f degrees."), Carried - Start.X,
        Rest.GetLocation().X - Carried, FMath::Max(0.f, -Least), Rest.Rotator().Yaw));
    TestTrue(TEXT("It rolls on and comes to rest"), Proof.bSettled && Rest.GetLocation().X > Carried && Rest.GetLocation().X - Carried < 100.);
    TestTrue(TEXT("on the floor it stood on"), FMath::IsNearlyEqual(Rest.GetLocation().Z, Start.Z, .01) && FMath::IsNearlyZero(Rest.Rotator().Roll, .01));
    Walker->SetActorLocation(FVector(-250., -150., 88.), false, nullptr, ETeleportType::TeleportPhysics);
    Walk(FVector(140., 0., 0.), .5f, nullptr, Least);
    TestTrue(TEXT("A chair in a pile stays as it lies, however near anybody comes"),
        Heaped->GetComponentTransform().Equals(Lying, 0.) && !Rule->ReadForTest(*Heaped).bRolls);
    Heaped->DestroyComponent();
    Walker->SetActorLocation(FVector(24., 0., 88.), false, nullptr, ETeleportType::TeleportPhysics);

    // Its room goes and comes back: a chair put up in the same place is where the first was left.
    Pushed->DestroyComponent();
    Walk(FVector::ZeroVector, .1f, nullptr, Least);
    auto* Again = PutChair(Start);
    UFrontRoomsRollingChairs::Place(*Again);
    TestTrue(TEXT("It stands where it was left"), Again->GetComponentTransform().Equals(Rest, .1));

    // Against the wall: it stops there, whole.
    Walk(FVector(220., 0., 0.), 1.6f, nullptr, Least);
    Walk(FVector::ZeroVector, 1.f, nullptr, Least);
    const FBox Stopped = Again->Bounds.GetBox();
    AddInfo(FString::Printf(TEXT("At the wall: %.1f cm from it, %d bumps."), WallFace - Stopped.Max.X, Rule->ReadForTest(*Again).Bumps));
    TestTrue(TEXT("A chair does not go through a wall"), Stopped.Max.X < WallFace + 6.);
    Again->DestroyComponent();

    // A leaf that opens sweeps a chair out of its way; one that shuts does not go through the chair either.
    Walker->SetActorLocation(FVector(-600., 0., 88.), false, nullptr, ETeleportType::TeleportPhysics);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform(FVector(0., -600., 0.)), Spawn);
    if (!TestNotNull(TEXT("A door"), Door)) return false;
    Door->InitializeDoor({}, nullptr, FFrontRoomsStreamedDoorRest());
    const FVector Along = Door->GetActorForwardVector(), Side = Door->GetActorRightVector() * Door->GetLeafSwingDirection();
    auto* Swept = PutChair(Door->GetActorLocation() + Along * 45. + Side * 60.);
    const FVector Before = Swept->GetComponentLocation();
    FFrontRoomsBodyDoorInput Push;
    Push.Feet = Door->GetActorLocation() + Along * 52. - Side * 20.;
    Push.PredictedFeet = Door->GetActorLocation() + Along * 52. - Side * 8.;
    Push.ViewForward = Side;
    Push.DeltaSeconds = .06f;
    Push.RawTilt = 1.f;
    Push.Gait = frontrooms::migration::PlayerGait::Walk;
    for (int32 Turn = 1; Turn <= 2; ++Turn)
    {
        Push.ClockSeconds = Turn * .06;
        const auto Contact = Door->ProbeBodyContact(Push);
        if (Contact) Door->ApplyBodyContact(Push, Contact.GetValue());
    }
    TestTrue(TEXT("The door opens"), Door->GetDoorMotion() == EFrontRoomsDoorMotion::Swing);
    for (int32 Frame = 0; Frame < 180; ++Frame)
    {
        Door->AdvanceMotion(FrameSeconds);
        Rule->Tick(FrameSeconds);
    }
    AddInfo(FString::Printf(TEXT("Leaf at %.1f degrees, chair swept %.0f cm."), Door->GetDoorOpenAngle(),
        FVector::Dist2D(Before, Swept->GetComponentLocation())));
    TestTrue(TEXT("It opens all the way"), Door->GetDoorOpenAngle() > 90.f);
    TestTrue(TEXT("and has swept the chair out of its way"), FVector::Dist2D(Before, Swept->GetComponentLocation()) > 15.);
    return !HasAnyErrors();
}

#endif
