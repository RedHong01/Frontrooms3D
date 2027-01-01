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
    // Unity's plan first, which takes every piece for its box.
    const auto Plan = Catalog->Plan(2.64f, 2.9f, 20261001);
    const auto Centimetres = [](PileVector P) { return FVector(P.z, P.x, P.y) * 100.; };
    const auto Turn = [](PileRotation Q) { return FQuat(Q.z, Q.x, Q.y, Q.w).GetNormalized(); };
    if (!TestEqual(TEXT("Unity's own number of pieces"), int32(Plan.placements.size()), 24)) return false;
    TestTrue(TEXT("Unity leans the lamp where its plan says"),
        Centimetres(Plan.placements[3].localPosition).Equals(FVector(177.43778, 133.09616, 11.98205), .002) &&
        Turn(Plan.placements[3].rotation).Equals(FQuat(-.305053294, -.111670077, .888128638, -.325114936), .00002));
    // What stands on the floor by itself stays; the lamp comes to rest on what it leans on.
    const auto Rest = Catalog->Settled(2.64f, 2.9f, 20261001);
    if (!CheckPose(0, TEXT("Kit_Sofa3_Floral_Kit_Sofa3_LOD0"), FVector(88.08635, 57.88485, 0.),
            FQuat(0., 0., .011670136, .999931872)) ||
        !CheckPose(3, TEXT("Kit_Torchiere_Kit_Torchiere_LOD0"), Centimetres(Rest.placements[3].localPosition), Turn(Rest.placements[3].rotation)))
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

/**
 * No piece of any pile hangs in the air: each stands on the floor or touches one that does, and it lies the same way every time. Nor does it
 * stick deep in another one, save the copies of one thing in a row, which Unity lays into each other, and a few that find no way out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFurniturePileRestTest, "FrontRooms.FurniturePile.NothingHangs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFurniturePileRestTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    FString Error;
    const auto Catalog = FrontRoomsFurniturePileRuntime::FCatalog::Load(Error);
    if (!TestTrue(TEXT("The catalog and the shapes belong together"), Catalog.IsValid()))
    {
        AddError(Error);
        return false;
    }
    constexpr float Rooms[][2] = {{2.64f, 2.9f}, {2.2f, 2.9f}, {1.7f, 2.7f}, {2.64f, 4.2f}, {3.2f, 5.2f}, {1.4f, 2.9f}};
    int32 Pieces = 0, Moved = 0, Stuck = 0, StuckBefore = 0;
    const auto Deep = [&](const FurniturePilePlan& Plan, float Radius)
    {
        // Raised by more than things sink into what they lie on, hardly a point of a piece may still be behind the surface of another.
        pile_settle::Ground Ground(Radius);
        int32 Count = 0, Single = 0;
        for (const auto& Piece : Plan.placements)
        {
            const auto Points = pile_settle::Posed(Catalog->GetShapes()[Piece.kit], Piece.localPosition, Piece.rotation);
            const int Group = Piece.copyGroup >= 0 ? Piece.copyGroup : -1 - Single++;
            float Lowest = MAX_flt;
            for (const auto& Point : Points) Lowest = FMath::Min(Lowest, Point.at.y);
            auto Raised = Points;
            if (Lowest > .02f) for (auto& Point : Raised) Point.at.y += .016f;
            Count += Ground.RunsIn(Raised, Group, 60);
            Ground.Add(Points, Group);
        }
        return Count;
    };
    for (int32 Index = 0; Index < 90; ++Index)
    {
        const auto [Radius, Ceiling] = Rooms[Index % UE_ARRAY_COUNT(Rooms)];
        const int32 Seed = 977 + Index * 104729;
        std::vector<PileSettled> Report;
        const auto Plan = Catalog->Plan(Radius, Ceiling, Seed), Rest = Catalog->Settled(Radius, Ceiling, Seed, &Report);
        if (!TestTrue(TEXT("Coming to rest takes nothing away"), Rest.placements.size() == Plan.placements.size() && Report.size() == Plan.placements.size())) return false;
        for (size_t Piece = 0; Piece < Report.size(); ++Piece, ++Pieces)
        {
            const auto& Was = Plan.placements[Piece];
            const auto& Is = Rest.placements[Piece];
            const FString Name = FString::Printf(TEXT("%s, pile %d, piece %d"), *Catalog->GetMeshes()[int32(Is.kit)].GetAssetName(), Index, int32(Piece));
            TestTrue(Name + TEXT(" touches the floor or what lies below it"), Report[Piece].joined);
            TestTrue(Name + TEXT(" is the piece of the plan"), Is.kit == Was.kit && Is.blocks == Was.blocks && Is.rest == Was.rest);
            float Top = Rest.heightLimit, Far = 0.f, Low = MAX_flt, High = 0.f;
            for (const auto& Point : pile_settle::Posed(Catalog->GetShapes()[Was.kit], Was.localPosition, Was.rotation)) Top = FMath::Max(Top, Point.at.y);
            for (const auto& Point : pile_settle::Posed(Catalog->GetShapes()[Is.kit], Is.localPosition, Is.rotation))
            {
                Far = FMath::Max(Far, std::hypot(Point.at.x, Point.at.z));
                Low = FMath::Min(Low, Point.at.y);
                High = FMath::Max(High, Point.at.y);
            }
            TestTrue(Name + TEXT(" lies inside the pile's circle, no higher than meant"), Far <= Radius + .01f && High <= Top + .01f);
            TestTrue(Name + TEXT(" does not reach into the floor"), Low >= -.005f);
            Moved += Report[Piece].fell > .02f || Report[Piece].turned > .5f;
        }
        StuckBefore += Deep(Plan, Radius);
        Stuck += Deep(Rest, Radius);
        if (Index % 15 == 0)
        {
            const auto Again = Catalog->Settled(Radius, Ceiling, Seed);
            for (size_t Piece = 0; Piece < Report.size(); ++Piece)
                TestTrue(TEXT("The same pile lies the same way"), (Again.placements[Piece].localPosition - Rest.placements[Piece].localPosition).Length() == 0.f);
        }
    }
    TestTrue(FString::Printf(TEXT("Hardly a piece sticks in another: %d of %d, %d as planned"), Stuck, Pieces, StuckBefore), Stuck * 100 <= Pieces);
    AddInfo(FString::Printf(TEXT("%d pieces in 90 piles, %d had to come down or lean over, %d stick in another one (%d before)"), Pieces, Moved, Stuck, StuckBefore));
    return !HasAnyErrors();
}

#endif
