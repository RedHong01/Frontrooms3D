#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsVestibuleScene.h"
#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairDoorPlatesTest, "FrontRooms.Stair.DoorPlates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairDoorPlatesTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World for both real stair scenes"), World) || !GEngine) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Owner || !Cube) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FFrontRoomsWalkableStairScene Stair;
    FFrontRoomsVestibuleScene C22;
    ON_SCOPE_EXIT { C22.Destroy(*Owner); Stair.Destroy(*Owner); };
    if (!TestTrue(TEXT("Both native stair modes construct their real door actor"),
            Stair.Build(*Owner, *Root, *Cube, FTransform::Identity, 2.9f) &&
            C22.Build(*Owner, *Root, *Cube, FTransform(FVector(2000., 0., 0.))))) return false;

    FString Language = FrontRoomsPhoneText::Language();
    Language.ReplaceInline(TEXT("-"), TEXT("_"));
    const auto Check = [&](AFrontRoomsStreamedDoor* Door, bool bWalkable)
    {
        if (!TestNotNull(TEXT("The real north/far leaf"), Door)) return;
        const TInlineComponentArray<UStaticMeshComponent*> Components(Door);
        const auto Plates = Components.FilterByPredicate([](const UStaticMeshComponent* Mesh)
            { return Mesh->ComponentHasTag(TEXT("FrontRoomsAuthoredStairDoorPlate")); });
        if (!TestEqual(TEXT("Both fixed physical signs mounted, one per side"), Plates.Num(), 2)) return;
        auto* LeafCollision = Door->FindComponentByClass<UBoxComponent>();
        if (!TestNotNull(TEXT("The existing gameplay collision stays on the same moving hinge"), LeafCollision)) return;
        const FVector Closed = Plates[0]->GetComponentLocation();
        for (auto* Plate : Plates)
        {
            const bool bReentry = Plate->ComponentHasTag(TEXT("FarDoor"));
            const FVector Local = Plate->GetRelativeLocation();
            const double FaceCm = bReentry ? 2.6 : bWalkable ? -2.6 : -2.5;
            const FVector Expected(bWalkable ? 49. : 50., FaceCm, 152.4);
            const FVector ExpectedNormal(0., bReentry ? 1. : -1., 0.);
            const UStaticMesh* Mesh = Plate->GetStaticMesh();
            const auto* Mat = Plate->GetMaterial(0);
            const FString Suffix = FString::Printf(TEXT("MI_StairDoorPlate_%s_%s"),
                bReentry ? TEXT("FarDoor") : TEXT("NotAnExit"), *Language);
            TestTrue(TEXT("Source-exact local centre and opposing face normals follow the collision hinge"),
                Local.Equals(Expected, .002) && Plate->GetAttachParent() == LeafCollision->GetAttachParent() &&
                Plate->GetRelativeRotation().Vector().Equals(ExpectedNormal, .0001));
            const FVector Dimensions(0.16, bReentry ? 27.94 : 30.48, bReentry ? 12.70 : 7.62);
            TestTrue(TEXT("Plate width, height and thickness retain the authored physical dimensions"),
                Mesh && Mesh->GetBoundingBox().GetSize().Equals(Dimensions, .002));
            TestTrue(TEXT("Plate never blocks pawns, navigation, or shadow, with separated stair/maze light channels"),
                Plate->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Plate->CanEverAffectNavigation() &&
                !Plate->CastShadow && Plate->LightingChannels.bChannel0 == !bReentry && Plate->LightingChannels.bChannel1);
            TestTrue(TEXT("The actual applied-language native material, rather than a blank mesh"),
                Mat && Mat->GetName() == Suffix);
        }
        if (bWalkable) Stair.OpenFarDoor();
        else
        {
            Door->SetOpeningLock(false, true);
            Door->CrackAfterKeyTurn(Door->GetActorTransform().TransformPosition({45., 90., 152.4}), false);
        }
        for (int32 Step = 0; Step < 12; ++Step) Door->AdvanceMotion(1.f / 60.f);
        TestTrue(TEXT("Real swing moves the marked leaf and both plates"), Door->GetDoorOpenAngle() > .25f &&
            FVector::Dist(Closed, Plates[0]->GetComponentLocation()) > .25);
        TestTrue(TEXT("Leaf collision remains active after its plates are installed"),
            LeafCollision->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
    };

    Check(Stair.GetFarDoor(), true);
    Check(C22.NorthDoor(), false);
    return !HasAnyErrors();
}
#endif
