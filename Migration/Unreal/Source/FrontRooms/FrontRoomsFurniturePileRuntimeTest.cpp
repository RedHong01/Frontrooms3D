#include "FrontRoomsFurniturePileRuntime.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsRoomFurnishing.hpp"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodySetup.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFurniturePileRuntimeTest, "FrontRooms.FurniturePile.AuthoredRuntimeAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFurniturePileRuntimeTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;

    FString Error;
    const auto Catalog = FrontRoomsFurniturePileRuntime::FCatalog::Load(Error);
    if (!TestTrue(TEXT("Load the authored furniture pile catalog"), Catalog.IsValid()))
    {
        AddError(Error);
        return false;
    }
    TestEqual(TEXT("All authored Unity pile kits resolve"), Catalog->Num(), 46);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Furniture pile fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Furniture pile parent actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    // Actual Unity 6000.6.3f1 BuildPile, source 0ae6d85e, unforced oracle row 76.
    RoomFurnishingPlan Furnishing;
    Furnishing.kind = RoomFillKind::Pile;
    Furnishing.seed = 20261001;
    Furnishing.ceiling = 2.9f;
    Furnishing.pile = RoomPileSite{3.f, 4.f, 2.64f};
    const FVector ChunkOffset(1130., -250., 900.);
    const FVector Site(1530., 50., 900.);
    TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    if (!TestTrue(TEXT("Mount selected source meshes"), FrontRoomsFurniturePileRuntime::Build(
        *Owner, *Root, *Catalog, Furnishing, ChunkOffset, Parts, Error)))
    {
        AddError(Error);
        return false;
    }
    if (!TestEqual(TEXT("Exact Unity placement count"), Parts.Num(), 24)) return false;

    const auto CheckPose = [&](int32 Index, const TCHAR* MeshName, const FVector& Position, const FQuat& Rotation)
    {
        const auto* Part = Parts[Index].Get();
        const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
        return TestTrue(FString::Printf(TEXT("Unity package and transform at ordered placement %d"), Index),
            Mesh && Mesh->GetName() == MeshName && Part->GetAttachParent() == Root && Part->IsRegistered() &&
            Part->GetRelativeLocation().Equals(Site + Position, .002) &&
            Part->GetRelativeRotation().Quaternion().Equals(Rotation, .00002));
    };
    if (!CheckPose(0, TEXT("Kit_Sofa3_Floral_Kit_Sofa3_LOD0"), FVector(88.08635, 57.88485, 0.),
            FQuat(0., 0., .011670136, .999931872)) ||
        !CheckPose(3, TEXT("Kit_Torchiere_Kit_Torchiere_LOD0"), FVector(177.43778, 133.09616, 11.98205),
            FQuat(-.305053294, -.111670077, .888128638, -.325114936)))
        return false;

    auto* Body = Parts[0]->GetStaticMesh()->GetBodySetup();
    TestTrue(TEXT("Floral sofa blocks with both original authored boxes"),
        Parts[0]->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics && Body && Body->AggGeom.BoxElems.Num() == 2);
    if (Body && Body->AggGeom.BoxElems.Num() == 2)
    {
        const auto& Back = Body->AggGeom.BoxElems[1];
        TestTrue(TEXT("Authored sofa back box is in imported asset coordinates"),
            Back.Center.Equals(FVector(-33., 0., 63.5), .02) && FVector(Back.X, Back.Y, Back.Z).Equals(FVector(24., 200., 37.), .02));
    }
    const auto* TorchiereBody = Parts[3]->GetStaticMesh()->GetBodySetup();
    TestTrue(TEXT("Unity walkthrough tagged lamp keeps its imported box disabled"),
        Parts[3]->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        TorchiereBody && TorchiereBody->AggGeom.BoxElems.Num() == 1);
    return true;
}

#endif
