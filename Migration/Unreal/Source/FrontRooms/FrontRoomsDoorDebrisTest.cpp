#include "FrontRoomsDoorDebris.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    USceneComponent* MakeStationaryFrame(UWorld& World, FVector Position)
    {
        AActor* Owner = World.SpawnActor<AActor>();
        if (!Owner) return nullptr;
        auto* Frame = NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Frame);
        Owner->AddInstanceComponent(Frame);
        Frame->RegisterComponent();
        Frame->SetWorldLocationAndRotation(Position, FRotator(0., 90., 0.));
        return Frame;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorDebrisTest, "FrontRooms.Doors.VeneerDebris",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorDebrisTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Venezia debris fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    USceneComponent* Frame = MakeStationaryFrame(*World, FVector(140., 280., 36.));
    USceneComponent* Opposite = MakeStationaryFrame(*World, FVector(740., 280., 36.));
    if (!TestNotNull(TEXT("Stationary map hinge"), Frame) ||
        !TestNotNull(TEXT("Second stationary map hinge"), Opposite)) return false;

    FFrontRoomsDoorDebris Debris;
    FFrontRoomsDoorDebris Mirror;
    ON_SCOPE_EXIT { Debris.Reset(); Mirror.Reset(); };
    if (!TestTrue(TEXT("Venezia motif 2 and authored throw 3 load"), Debris.Start(*Frame, 2, 3, 1.f))
        || !TestTrue(TEXT("Same original throw mirrored"), Mirror.Start(*Opposite, 2, 3, -1.f)))
        return false;

    TestEqual(TEXT("Desktop spawns the latch strip and thirty chips"), Debris.PieceCount(), 31);
    auto* Strip = Debris.Strip();
    auto* FlippedStrip = Mirror.Strip();
    auto* Pivot = Debris.StripPivot();
    if (!TestNotNull(TEXT("Real latch strip component"), Strip) ||
        !TestNotNull(TEXT("Mirrored latch strip component"), FlippedStrip) ||
        !TestNotNull(TEXT("Animated latch strip pivot"), Pivot)) return false;

    TestTrue(TEXT("Uses the authored motif 2 mesh"), Strip->GetStaticMesh()->GetName().EndsWith(TEXT("Deb2_deb_strip")));
    // Original motif 2 centroid is baked into the imported vertex locations.
    const FVector Centroid(93.7621, 1.6581, 104.0052);
    const FVector ImportedBoundsCentre(95.5083, 1.2952, 105.0150);
    TestTrue(TEXT("UE mesh bounds match the original door-space geometry"),
        Strip->GetStaticMesh()->GetBoundingBox().GetCenter().Equals(ImportedBoundsCentre, .02));
    TestTrue(TEXT("The stationary frame owns the authored moving pivot"), Pivot->GetAttachParent() == Frame);
    TestTrue(TEXT("The mesh removes its baked origin at the animated pivot"), Strip->GetAttachParent() == Pivot &&
        Strip->GetRelativeLocation().Equals(-Centroid, .001));
    TestTrue(TEXT("Visual debris does not change movement collision"), Strip->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

    // Original motif 2 rest plus throw 3 frame 0 minus its bake rest (Unity metres -> Unreal cm).
    const FVector Start(93.7618, 1.6578, 104.0052);
    TestTrue(TEXT("Playback starts at the original relative key pose"), Pivot->GetRelativeLocation().Equals(Start, .001));
    TestTrue(TEXT("World centroid follows the stationary door's yaw and floor height"),
        Strip->GetComponentTransform().TransformPosition(Centroid).Equals(
            Frame->GetComponentTransform().TransformPosition(Start), .001));

    TestTrue(TEXT("Quarter-second remains active"), Debris.Tick(.25f));
    TestTrue(TEXT("Opposite burst stays active for the same duration"), Mirror.Tick(.25f));
    TestTrue(TEXT("Playback blends authored keys 7 and 8 at fractional frame 7.5"),
        Pivot->GetRelativeLocation().Equals(FVector(91.2693, 20.6063, 80.2657), .001));
    const FVector GeometryProbe = Centroid + FVector(2., -1., 19.);
    const FTransform FramePose = Frame->GetComponentTransform();
    const FVector Positive = FramePose.InverseTransformPosition(
        Strip->GetComponentTransform().TransformPosition(GeometryProbe));
    const FVector Negative = Opposite->GetComponentTransform().InverseTransformPosition(
        FlippedStrip->GetComponentTransform().TransformPosition(GeometryProbe));
    TestTrue(TEXT("Reflection applies to the rotated mesh and its position"),
        Negative.Equals(FVector(Positive.X, -Positive.Y, Positive.Z), .001));
    TestTrue(TEXT("The rotated mesh still follows its authored centroid"),
        Strip->GetComponentTransform().TransformPosition(Centroid).Equals(Pivot->GetComponentLocation(), .001));

    TestTrue(TEXT("Logical break after FINAL can reuse the same assembly"),
        Debris.Start(*Frame, 2, 3, 1.f));
    TestTrue(TEXT("Second start does not rewind the throw"),
        Pivot->GetRelativeLocation().Equals(FVector(91.2693, 20.6063, 80.2657), .001));
    TestFalse(TEXT("Clamps to the final authored key and stops ticking"), Debris.Tick(10.f));
    const FVector End(88.9008, 38.6078, 2.7582);
    TestTrue(TEXT("Settled pose preserves the original final key"), Pivot->GetRelativeLocation().Equals(End, .001));

    const FTransform FinalPose = Strip->GetComponentTransform();
    Debris.Reset();
    TestEqual(TEXT("Stream-out removes the transient assembly"), Debris.PieceCount(), 0);
    if (!TestTrue(TEXT("Stream-in recreates settled original debris"), Debris.Start(*Frame, 2, 3, 1.f, nullptr, true))
        || !TestNotNull(TEXT("Real restored latch strip"), Debris.Strip())) return false;
    TestTrue(TEXT("Settled reload matches the recorded position and rotation"),
        FinalPose.Equals(Debris.Strip()->GetComponentTransform(), .001));
    TestFalse(TEXT("Restoring a broken door never restarts playback"), Debris.Tick(.5f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSteelDoorDebrisTest, "FrontRooms.Doors.SteelDebris",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSteelDoorDebrisTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Steel debris fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    USceneComponent* Frame = MakeStationaryFrame(*World, FVector(140., 280., 36.));
    USceneComponent* MirrorFrame = MakeStationaryFrame(*World, FVector(740., 280., 36.));
    UStaticMesh* Louvre = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelLouvre_DA/Kit_DoorLeaf_SteelLouvre_DA_Kit_DoorLeaf_SteelLouvre_DA_LOD0.Kit_DoorLeaf_SteelLouvre_DA_Kit_DoorLeaf_SteelLouvre_DA_LOD0"));
    if (!TestNotNull(TEXT("Stationary steel hinge"), Frame)
        || !TestNotNull(TEXT("Stationary mirrored hinge"), MirrorFrame)
        || !TestNotNull(TEXT("Original BackOfHouse louvre leaf"), Louvre)) return false;
    auto* Leaf = NewObject<UStaticMeshComponent>(Frame->GetOwner());
    Leaf->SetStaticMesh(Louvre);
    const int32 FinishSlot = Leaf->GetMaterialIndex(TEXT("Door_BackOfHouse_Map"));
    if (!TestTrue(TEXT("Louvre has an authored painted surface"), FinishSlot != INDEX_NONE)) return false;
    UMaterialInterface* LeafFinish = Leaf->GetMaterial(FinishSlot);
    if (!TestNotNull(TEXT("Original BackOfHouse material"), LeafFinish)) return false;

    const auto FindPiece = [](const USceneComponent& Root, const TCHAR* MeshSuffix) -> UStaticMeshComponent*
    {
        for (USceneComponent* Child : Root.GetAttachChildren())
            if (auto* Mesh = Cast<UStaticMeshComponent>(Child);
                Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().EndsWith(MeshSuffix))
                return Mesh;
        return nullptr;
    };

    constexpr auto Family = EFrontRoomsDoorDebrisFamily::Steel;
    FFrontRoomsDoorDebris Debris;
    FFrontRoomsDoorDebris Mirror;
    ON_SCOPE_EXIT { Debris.Reset(); Mirror.Reset(); };
    if (!TestTrue(TEXT("Steel motif 2 and throw 3 load"), Debris.Start(*Frame, 2, 3, 1.f, Leaf, false, Family))
        || !TestTrue(TEXT("Mirrored steel throw loads"), Mirror.Start(*MirrorFrame, 2, 3, -1.f, Leaf, false, Family)))
        return false;
    TestEqual(TEXT("Steel debris has ten enamel chips and six gypsum shards"), Debris.PieceCount(), 16);
    TestNull(TEXT("Steel has no separate latch strip"), Debris.Strip());
    TestNull(TEXT("Steel has no loose latch strip pivot"), Debris.StripPivot());

    auto* Chip = FindPiece(*Frame, TEXT("Steel_DA_Deb2_deb_chip_00"));
    auto* Gypsum = FindPiece(*Frame, TEXT("Steel_DA_Deb2_deb_gyp_00"));
    auto* MirroredChip = FindPiece(*MirrorFrame, TEXT("Steel_DA_Deb2_deb_chip_00"));
    if (!TestNotNull(TEXT("Original enamel chip"), Chip) ||
        !TestNotNull(TEXT("Original gypsum shard"), Gypsum) ||
        !TestNotNull(TEXT("Original mirrored enamel chip"), MirroredChip)) return false;

    const int32 ChipFinishSlot = Chip->GetMaterialIndex(TEXT("Door_Enamel"));
    const int32 GypsumSlot = Gypsum->GetMaterialIndex(TEXT("Door_CoreGypsum"));
    TestTrue(TEXT("Enamel inherits the louvre's authored BackOfHouse finish"),
        ChipFinishSlot != INDEX_NONE && Chip->GetMaterial(ChipFinishSlot) == LeafFinish);
    TestTrue(TEXT("Gypsum keeps its imported material"),
        GypsumSlot != INDEX_NONE && Gypsum->GetMaterial(GypsumSlot) &&
        Gypsum->GetMaterial(GypsumSlot) == Gypsum->GetStaticMesh()->GetMaterial(GypsumSlot));
    TestTrue(TEXT("Steel uses the actual imported door-space mesh bounds"),
        Chip->GetStaticMesh()->GetBoundingBox().GetCenter().Equals(FVector(97.6141, 2.9214, 103.9926), .02));
    const FVector BakedCentroid(97.5906, 2.9199, 104.0831);
    TestTrue(TEXT("Key zero recovers the original chip's door-space centroid"),
        Chip->GetRelativeTransform().TransformPosition(BakedCentroid).Equals(FVector(97.5908, 2.9204, 104.083), .001));

    Debris.Tick(.25f);
    Mirror.Tick(.25f);
    const FVector QuarterSecond(-30.1072, 89.0879, 96.684);
    TestTrue(TEXT("Rotating steel chip follows keys 7 and 8 in the original clip"),
        Chip->GetRelativeTransform().TransformPosition(BakedCentroid).Equals(QuarterSecond, .001));
    TestTrue(TEXT("Negative burst mirrors the rotated steel geometry"),
        MirroredChip->GetRelativeTransform().TransformPosition(BakedCentroid).Equals(
            FVector(QuarterSecond.X, -QuarterSecond.Y, QuarterSecond.Z), .001));

    Debris.Reset();
    if (!TestTrue(TEXT("Steel stream-in loads the settled frame"), Debris.Start(*Frame, 2, 3, 1.f, Leaf, true, Family)))
        return false;
    Chip = FindPiece(*Frame, TEXT("Steel_DA_Deb2_deb_chip_00"));
    if (!TestNotNull(TEXT("Settled original enamel chip"), Chip)) return false;
    TestTrue(TEXT("Steel stream-in at its last authored key"),
        Chip->GetRelativeTransform().TransformPosition(BakedCentroid).Equals(FVector(-146.7492, 61.0634, .056), .001));
    TestFalse(TEXT("Settled steel does not restart playback"), Debris.IsPlaying());
    return true;
}

#endif
