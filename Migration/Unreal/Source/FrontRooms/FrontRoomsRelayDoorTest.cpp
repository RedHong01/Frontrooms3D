#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsDoorBreachLight.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDoorRestTest, "FrontRooms.Doors.RelayRest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayDoorRestTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door test world"), World)) return false;
    const auto NewDoor = [&]()
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        return World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform::Identity, Spawn);
    };
    const auto Advance = [](AFrontRoomsStreamedDoor& Door, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame) Door.AdvanceMotion(1.f / 60.f);
    };

    AFrontRoomsStreamedDoor* Door = NewDoor();
    AFrontRoomsStreamedDoor* Restored = NewDoor();
    AFrontRoomsStreamedDoor* Reception = NewDoor();
    if (!TestNotNull(TEXT("Streamed door actors"), Door) || !Restored || !Reception)
    {
        World->DestroyWorld(false);
        return false;
    }

    const FFrontRoomsDoorEdgeKey Edge{FIntPoint(-14, 5), true};
    const FVector RelayFeet(52.f, 100.f, 0.f);
    Door->InitializeDoor(Edge, nullptr, {});
    TestTrue(TEXT("Free leaf opens away from the Relay"), Door->OpenAjarForRelay(RelayFeet));
    TestTrue(TEXT("Ajar state starts before the leaf has moved"), Door->IsRelayAjar() && !Door->IsLogicallyOpen());
    Advance(*Door, 61);
    TestTrue(TEXT("Ajar rests at thirty degrees and blocks the body"),
        FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), 30.f) && !Door->IsPassable());
    TestTrue(TEXT("The positive-side Relay selected the negative swing"), Door->CaptureStreamedRest().SwingDirection < 0.f);
    TestTrue(TEXT("Relay can push its ajar leaf through"), Door->PushAjarForRelay(RelayFeet));
    Advance(*Door, 25);
    TestTrue(TEXT("Relay can pass while the sound sight ray still observes the logically ajar leaf"),
        Door->IsPassable() && Door->IsRelayAjar() && !Door->IsLogicallyOpen());
    TestTrue(TEXT("Relay returns its leaf to ajar"), Door->SettleAjarForRelay());
    Advance(*Door, 61);
    const auto Ajar = Door->CaptureStreamedRest();
    Restored->InitializeDoor(Edge, nullptr, Ajar);
    TestTrue(TEXT("Streaming restores ajar intent and swing side"),
        Restored->IsRelayAjar() && FMath::IsNearlyEqual(Restored->GetDoorOpenAngle(), 30.f));
    TestTrue(TEXT("The player can take over the relay leaf"), Restored->TryLegacyUse(RelayFeet, false));
    TestTrue(TEXT("The player's ordinary open clears sound sight before the leaf can pass a body"),
        !Restored->IsRelayAjar() && Restored->IsLogicallyOpen() && !Restored->IsPassable());
    Advance(*Restored, 120);
    TestTrue(TEXT("An ordinary shut command immediately restores sound sight obstruction while the leaf closes"),
        Restored->IsPassable() && Restored->TryLegacyUse(RelayFeet, false) && !Restored->IsLogicallyOpen() && Restored->IsPassable());

    TestTrue(TEXT("The first of four blows marks the initial authored damage"), Door->StrikeForRelay(0, 4));
    TestEqual(TEXT("The standing leaf keeps its blows"), Door->CaptureStreamedRest().KeptRelayBlows, 1);
    TestEqual(TEXT("The first of four blows reaches M"), Door->GetRelayDamageStage(), 1);
    TestTrue(TEXT("Relay breaks an ordinary leaf"), Door->BreakForRelay(RelayFeet));
    TestTrue(TEXT("A broken leaf leaves sound sight before the body fits through the throw"),
        Door->IsLogicallyOpen() && !Door->IsPassable());
    Advance(*Door, 22);
    TestTrue(TEXT("Broken leaf bounces to a passable eighty degrees"), Door->IsBroken() && Door->IsPassable() &&
        FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), 80.f));
    TestEqual(TEXT("Broken leaf carries its final cassette"), Door->GetRelayDamageStage(), 4);
    TestFalse(TEXT("A broken leaf cannot be toggled"), Door->TryLegacyUse(RelayFeet, false));
    Restored->InitializeDoor(Edge, nullptr, Door->CaptureStreamedRest());
    TestTrue(TEXT("Streaming preserves the broken leaf"), Restored->IsBroken() &&
        FMath::IsNearlyEqual(Restored->GetDoorOpenAngle(), 80.f));

    Reception->InitializeDoor(Edge, nullptr, {});
    Reception->SetOpeningLock(false, true);
    TestFalse(TEXT("Authored gates are protected after unlocking"), Reception->RelayMayOpen());
    TestFalse(TEXT("The Relay cannot break the authored gate"), Reception->BreakForRelay(RelayFeet));
    Reception->CrackAfterKeyTurn(RelayFeet, true);
    TestTrue(TEXT("The ten-degree body unlock stays logically ajar and blocks body passage"),
        FMath::IsNearlyEqual(Reception->GetDoorOpenAngle(), 10.f) && !Reception->IsLogicallyOpen() && !Reception->IsPassable());

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDoorLeakTest, "FrontRooms.Doors.RelayLeakCard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayDoorLeakTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door leak world"), World)) return false;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform::Identity, Spawn);
    const FFrontRoomsDoorEdgeKey Edge{FIntPoint(-14, 5), true};
    Door->InitializeDoor(Edge, nullptr, {});
    const auto FindCard = [](const AFrontRoomsStreamedDoor& Actor)
    {
        for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(&Actor))
            if (Part->GetFName() == TEXT("DoorLeakCard")) return Part;
        return static_cast<UStaticMeshComponent*>(nullptr);
    };
    auto* Card = FindCard(*Door);
    if (!TestNotNull(TEXT("Door leak card renderer"), Card))
    {
        World->DestroyWorld(false);
        return false;
    }
    const auto Emission = [](const UStaticMeshComponent& Part)
    {
        const auto* Material = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(0));
        FLinearColor Color(-1.f, -1.f, -1.f);
        if (Material) Material->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsDoorLeakMaterial::ColorParameter), Color);
        return Color;
    };
    const auto Expect = [&](const TCHAR* Gate, FLinearColor Actual, float Red)
    {
        return TestTrue(Gate, Actual.Equals(FLinearColor(Red, Red * .93f, Red * .80f), .002f));
    };

    TestFalse(TEXT("Intact door has no leak renderer"), Card->IsVisible());
    const auto* Collision = Door->FindComponentByClass<UBoxComponent>();
    Door->StrikeForRelay(0, 5, .50f);
    TestEqual(TEXT("The first of five impacts is the invisible E stage"), Door->GetRelayDamageStage(), 0);
    Door->AdvanceMotion(.024f);
    TestTrue(TEXT("The E blow jolts the real leaf by 4 mm and 0.6 degrees at 24 milliseconds"), Collision &&
        FMath::IsNearlyEqual(Collision->GetRelativeRotation().Yaw, .6, .002) &&
        FMath::IsNearlyEqual(Collision->GetRelativeLocation().Y, .4 + 50. * FMath::Sin(FMath::DegreesToRadians(.6)), .002));
    Door->AdvanceMotion(.096f);
    TestTrue(TEXT("The leaf returns to its rest at 120 milliseconds"), Collision &&
        FMath::IsNearlyZero(Collision->GetRelativeLocation().Y, .002));
    Door->StrikeForRelay(0, 4, .50f);
    TestTrue(TEXT("M displays the original leak mesh"), Card->IsVisible() && Card->GetStaticMesh() &&
        Card->GetStaticMesh()->GetName().EndsWith(TEXT("_leak_M")));
    TestFalse(TEXT("The original leak insert casts no shadow"), Card->CastShadow);
    Expect(TEXT("M blow sends the correct warm HDR pulse"), Emission(*Card), 1.2f);
    Door->AdvanceMotion(.06f);
    Expect(TEXT("Pulse has half power at 60 milliseconds"), Emission(*Card), .6f);
    Door->AdvanceMotion(.06f);
    Expect(TEXT("M is dark at 120 milliseconds"), Emission(*Card), 0.f);

    Door->StrikeForRelay(1, 4, .50f);
    TestTrue(TEXT("D1 uses its separate original leak mesh"), Card->GetStaticMesh() &&
        Card->GetStaticMesh()->GetName().EndsWith(TEXT("_leak_D1")));
    Door->AdvanceMotion(.12f);
    Expect(TEXT("D1 keeps a fifteen percent crack"), Emission(*Card), .18f);
    auto* Breach = Door->FindComponentByClass<USpotLightComponent>();
    const float Peak = FrontRoomsDoorBreachLight::FullBreachCandela();
    const auto ExpectLight = [&](const TCHAR* Gate, float Share)
    {
        return TestTrue(Gate, Breach && Breach->IsVisible() == (Share > 0.f) &&
            FMath::IsNearlyEqual(Breach->Intensity, Peak * Share, .05f));
    };
    ExpectLight(TEXT("D1 shines at eighteen percent of its far lamp"), .09f);
    TestTrue(TEXT("The spotlight starts on the attacking side and aims through the break"), Breach &&
        Breach->GetComponentLocation().Y < 0.f && Breach->GetForwardVector().Y > 0.f);

    Door->StrikeForRelay(2, 4, 0.f);
    TestTrue(TEXT("D2 uses its separate original leak mesh"), Card->GetStaticMesh() &&
        Card->GetStaticMesh()->GetName().EndsWith(TEXT("_leak_D2")));
    Expect(TEXT("A dead fixture sends no light even on impact"), Emission(*Card), 0.f);
    ExpectLight(TEXT("A dark fixture never enables the breach light"), 0.f);
    Door->StrikeForRelay(2, 4, .50f);
    Expect(TEXT("A repeated blow resamples its source lamp"), Emission(*Card), 1.2f);
    Door->AdvanceMotion(.12f);
    Expect(TEXT("D2 keeps a forty percent crack"), Emission(*Card), .48f);
    ExpectLight(TEXT("D2 shines at thirty-five percent of its far lamp"), .175f);

    auto* Restored = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform::Identity, Spawn);
    Restored->InitializeDoor(Edge, nullptr, Door->CaptureStreamedRest());
    if (auto* RestoredCard = FindCard(*Restored))
        Expect(TEXT("Restored D2 uses the saved lamp level without replaying a pulse"), Emission(*RestoredCard), .48f);
    else AddError(TEXT("Restored door lost its leak renderer"));
    TestNull(TEXT("Reload does not replay the active breach spotlight"), Restored->FindComponentByClass<USpotLightComponent>());

    Door->StrikeForRelay(3, 4, .50f);
    TestFalse(TEXT("Torn cassette has no artificial leak card across the exposed opening"), Card->IsVisible());
    const auto FindDebrisStrip = [](const AFrontRoomsStreamedDoor& Actor)
    {
        for (const auto* Part : TInlineComponentArray<UStaticMeshComponent*>(&Actor))
            if (Part->GetName().StartsWith(TEXT("DoorDebris_deb_strip"))) return Part;
        return static_cast<const UStaticMeshComponent*>(nullptr);
    };
    const auto* Strip = FindDebrisStrip(*Door);
    TestNotNull(TEXT("The final hit releases the original torn strip before the leaf swings"), Strip);
    const FVector FirstStrip = Strip ? Strip->GetComponentLocation() : FVector::ZeroVector;
    Door->BreakForRelay(FVector(52.f, -100.f, 0.f));
    ExpectLight(TEXT("The real break starts from the standing-door breach light"), .175f);
    Door->AdvanceMotion(.05f);
    ExpectLight(TEXT("The break reaches the far lamp peak at fifty milliseconds"), .50f);
    Door->AdvanceMotion(.25f);
    Door->AdvanceMotion(.50f);
    ExpectLight(TEXT("The break falls to half of its peak during the one-second fade"), .25f);
    Door->AdvanceMotion(.50f);
    ExpectLight(TEXT("The break light extinguishes at 1.3 seconds"), 0.f);
    TestTrue(TEXT("The original strip follows its recorded throw"), Strip &&
        FVector::DistSquared(Strip->GetComponentLocation(), FirstStrip) > 100.);
    Door->AdvanceMotion(.8f);
    Restored->InitializeDoor(Edge, nullptr, Door->CaptureStreamedRest());
    const auto* SettledStrip = FindDebrisStrip(*Restored);
    TestTrue(TEXT("An unloaded broken door restores the settled original strip without replay"), SettledStrip && Strip &&
        SettledStrip->GetComponentTransform().Equals(Strip->GetComponentTransform(), .003));
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsBackOfHouseDoorTest, "FrontRooms.Doors.BackOfHouse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsBackOfHouseDoorTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Back-of-house door world"), World)) return false;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform::Identity, Spawn);
    Door->InitializeDoor({FIntPoint(-14, 5), true}, nullptr, {}, EFrontRoomsDoorFinish::BackOfHouse);
    const auto Part = [Door](FName Name)
    {
        for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Door))
            if (Mesh->GetFName() == Name) return Mesh;
        return static_cast<UStaticMeshComponent*>(nullptr);
    };
    const auto Uses = [](const UStaticMeshComponent* Mesh, const TCHAR* Name)
    {
        return Mesh && Mesh->IsVisible() && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().Contains(Name);
    };
    const auto* Leaf = Part(TEXT("LeafMesh"));
    const auto* Frame = Part(TEXT("FrameMesh"));
    const auto* Louvre = Part(TEXT("LeafLouvre"));
    TestTrue(TEXT("BH-F selects the real painted-steel leaf"), Uses(Leaf, TEXT("Kit_DoorLeaf_SteelLouvre_DA")));
    TestTrue(TEXT("BH-F selects the original steel casing"), Uses(Frame, TEXT("Kit_DoorFrame_Steel_DA")));
    TestTrue(TEXT("The original louvre covers the cut-out in the living leaf"), Uses(Louvre, TEXT("Kit_DoorLouvre_F12")) &&
        Louvre->GetAttachParent() == Leaf && Louvre->GetRelativeLocation().Equals(FVector(40., 0., 53.34), .02));

    Door->StrikeForRelay(0, 4, .50f);
    const auto* Body = Part(TEXT("DamagedBody"));
    const auto* Cassette = Part(TEXT("DamageCassette"));
    const auto* LeakCard = Part(TEXT("DoorLeakCard"));
    TestTrue(TEXT("Damaged BH-F uses its own window-cut steel body"), Uses(Body, TEXT("Kit_DoorLeafBreak_SteelLouvre_DA")));
    TestTrue(TEXT("Damaged BH-F inherits the original Steel cassette"), Uses(Cassette, TEXT("Kit_DoorLeafBreak_Steel_DA")));
    TestTrue(TEXT("The louvre stays with the damaged leaf and its native hinge"), Louvre && Louvre->GetAttachParent() == Body);
    TestTrue(TEXT("Steel M starts with a sealed crack"), LeakCard && !LeakCard->IsVisible());
    Door->StrikeForRelay(1, 4, .50f);
    TestTrue(TEXT("Steel D1 shows the original shared leak card"), Uses(LeakCard, TEXT("Steel_DA_M")));
    Door->StrikeForRelay(3, 4, .50f);
    int32 DebrisCount = 0;
    for (const auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Door))
        if (Mesh->GetName().StartsWith(TEXT("DoorDebris_"))) ++DebrisCount;
    TestEqual(TEXT("BH-F releases the 16 original Steel pieces"), DebrisCount, 16);
    World->DestroyWorld(false);
    return true;
}

#endif
