#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStreamedDoor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace frontrooms::migration::reception_door;

    UStaticMeshComponent* ReceptionPart(AFrontRoomsStreamedDoor& Door, FName Name)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Door);
        auto** Part = Parts.FindByPredicate([Name](const UStaticMeshComponent* Candidate) { return Candidate->GetFName() == Name || Candidate->GetName().StartsWith(Name.ToString() + TEXT("_")); });
        return Part ? *Part : nullptr;
    }

    bool MountsKit(const UStaticMeshComponent* Part, const TCHAR* Kit)
    {
        return Part && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().StartsWith(Kit);
    }

    bool HasWiredGlass(const UStaticMeshComponent& Part)
    {
        for (int32 I = 0; I < Part.GetNumMaterials(); ++I)
            if (const auto* Material = Part.GetMaterial(I); Material && Material->GetFName() == TEXT("M_Glass_WiredBalanced"))
                return true;
        return false;
    }

    void CheckMounted(FAutomationTestBase& Test, AFrontRoomsStreamedDoor& Door, FVector Inside, bool bTall)
    {
        const float Top = bTall ? TallTopCm : RegularTopCm;
        const FTransform Frame = Door.GetActorTransform();
        const bool bStationFaceS = Frame.InverseTransformPosition(Inside).Y > 0.;
        const TCHAR* Leaf = bTall
            ? (bStationFaceS ? TEXT("Kit_DoorLeaf_ReceptionTallP_DA") : TEXT("Kit_DoorLeaf_ReceptionTall_DA"))
            : (bStationFaceS ? TEXT("Kit_DoorLeaf_ReceptionP_DA") : TEXT("Kit_DoorLeaf_Reception_DA"));
        Test.TestTrue(TEXT("FrontRoomsMapWorld's two-cell height guard selects the native opening"), FMath::IsNearlyEqual(Door.GetOpeningTopCm(), Top));
        Test.TestTrue(TEXT("Map role chooses the reception leaf, and the secure side retains its lite screws"),
            MountsKit(ReceptionPart(Door, TEXT("LeafMesh")), Leaf));
        Test.TestTrue(TEXT("Physical opening chooses its matching authored steel DA casing"),
            MountsKit(ReceptionPart(Door, TEXT("FrameMesh")), bTall ? TEXT("Kit_DoorFrame_SteelTall_DA") : TEXT("Kit_DoorFrame_Steel_DA")));
        auto* Body = ReceptionPart(Door, TEXT("LeafMesh"));
        if (Body) Test.TestTrue(TEXT("Original visible lite uses the actual balanced wired-glass surface"), HasWiredGlass(*Body));
        auto* Box = Cast<UBoxComponent>(Door.GetDefaultSubobjectByName(TEXT("LeafCollision")));
        if (Test.TestNotNull(TEXT("One solid box remains behind the glazed leaf"), Box))
        {
            Test.TestTrue(TEXT("Actual leaf box matches Unity's full opening minus 2cm leaf gap"),
                Box->GetUnscaledBoxExtent().Equals(FVector(49., 2.5, (Top - LeafGapCm) * .5), .001));
            const auto Glass = GlassRect(Top);
            const FVector Lite = Frame.TransformPosition(FVector(50., 0., (Glass.bottom + Glass.top) * .5));
            const FVector Axis = Door.GetActorRightVector() * 25.;
            FHitResult Solid;
            Test.TestTrue(TEXT("Visibility trace reaches the solid leaf even at pane height"),
                Door.GetWorld()->LineTraceSingleByChannel(Solid, Lite - Axis, Lite + Axis, ECC_Visibility) && Solid.GetComponent() == Box);
            Test.TestTrue(TEXT("Source player sight alone sees inside the rectangular lite"), Door.PassesReceptionPlayerSight(Lite));
            Test.TestFalse(TEXT("The source 10mm wooden border still blocks player sight"), Door.PassesReceptionPlayerSight(
                Frame.TransformPosition(FVector(Glass.left + .5, 0., (Glass.bottom + Glass.top) * .5))));
        }
        Test.TestFalse(TEXT("An original reception gate remains protected from Relay moves"), Door.RelayMayOpen() || Door.RelayMayBreak());
        FTransform Keyhole;
        if (Test.TestTrue(TEXT("Station face has the actual round cylinder and plug socket"), Door.GetReceptionKeyhole(Keyhole)))
        {
            const double Sign = bStationFaceS ? 1. : -1.;
            Test.TestTrue(TEXT("The cylinder is mounted only on the correct station side, 7mm ahead of the authored anchor"),
                Frame.InverseTransformPosition(Keyhole.GetLocation()).Equals(FVector(92., Sign * 2.9, 100.), .03));
            Test.TestTrue(TEXT("The original cylinder's face points toward the station"),
                FVector::DotProduct(Keyhole.GetRotation().GetForwardVector(), Inside - Keyhole.GetLocation()) > 0.);
        }
        Test.TestTrue(TEXT("The regular mortise latch, strike and deadbolt are all actual imported meshes"),
            MountsKit(ReceptionPart(Door, TEXT("ReceptionMortiseLatch")), TEXT("Kit_Lock_Latchbolt_Mortise_DA")) &&
            MountsKit(ReceptionPart(Door, TEXT("ReceptionMortiseStrike")), TEXT("Kit_Lock_StrikeMortise_DA")) &&
            MountsKit(ReceptionPart(Door, TEXT("ReceptionDeadbolt")), TEXT("Kit_Lock_Deadbolt")));
        const double Sign = bStationFaceS ? 1. : -1.;
        auto* GuardA = ReceptionPart(Door, TEXT("ReceptionGuardA"));
        auto* GuardB = ReceptionPart(Door, TEXT("ReceptionGuardB"));
        if (Test.TestTrue(TEXT("Both stationary steel jamb guards use their authored kit"),
            MountsKit(GuardA, TEXT("Kit_DoorGuard_FrameDA")) && MountsKit(GuardB, TEXT("Kit_DoorGuard_FrameDA"))))
        {
            const FVector UpA = Frame.InverseTransformVectorNoScale(GuardA->GetUpVector());
            const FVector UpB = Frame.InverseTransformVectorNoScale(GuardB->GetUpVector());
            const FVector StationNormal = Frame.GetRotation().GetRightVector() * Sign;
            const double Facing = FVector::DotProduct(GuardA->GetForwardVector(), StationNormal);
            const double BackFacing = FVector::DotProduct(GuardB->GetForwardVector(), StationNormal);
            Test.TestTrue(*FString::Printf(TEXT("Guard anchors for %s (north %d, face %s). A %s up %s, B %s up %s, facing %.4f"),
                    *Door.GetEdgeKey().Cell.ToString(), Door.GetEdgeKey().bNorth, bStationFaceS ? TEXT("S") : TEXT("P"),
                    *GuardA->GetRelativeLocation().ToString(), *UpA.ToString(), *GuardB->GetRelativeLocation().ToString(), *UpB.ToString(), Facing),
                GuardA->GetRelativeLocation().Equals(FVector(bStationFaceS ? .2 : 99.8, Sign * 9.11, 71.), .001) &&
                GuardB->GetRelativeLocation().Equals(FVector(bStationFaceS ? 99.8 : .2, Sign * 9.11, 71.), .001) &&
                UpA.Equals(FVector::UpVector, .001) && UpB.Equals(FVector::DownVector, .001) && Facing > .999 && BackFacing > .999);
            for (const auto* Guard : {GuardA, GuardB})
                Test.TestTrue(TEXT("A station guard is frame-parented, render-only and shadowless"),
                    Guard->GetAttachParent() == ReceptionPart(Door, TEXT("FrameMesh")) && !Guard->CastShadow &&
                    Guard->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        }
    }
    void CheckLiveTurn(FAutomationTestBase& Test, UWorld& World, UFrontRoomsReceptionComponent& Gate,
        const FFrontRoomsStationEnvironment& Station, AFrontRoomsStreamedDoor& E1, AFrontRoomsStreamedDoor& E2)
    {
        const auto Aim = [&](FVector Eye, FVector Point)
        {
            struct FAim { FVector Eye, Forward; FHitResult Hit; };
            FAim Result{Eye, (Point - Eye).GetSafeNormal(), FHitResult{}};
            World.LineTraceSingleByChannel(Result.Hit, Eye, Eye + Result.Forward * AFrontRoomsStreamedDoor::Reach, ECC_Visibility);
            return Result;
        };
        const auto Use = [&](const auto& Target) { return Gate.HandleUse(nullptr, Target.Eye, Target.Forward, Target.Hit); };
        const auto Tick = [&](const auto& Target, float GameDelta, float RealDelta)
        {
            Gate.TickPlayer(nullptr, Target.Eye, Target.Forward, Target.Hit, GameDelta, RealDelta);
        };
        if (!Station.KeyTarget.IsValid() || !Station.PlacardTarget.IsValid())
        {
            Test.AddError(TEXT("Normal reception interaction targets are unavailable."));
            return;
        }
        const FVector KeyPosition = Station.KeyTarget->Bounds.Origin;
        const FVector PlanPosition = Station.PlacardTarget->Bounds.Origin;
        const auto Plan = Aim(PlanPosition + Station.PlacardPose.GetRotation().GetForwardVector() * 140., PlanPosition);
        const auto Key = Aim(KeyPosition + FVector(-75., 0., 55.), KeyPosition);
        if (!Test.TestTrue(TEXT("Use the real evacuation plan and take the actual desk key"),
            Plan.Hit.GetComponent() == Station.PlacardTarget.Get() && Key.Hit.GetComponent() == Station.KeyTarget.Get() &&
            Use(Plan) && Gate.IsCloseUpOpen()))
            return;
        Tick(Plan, 0.f, 5.01f);
        Use(Plan);
        if (!Test.TestTrue(TEXT("The actual plan gate files its read and allows the key"), Gate.HasRead() && Use(Key) && Gate.HasKey()))
            return;

        FTransform RestPose;
        auto* Deadbolt = ReceptionPart(E1, TEXT("ReceptionDeadbolt"));
        auto* Plug = ReceptionPart(E1, TEXT("ReceptionLockPlug"));
        if (!Deadbolt || !Plug || !E1.GetReceptionKeyhole(RestPose))
        {
            Test.AddError(TEXT("The real E1 lock does not have an authored pose."));
            return;
        }
        const FVector At = E1.GetActorTransform().TransformPosition(FVector(50., 0., 108.));
        const auto Door = Aim(At + RestPose.GetRotation().GetForwardVector() * 85. + FVector::UpVector * 55., At);
        const FQuat RestPlug = Plug->GetRelativeRotation().Quaternion();
        const auto Angle = [&]()
        {
            return FMath::RadiansToDegrees(Plug->GetRelativeRotation().Quaternion().AngularDistance(RestPlug));
        };
        const double BoltAt = Deadbolt->GetRelativeLocation().X;
        if (!Test.TestTrue(TEXT("Turn the real E1 cylinder from the station side"), Door.Hit.GetActor() == &E1 && Use(Door) && Gate.IsUnlockInProgress()))
            return;
        Tick(Door, .80f, .80f);
        Test.TestTrue(TEXT("The real plug has the exact curve before commit and the bolt stays thrown"),
            FMath::IsNearlyEqual(Angle(), double(PlugDegrees(.80f)), .02)
            && FMath::IsNearlyEqual(Deadbolt->GetRelativeLocation().X, BoltAt, .001)
            && E1.IsOpeningLocked() && E2.IsOpeningLocked());
        Test.TestTrue(TEXT("Back cancels the live rest without spending the key"), Gate.HandleBack() && Gate.HasKey() && !Gate.IsUnlocked());
        Tick(Door, CancelTail * .5f, CancelTail * .5f);
        Test.TestTrue(TEXT("The canceled plug eases halfway back in the native return tail"),
            FMath::IsNearlyEqual(Angle(), double(PlugDegrees(.80f)) * .5, .02));
        Tick(Door, CancelTail * .5f, CancelTail * .5f);
        Test.TestTrue(TEXT("The canceled control returns the cylinder exactly to its original orientation"), FMath::Abs(Angle()) < .02);

        if (!Test.TestTrue(TEXT("Re-use the same real E1 collider normally"), Use(Door) && Gate.IsUnlockInProgress())) return;
        Tick(Door, .90f, .90f);
        Test.TestTrue(TEXT("Both leaves unlock once, with the active deadbolt only halfway through its travel at .90 seconds"),
            Gate.IsUnlocked() && !Gate.HasKey() && !E1.IsOpeningLocked() && !E2.IsOpeningLocked()
            && FMath::IsNearlyEqual(Angle(), 90., .02)
            && FMath::IsNearlyEqual(BoltAt - Deadbolt->GetRelativeLocation().X, DeadboltTravelCm * .5, .002));
        Tick(Door, .10f, .10f);
        Test.TestTrue(TEXT("The actual plug returns and the deadbolt lands fully drawn"),
            FMath::Abs(Angle()) < .02 && FMath::IsNearlyEqual(BoltAt - Deadbolt->GetRelativeLocation().X, double(DeadboltTravelCm), .002));
    }

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsReceptionDoorArtTest, "FrontRooms.Reception.DoorArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsReceptionDoorArtTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::reception_door;
    TestEqual(TEXT("Two source Standard ceilings authorize the 8-foot opening"), OpeningTopCm(290.f, 290.f), 243.8f);
    TestEqual(TEXT("The lower of the two actual ceilings determines the fallback"), OpeningTopCm(540.f, 240.f), 210.f);
    TestEqual(TEXT("The actual 2.683m boundary includes equality"), OpeningTopCm(268.3f, 540.f), 243.8f);
    TestTrue(TEXT("Original turn reaches 10 degrees at the resist split and 90 at turn end"),
        FMath::IsNearlyEqual(PlugDegrees(.68f + (.9f - .68f) * .35f), 10.f, .0001f)
        && FMath::IsNearlyEqual(PlugDegrees(.90f), 90.f) && FMath::IsNearlyEqual(PlugDegrees(.95f), 45.f, .001f));
    TestTrue(TEXT("Source bolt travel begins only at commit and takes 80ms"),
        BoltDraw(.85f) == 0.f && FMath::IsNearlyEqual(BoltDraw(.90f), .5f, .001f)
        && FMath::IsNearlyEqual(BoltDraw(.94f), 1.f, .001f));

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create real isolated reception world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    if (!TestTrue(TEXT("Prepare the actual campaign reception group and stream both new doors"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation()))) return false;
    const auto* Station = Runtime->GetOpeningStation();
    auto* E1 = Runtime->FindLoadedDoor(Runtime->GetReceptionEdge(0));
    auto* E2 = Runtime->FindLoadedDoor(Runtime->GetReceptionEdge(1));
    if (!TestNotNull(TEXT("Reception station"), Station) || !TestNotNull(TEXT("E1 actual door"), E1) ||
        !TestNotNull(TEXT("E2 actual door"), E2)) return false;
    CheckMounted(*this, *E1, Station->PlacardPose.GetLocation(), true);
    CheckMounted(*this, *E2, Station->PlacardPose.GetLocation(), true);
    if (auto* Gate = Runtime->GetReception()) CheckLiveTurn(*this, *World, *Gate, *Station, *E1, *E2);

    // The real runtime components exercise the lower opening guard and the source's retained model after unlock.
    auto* Short = World->SpawnActor<AFrontRoomsStreamedDoor>(FVector(120000., 120000., 0.), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Spawn the guarded 2.1m original reception fallback"), Short)) return false;
    FFrontRoomsStreamedDoorRest Closed;
    Short->InitializeDoor({FIntPoint(1, 1), true}, nullptr, Closed, EFrontRoomsDoorFinish::Reception, RegularTopCm, Face::P);
    Short->SetOpeningLock(true, true);
    CheckMounted(*this, *Short, Short->GetActorLocation() - FVector::RightVector * 75., false);
    const auto* Bolt = ReceptionPart(*Short, TEXT("ReceptionDeadbolt"));
    if (Bolt)
    {
        const FVector Thrown = Bolt->GetRelativeLocation();
        Short->SetOpeningLock(false, true);
        TestTrue(TEXT("Unlock retracts that existing bolt 2.5cm and retains the locked reception model"),
            FMath::IsNearlyEqual(Thrown.X - Bolt->GetRelativeLocation().X, DeadboltTravelCm, .001)
            && MountsKit(ReceptionPart(*Short, TEXT("LeafMesh")), TEXT("Kit_DoorLeaf_Reception_DA"))
            && MountsKit(ReceptionPart(*Short, TEXT("ReceptionLockCylinder")), TEXT("Kit_Lock_CylinderRound")));
    }

    const auto* ModelLeaf = ReceptionPart(*E1, TEXT("LeafMesh"));
    if (!TestNotNull(TEXT("Live E1 hardware before restoring a source break record"), ModelLeaf)) return false;
    for (int32 Sign : {-1, 1})
    {
        auto* Restored = World->SpawnActor<AFrontRoomsStreamedDoor>(FVector(121000., Sign * 120000., 0.), FRotator::ZeroRotator);
        if (!Restored) return false;
        FFrontRoomsStreamedDoorRest Stage;
        Stage.RelayDamage = 3;
        Stage.DamageSourceSide = float(Sign);
        Restored->InitializeDoor({FIntPoint(2, 1), false}, nullptr, Stage, EFrontRoomsDoorFinish::Reception, TallTopCm, Face::S);
        const auto* Body = ReceptionPart(*Restored, TEXT("DamagedBody"));
        TestTrue(TEXT("Tall damage restore uses the Unity P hand XOR burst direction for the retained wired lite"),
            MountsKit(Body, Sign > 0 ? TEXT("Kit_DoorLeafBreak_ReceptionTall_DA") : TEXT("Kit_DoorLeafBreak_ReceptionTallP_DA"))
            && Body && HasWiredGlass(*Body));
        TestTrue(TEXT("Tall casing reuses its own D2 insert instead of collapsing to the normal height"),
            MountsKit(ReceptionPart(*Restored, TEXT("BreakFrameBody")), TEXT("Kit_DoorFrameBreak_SteelTall_DA"))
            && MountsKit(ReceptionPart(*Restored, TEXT("BreakFrameInsert")), TEXT("Kit_DoorFrameBreak_SteelTall_DA_ins_D2")));
    }
    return !HasAnyErrors();
}
#endif
