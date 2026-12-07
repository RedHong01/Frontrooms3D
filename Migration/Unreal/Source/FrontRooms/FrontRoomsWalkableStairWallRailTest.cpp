#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWalkableStairWallRailTest, "FrontRooms.Stair.WallRails",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWalkableStairWallRailTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Stair wall rail test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AActor* Owner = World->SpawnActor<AActor>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Owner || !Cube) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FFrontRoomsWalkableStairScene Stair;
    if (!TestTrue(TEXT("The stair gameplay shell and original rail kits build"),
        Stair.Build(*Owner, *Root, *Cube, FTransform::Identity, 2.9f))) return false;

    const TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    const auto Rails = Meshes.FilterByPredicate([](const UStaticMeshComponent* Mesh)
        { return Mesh->ComponentHasTag(TEXT("FrontRooms.Stair.WallRail")); });
    if (!TestEqual(TEXT("One original wall rail for each flight"), Rails.Num(), 2))
    {
        Stair.Destroy(*Owner);
        return false;
    }

    const auto Upper = Rails.FindByPredicate([](const UStaticMeshComponent* Rail)
        { return FMath::IsNearlyZero(Rail->GetRelativeLocation().Z); });
    const auto Lower = Rails.FindByPredicate([](const UStaticMeshComponent* Rail)
        { return FMath::IsNearlyEqual(Rail->GetRelativeLocation().Z, -175.); });
    TestTrue(TEXT("Both original flight anchors are present"), Upper && Lower);
    if (Upper && Lower)
    {
        TestTrue(TEXT("The wall anchors mount 133cm to each side with the original opposite flight directions"),
            (*Upper)->GetRelativeLocation().Equals(FVector(174., 77., 0.), .01) &&
            (*Lower)->GetRelativeLocation().Equals(FVector(426., -77., -175.), .01) &&
            (*Upper)->GetForwardVector().Equals(FVector::ForwardVector, .001) &&
            (*Lower)->GetForwardVector().Equals(-FVector::ForwardVector, .001) &&
            FMath::IsNearlyEqual((*Upper)->GetComponentTransform().TransformPosition(FVector(0., 56., 0.)).Y, 133., .01) &&
            FMath::IsNearlyEqual((*Lower)->GetComponentTransform().TransformPosition(FVector(0., 56., 0.)).Y, -133., .01));
    }

    for (const auto* Rail : Rails)
    {
        TestTrue(TEXT("The authored rail mesh is on the stair lighting channel and does not add collision or navigation"),
            Rail->GetStaticMesh() &&
            Rail->GetStaticMesh()->GetName() == TEXT("Kit_StairRail_Wall_Kit_StairRail_Wall_LOD0") &&
            Rail->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Rail->CanEverAffectNavigation() &&
            !Rail->LightingChannels.bChannel0 && Rail->LightingChannels.bChannel1);
        for (const FName Finish : {FName(TEXT("M_Stair_RailWorn")), FName(TEXT("M_Stair_RailEnamel"))})
        {
            bool bFound = false;
            for (int32 Slot = 0; Slot < Rail->GetNumMaterials(); ++Slot)
                if (const UMaterialInterface* Material = Rail->GetMaterial(Slot); Material && Material->GetFName() == Finish)
                    bFound = true;
            TestTrue(FString::Printf(TEXT("The rail keeps its authored %s finish"), *Finish.ToString()), bFound);
        }
    }

    const TInlineComponentArray<UBoxComponent*> Boxes(Owner);
    TestEqual(TEXT("The original walkable collision boxes are unchanged"),
        Boxes.Num(), static_cast<int32>(frontrooms::migration::WalkableStairGeometry::Colliders(2.9f).size()));
    const FVector Previous = Rails[0]->GetComponentLocation();
    const FVector Rebase = Stair.Rebase();
    TestTrue(TEXT("The rail follows the same shell and its 3.50m rebase"),
        Rebase.Equals(FVector(0., 0., 350.), .01) &&
        (Rails[0]->GetComponentLocation() - Previous).Equals(Rebase, .01));

    Stair.Destroy(*Owner);
    const TInlineComponentArray<UStaticMeshComponent*> Remaining(Owner);
    TestFalse(TEXT("Unload removes both visual rails"), Remaining.ContainsByPredicate([](const UStaticMeshComponent* Mesh)
        { return Mesh->ComponentHasTag(TEXT("FrontRooms.Stair.WallRail")); }));
    return !HasAnyErrors();
}
#endif
