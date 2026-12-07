#include "FrontRoomsStairReceptacle.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairReceptacleTest, "FrontRooms.Stair.Receptacle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairReceptacleTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Stair outlet test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Procedural fixture owner"), Owner)) return false;
    auto* Parent = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Parent);
    Parent->RegisterComponent();
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Owner);
    Owner->AddInstanceComponent(Phone);
    Phone->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);

    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    FFrontRoomsStairReceptacle StairOutlet;
    const FVector Original(135., 133., -304.);
    if (!TestTrue(TEXT("Build original handy box and pan-height conduit"),
        StairOutlet.Build(*Owner, *Parent, Original, -5.3, false, Parts))) return false;
    auto* Box = Parts.Num() ? Cast<UStaticMeshComponent>(Parts[0].Get()) : nullptr;
    if (!TestNotNull(TEXT("Visible stair outlet"), Box)) return false;
    const FVector FaceReach(0., -1., 0.);
    const FVector OriginalEye = Original + FaceReach * 100.;
    TestTrue(TEXT("Shell outlet cannot be used before the 3.50 m rebase"),
        Phone->FindAim(nullptr, OriginalEye, -FaceReach).Target == EFrontRoomsPhoneTarget::None);
    TestTrue(TEXT("Handy box stays render-only on the isolated stair light channel"),
        Box->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_OutletHandyBox")) &&
        Box->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        !Box->LightingChannels.bChannel0 && Box->LightingChannels.bChannel1);

    int32 Conduit = 0, Straps = 0;
    double LastTop = 0.;
    for (const auto& Part : Parts)
        if (auto* Piece = Cast<UStaticMeshComponent>(Part.Get()))
        {
            if (Piece->ComponentHasTag(TEXT("FrontRooms.Stair.Receptacle.Conduit")))
            {
                ++Conduit;
                LastTop = Piece->GetComponentLocation().Z + 100. * Piece->GetComponentScale().Z;
            }
            if (Piece->ComponentHasTag(TEXT("FrontRooms.Stair.Receptacle.Strap"))) ++Straps;
        }
    TestTrue(TEXT("The source 2.8944 m run has three tiles, two straps and reaches the underside"),
        Conduit == 3 && Straps == 2 && FMath::IsNearlyEqual(LastTop, -5.3, .01));

    const FVector Rebase(0., 0., 350.);
    Parent->AddWorldOffset(Rebase);
    StairOutlet.SetDocking(true);
    FVector Eye = OriginalEye + Rebase;
    const FFrontRoomsPhoneAim Aim = Phone->FindAim(nullptr, Eye, -FaceReach);
    TestTrue(TEXT("Phone targets the rebased handy box and exact transformer blade anchor"),
        Aim.Target == EFrontRoomsPhoneTarget::NoCharger &&
        Aim.Point.Equals(Original + Rebase + FaceReach * 5.5, .01) &&
        Aim.PlugPose.GetLocation().Equals(Original + Rebase + FaceReach * 5.14 + FVector(0.,0.,1.945), .01));
    TestTrue(TEXT("The old location remains unavailable after rebase"),
        Phone->FindAim(nullptr, OriginalEye, -FaceReach).Target == EFrontRoomsPhoneTarget::None);

    auto* Pickup = NewObject<USceneComponent>(Owner);
    Pickup->RegisterComponent();
    const FVector PickupPoint = Eye - FaceReach * 40.;
    Pickup->SetWorldLocation(PickupPoint);
    Phone->SetChargerPickup(Pickup, PickupPoint);
    if (!TestTrue(TEXT("Ordinary charging-set pickup and outlet use enter the real dock state"),
        Phone->HandleUse(nullptr, Eye, -FaceReach) && Phone->HandleUse(nullptr, Eye, -FaceReach) &&
        Phone->IsDocked())) return false;
    TestTrue(TEXT("Actual dock selected the stair receptacle blade pose"),
        Phone->GetDockPose().bStairLighting &&
        Phone->GetDockPose().Transformer.GetLocation().Equals(Aim.PlugPose.GetLocation(), .01));
    Phone->HandleUse(nullptr, Eye, -FaceReach);
    StairOutlet.SetDocking(false);
    TestTrue(TEXT("Unregistering the outgoing shell removes the interaction"),
        Phone->FindAim(nullptr, Eye, -FaceReach).Target == EFrontRoomsPhoneTarget::None);

    FFrontRoomsStairReceptacle Vestibule;
    const FVector VestibuleLocal(0., 124., 46.);
    if (!TestTrue(TEXT("The C22 vestibule builds the source outlet and docks immediately"),
        Vestibule.Build(*Owner, *Parent, VestibuleLocal, 240., true, Parts))) return false;
    Eye = VestibuleLocal + Rebase + FaceReach * 100.;
    const auto ParkedAim = Phone->FindAim(nullptr, Eye, -FaceReach);
    if (!TestTrue(TEXT("The live phone immediately aims at the C22 outlet"),
        ParkedAim.Target == EFrontRoomsPhoneTarget::Outlet)) return false;
    const FVector Handoff(2400., -38400., 0.);
    Parent->AddWorldOffset(Handoff);
    const auto PromotedAim = Phone->FindAim(nullptr, Eye + Handoff, -FaceReach);
    TestTrue(TEXT("The registered outlet and authored blade anchor follow a warm title handoff"),
        PromotedAim.Target == EFrontRoomsPhoneTarget::Outlet && PromotedAim.OutletKey == ParkedAim.OutletKey &&
        PromotedAim.bStairLighting && PromotedAim.Normal.Equals(ParkedAim.Normal, .01) &&
        PromotedAim.Point.Equals(ParkedAim.Point + Handoff, .01) &&
        PromotedAim.PlugPose.GetLocation().Equals(ParkedAim.PlugPose.GetLocation() + Handoff, .01));
    TestTrue(TEXT("The promoted outlet has no ghost at its parked title position"),
        Phone->FindAim(nullptr, Eye, -FaceReach).Target == EFrontRoomsPhoneTarget::None);
    Vestibule.SetDocking(false);
    TestTrue(TEXT("The promoted outlet's original key unregisters in its new location"),
        Phone->FindAim(nullptr, Eye + Handoff, -FaceReach).Target == EFrontRoomsPhoneTarget::None);
    return true;
}

#endif
