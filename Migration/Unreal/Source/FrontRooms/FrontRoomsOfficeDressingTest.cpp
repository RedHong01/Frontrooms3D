#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsOfficeDressingRuntime.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeDressingStreamTest, "FrontRooms.Office.StreamedDressing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeDressingStreamTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!TestTrue(FString::Printf(TEXT("Load the authored room catalog: %s"), *Error),
        FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))) return false;

    constexpr int32 Seed = 2554;
    MapGenerator Generator(Catalog.Settings(Seed), Catalog.Modules);
    TOptional<GridCoord> Office;
    for (int32 Y = -5; Y <= 5 && !Office; ++Y)
    for (int32 X = -5; X <= 5 && !Office; ++X)
    {
        const auto Chunk = Generator.Generate({X, Y}, 0, 1);
        for (size_t Index = 0; Index < Chunk.rooms.size(); ++Index)
        {
            const auto Plan = PlanRoomFurnishing(Generator, Chunk, Index);
            if (Plan.kind == RoomFillKind::Office && Plan.floor.maxX - Plan.floor.minX >= 8.8f &&
                Plan.floor.maxZ - Plan.floor.minZ >= 8.8f)
            {
                Office = GridCoord{X, Y};
                break;
            }
        }
    }
    if (!TestTrue(TEXT("Pinned Unity seed contains a furnishable Office"), Office.IsSet())) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Office automation world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Office streaming map"), Map))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    Map->Seed = Seed;
    Map->ChunkRadius = 0;
    Map->bUseAuthoredModules = true;
    Map->bFollowPlayer = false;

    const auto Capture = [Map](bool& bSolidDesk)
    {
        TInlineComponentArray<UStaticMeshComponent*> Props(Map);
        TArray<FString> Layout;
        bSolidDesk = false;
        for (const UStaticMeshComponent* Part : Props)
        {
            if (!Part->ComponentHasTag(TEXT("FrontRooms.OfficeFurniture")) || !Part->GetStaticMesh()) continue;
            const FString MeshName = Part->GetStaticMesh()->GetName();
            bSolidDesk |= MeshName.StartsWith(TEXT("Kit_OfficeDesk")) && Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
            Layout.Add(MeshName + Part->GetRelativeTransform().ToString());
        }
        Layout.Sort();
        return Layout;
    };

    constexpr double ChunkCm = MapConstants::ChunkSizeMeters * 100.0;
    const FVector Start((Office->y + .5) * ChunkCm, (Office->x + .5) * ChunkCm, 87.5);
    TestTrue(TEXT("Real world streams the Office chunk"), Map->RefreshAtWorldLocation(Start));
    bool bSolidDesk = false;
    const auto Initial = Capture(bSolidDesk);
    TestTrue(TEXT("The normal loader places source furniture, including a solid real desk"), Initial.Num() > 4 && bSolidDesk);

    TArray<TWeakObjectPtr<UStaticMeshComponent>> Previous;
    TInlineComponentArray<UStaticMeshComponent*> Components(Map);
    for (UStaticMeshComponent* Part : Components)
        if (Part->ComponentHasTag(TEXT("FrontRooms.OfficeFurniture"))) Previous.Add(Part);

    TestTrue(TEXT("Departing the Office chunk streams a different chunk"),
        Map->RefreshAtWorldLocation(Start + FVector(ChunkCm * 5.0, ChunkCm * 4.0, 0.0)));
    TestTrue(TEXT("Leaving releases every former office component"), !Previous.ContainsByPredicate(
        [](const TWeakObjectPtr<UStaticMeshComponent>& Component) { return Component.IsValid() && Component->IsRegistered(); }));
    TestTrue(TEXT("Returning streams the original Office again"), Map->RefreshAtWorldLocation(Start));
    const auto Reloaded = Capture(bSolidDesk);
    TestTrue(TEXT("Same seed restores the real assets and exact poses"), Reloaded == Initial && bSolidDesk);

    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalSetupTest, "FrontRooms.Office.TerminalSetupA",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalSetupTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Setup A fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Setup A fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(80., -125., 30.));

    RoomFurnishingPlan Room;
    Room.eligible = true;
    Room.kind = RoomFillKind::Office;
    Room.floor = {.08f, .08f, 11.92f, 11.92f};
    Room.ceiling = 2.9f;
    Room.seed = 2032190952;
    const OfficeTerminalRoom Host{0, {0, 0}, {6.f, 0.f, 6.f}, 2554};
    const FVector ChunkOffset(1500., -2000., 0.);
    TArray<TObjectPtr<UStaticMeshComponent>> Furnished;
    const auto Setup = AddFrontRoomsOfficeDressing(*Owner, *Root, ChunkOffset, Room, Furnished, &Host);
    if (!TestNotNull(TEXT("A selected Office workstation yields the real CRT mesh"), Setup.Monitor)) return false;
    TestTrue(TEXT("Only imported Office CRT geometry supplies the terminal face"),
        Setup.Monitor->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_CRTMonitor_")) && Setup.Monitor->DoesSocketExist(TEXT("screen")));
    TestTrue(TEXT("The CRT is standing on the 14 cm case at an 88 cm base"),
        FMath::IsNearlyEqual(Setup.Monitor->GetRelativeLocation().Z, 88., .01) &&
        FMath::IsNearlyEqual(Setup.Monitor->GetSocketLocation(TEXT("screen")).Z - Root->GetComponentLocation().Z, 112.8, .1));
    TestTrue(TEXT("Setup A keeps the CRT upright"), FMath::Abs(Setup.Monitor->GetRelativeRotation().Pitch) < .01 &&
        FMath::Abs(Setup.Monitor->GetRelativeRotation().Roll) < .01);

    const FVector CrtLocation = Setup.Monitor->GetRelativeLocation();
    TestTrue(TEXT("The actual authored PC case sits directly beneath the CRT"),
        Furnished.ContainsByPredicate([&](const auto& Item)
        {
            const auto& Part = *Item;
            const UStaticMesh* Mesh = Part.GetStaticMesh();       // a part may stand there before its mesh is set
            const FVector At = Part.GetRelativeLocation();
            return Mesh && Mesh->GetName().StartsWith(TEXT("Kit_PCDesktop_")) &&
                FVector::DistSquared2D(At, CrtLocation) < .01 && FMath::IsNearlyEqual(At.Z, 74., .01);
        }));
    TestTrue(TEXT("P5 stand-box size and height match the authored clearance"),
        Setup.HalfExtents.Equals(FVector(45., 40., 90.), .01) &&
        FMath::IsNearlyEqual(Setup.StandBox.GetLocation().Z, 120., .01));
    TArray<FOverlapResult> Hits;
    TestFalse(TEXT("The stand box has no actual blocking furniture or chair collider"),
        World->OverlapMultiByChannel(Hits, Setup.StandBox.GetLocation(), Setup.StandBox.GetRotation(), ECC_Pawn,
            FCollisionShape::MakeBox(Setup.HalfExtents - FVector(.1))));

    TArray<TObjectPtr<UStaticMeshComponent>> Ordinary;
    const auto Normal = AddFrontRoomsOfficeDressing(*Owner, *Root, ChunkOffset + FVector(20000., 0., 0.), Room, Ordinary);
    TestNull(TEXT("An ordinary Office retains ambient CRTs without offering a terminal"), Normal.Monitor);
    TestTrue(TEXT("The ordinary Office still mounts the source desk graph"), Ordinary.Num() > 8);
    return true;
}
#endif
