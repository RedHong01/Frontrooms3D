#include "FrontRoomsExitChain.h"
#include "FrontRoomsExitChainMotion.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsExitChainArtTest, "FrontRooms.Doors.ExitChainArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsExitChainArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("EXIT chain test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(FVector(100.f, 500.f, 0.f), FRotator(0, 35, 0));
    if (!TestNotNull(TEXT("Real streamed EXIT leaf"), Door)) return false;

    FFrontRoomsExitEnvironment Art;
    if (!TestTrue(TEXT("The streamed EXIT attaches its actual imported entrance hardware"), Door->UseExitAppearance(Art)))
        return false;
    const auto* Locked = Door->FindComponentByTag<USceneComponent>(TEXT("FrontRoomsExitChainLocked"));
    const auto* Released = Door->FindComponentByTag<USceneComponent>(TEXT("FrontRoomsExitChainReleased"));
    if (!TestNotNull(TEXT("The EXIT has a locked leaf group"), Locked) ||
        !TestNotNull(TEXT("The EXIT has a released shut-frame group"), Released)) return false;
    TestTrue(TEXT("The two visual states use different structural roots"),
        Locked->GetAttachParent() != Released->GetAttachParent() && Released->GetAttachParent() == Door->GetRootComponent());

    Door->SetOpeningLock(true, true);
    TestTrue(TEXT("The locked EXIT reveals only the chain around its crossbar"),
        Locked->IsVisible() && !Released->IsVisible());
    const FTransform Shut = Released->GetComponentTransform();
    const FTransform InitialLeaf = Locked->GetComponentTransform();

    auto* Motion = Door->FindComponentByClass<UFrontRoomsExitChainMotion>();
    if (!TestNotNull(TEXT("The EXIT owns its independently ticking release"), Motion)) return false;
    FrontRoomsExitChain::BeginTurn(*Door);
    FrontRoomsExitChain::UpdateTurn(*Door, .60f);
    TestTrue(TEXT("The key shot poses the physical lock before commit"),
        Motion->IsPlaying() && Door->IsOpeningLocked() && !Locked->IsVisible());
    FrontRoomsExitChain::FinishTurn(*Door, false, true);
    TestTrue(TEXT("A shot abort restores the same still-locked state"),
        !Motion->IsPlaying() && Locked->IsVisible() && !Released->IsVisible());

    FrontRoomsExitChain::BeginTurn(*Door);
    FrontRoomsExitChain::UpdateTurn(*Door, .85f);
    Door->SetOpeningLock(false, true);
    FrontRoomsExitChain::UpdateTurn(*Door, .93f);
    TestTrue(TEXT("Commit preserves the moving released chain across its slip"),
        Motion->IsPlaying() && !Door->IsOpeningLocked() && Released->IsVisible());
    bool bCracked = false;
    for (int32 Frame = 1; Frame <= 190 && Motion->IsPlaying(); ++Frame)
    {
        const float Clock = .93f + Frame / 60.f;
        if (!bCracked && Clock >= 1.f)
        {
            const FVector PushFace = Door->GetActorTransform().TransformPosition(FVector(50.f, 150.f, 0.f));
            Door->CrackAfterKeyTurn(PushFace, true);
            bCracked = true;
        }
        FrontRoomsExitChain::UpdateTurn(*Door, Clock);
    }
    TestTrue(TEXT("The native crack uses the source push face"),
        bCracked && FMath::IsNearlyEqual(Locked->GetAttachParent()->GetRelativeRotation().Yaw, -10.f));
    TestTrue(TEXT("The source fall completes before the cached chain takes over"), !Motion->IsPlaying());
    TestTrue(TEXT("The released chain rests on the shut frame even after the physical leaf cracks"),
        !Locked->IsVisible() && Released->IsVisible() && Released->GetComponentTransform().Equals(Shut)
        && !Locked->GetComponentTransform().Equals(InitialLeaf));
    TestEqual(TEXT("The normal EXIT crack is preserved"), Door->GetDoorOpenAngle(), AFrontRoomsStreamedDoor::UnlockDegrees);

    for (const USceneComponent* State : {Locked, Released})
    {
        const auto* Mesh = Cast<UStaticMeshComponent>(State->GetChildComponent(0));
        if (!TestNotNull(TEXT("Each authored state has one generated chain mesh"), Mesh)) return false;
        const UStaticMesh* Asset = Mesh->GetStaticMesh();
        if (!TestNotNull(TEXT("The generated native chain mesh has an asset"), Asset)) return false;
        TestEqual(TEXT("The chain contains all 35 authored links at LOD 0"), Asset->GetNumTriangles(0), 5040);
        TestEqual(TEXT("The chain contains the authored LOD 1"), Asset->GetNumTriangles(1), 2240);
        TestEqual(TEXT("The chain keeps the authored no-cull LOD 2"), Asset->GetNumTriangles(2), 1260);
        TestTrue(TEXT("A13 dressing keeps character collision on the physical leaf only"),
            Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    }
    return true;
}

#endif
