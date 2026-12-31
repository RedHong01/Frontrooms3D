#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsStairDoorHardware.h"
#include "FrontRoomsStairExitPlateVisual.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsVestibuleScene.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshResources.h"

namespace
{
    using Geometry = frontrooms::migration::WalkableStairGeometry;
    using frontrooms::migration::StairBox;
    using frontrooms::migration::StairColliderKind;
    using frontrooms::migration::StairPoint;

    FVector Cm(StairPoint P) { return FVector(P.z, P.x, P.y) * 100.; }

    /** Only for boxes that stand level. */
    FBox Space(const StairBox& Box) { return FBox::BuildAABB(Cm(Box.center), Cm(Box.size) * .5); }

    template <typename T>
    TArray<T*> Tagged(const AActor& Owner, const TCHAR* Tag)
    {
        TInlineComponentArray<T*> All(&Owner);
        TArray<T*> Found;
        for (T* Part : All)
            if (Part->ComponentHasTag(Tag)) Found.Add(Part);
        return Found;
    }

    /** Turns a leaf through its whole swing towards Side: the closer's arms stay joined, clear of the leaf and on the fixed shoe. */
    void CheckCloser(FAutomationTestBase& Test, const AActor& Door, USceneComponent& Leaf, double Side, bool bAsMounted = false)
    {
        const auto Closer = Tagged<UStaticMeshComponent>(Door, TEXT("FrontRooms.Stair.Closer"));
        const auto Part = [&](const TCHAR* Kit) -> const UStaticMeshComponent*
        {
            const auto Match = Closer.FindByPredicate([&](const auto* Piece) { return Piece->GetStaticMesh()->GetName().StartsWith(Kit); });
            return Match ? *Match : nullptr;
        };
        const auto *Arm = Part(TEXT("Kit_DoorCloser_Arm")), *Forearm = Part(TEXT("Kit_DoorCloser_Forearm")), *Shoe = Part(TEXT("Kit_DoorCloser_Shoe"));
        if (!Test.TestTrue(TEXT("The door has one closer"), Closer.Num() == 4 && Arm && Forearm && Shoe)) return;

        const FRotator Shut = Leaf.GetRelativeRotation();
        const FVector Fixed = Shoe->GetComponentLocation();
        FVector Elbow;
        const auto CheckArms = [&](const TCHAR* When, double Degrees)
        {
            Elbow = Arm->GetComponentTransform().TransformPosition(FVector(0., 24., 0.));
            const FVector Hand = Forearm->GetComponentTransform().TransformPosition(FVector(0., 26., 0.));
            Test.TestTrue(FString::Printf(TEXT("The closer's arms hold together %s %.0f degrees"), When, Degrees),
                Shoe->GetComponentLocation().Equals(Fixed, .01) && FVector::DistXY(Elbow, Forearm->GetComponentLocation()) < .1 &&
                FVector::DistXY(Hand, Fixed) < .1);
        };
        if (bAsMounted)
        {
            CheckArms(TEXT("as mounted at"), Shut.Yaw);
            return;
        }
        for (const double Degrees : {0., 8., 30., 60., 95.})
        {
            Leaf.SetRelativeRotation(Shut + FRotator(0., Degrees * Side, 0.));
            CheckArms(TEXT("at"), Degrees);
            // At the stop the original's arms lie across the leaf's top edge.
            Test.TestTrue(FString::Printf(TEXT("The closer's elbow is clear of the leaf at %.0f degrees"), Degrees),
                Degrees > 90. || Leaf.GetComponentTransform().InverseTransformPosition(Elbow).Y * Side > 2.5);
        }
        Leaf.SetRelativeRotation(Shut);
    }

    /**
     * Lumen gives a run-time mesh surface cards on the static draw path only, and they miss a sheet without depth.
     * Without cards a part is black in bounced light and reflections.
     */
    void CheckSurfaceCards(FAutomationTestBase& Test, const AActor& Owner)
    {
        const TInlineComponentArray<UDynamicMeshComponent*> Parts(&Owner);
        for (const UDynamicMeshComponent* Part : Parts)
            if (Part->bVisibleInRayTracing)
                Test.TestTrue(FString::Printf(TEXT("Lumen sees %s"), Part->ComponentTags.IsEmpty() ? TEXT("an untagged part") : *Part->ComponentTags[0].ToString()),
                    Part->GetMeshDrawPath() == EDynamicMeshDrawPath::StaticDraw && Part->GetLocalBounds().BoxExtent.GetMin() > .1);
    }

    /** The highest surface of a mesh straight under a point. */
    double SurfaceUnder(const UStaticMeshComponent& Part, const FVector& Above)
    {
        const auto& Detail = Part.GetStaticMesh()->GetRenderData()->LODResources[0];
        const auto Corners = Detail.IndexBuffer.GetArrayView();
        const FTransform& Pose = Part.GetComponentTransform();
        double Best = -MAX_dbl;
        for (int32 First = 0; First + 2 < Corners.Num(); First += 3)
        {
            FVector P[3];
            for (int32 Corner = 0; Corner < 3; ++Corner)
                P[Corner] = Pose.TransformPosition(FVector(Detail.VertexBuffers.PositionVertexBuffer.VertexPosition(Corners[First + Corner])));
            const FVector2D A(P[1] - P[0]), B(P[2] - P[0]), To(Above - P[0]);
            const double Area = A ^ B;
            if (FMath::Abs(Area) < .001) continue;
            const double U = (To ^ B) / Area, V = (A ^ To) / Area;
            if (U < 0. || V < 0. || U + V > 1.) continue;
            const double Height = P[0].Z + U * (P[1].Z - P[0].Z) + V * (P[2].Z - P[0].Z);
            if (Height < Above.Z) Best = FMath::Max(Best, Height);
        }
        return Best;
    }

    struct FStage
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        AActor* Owner = nullptr;
        USceneComponent* Root = nullptr;
        UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

        FStage()
        {
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Owner = World->SpawnActor<AActor>();
            Root = NewObject<USceneComponent>(Owner);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();
        }
        ~FStage()
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairShellTest, "FrontRooms.Stair.ShellFinish",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairShellTest::RunTest(const FString& Parameters)
{
    FStage Stage;
    AActor& Owner = *Stage.Owner;
    FFrontRoomsWalkableStairScene Stair;
    if (!TestTrue(TEXT("The stair builds"), Stage.Cube && Stair.Build(Owner, *Stage.Root, *Stage.Cube, FTransform::Identity, 2.9f)))
        return false;
    ON_SCOPE_EXIT { Stair.Destroy(Owner); };
    const auto Shapes = Geometry::Colliders(2.9f);

    TInlineComponentArray<UPrimitiveComponent*> Everything(&Owner);
    for (const UPrimitiveComponent* Part : Everything)
        if (!Part->IsA<UBoxComponent>())
            TestTrue(TEXT("Only the planned boxes block the player"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

    const auto CheckFloors = [&](const TCHAR* What)
    {
        TInlineComponentArray<UPrimitiveComponent*> Parts(&Owner);
        for (const UPrimitiveComponent* Part : Parts)
            if (!Part->IsA<UBoxComponent>() && Part->LightingChannels.bChannel1)
            {
                const FBox Drawn = Part->Bounds.GetBox();
                TestTrue(What, Drawn.Min.X > -.1 || FMath::Abs(Drawn.Max.Z) > .01);
            }
    };
    CheckFloors(TEXT("No floor of the stair lies in the plane of the maze's floor"));

    TArray<FBox> Walls;
    for (const StairBox& Shape : Shapes)
        if ((Shape.kind == StairColliderKind::Wall || Shape.kind == StairColliderKind::DoorJamb) && Shape.center.z >= Geometry::Inset)
            Walls.Add(Space(Shape));
    const auto Blocks = Tagged<UDynamicMeshComponent>(Owner, TEXT("FrontRooms.Stair.BlockWall"));
    TestEqual(TEXT("Every wall of the shaft has its own block face"), Blocks.Num(), Walls.Num());
    for (UDynamicMeshComponent* Block : Blocks)
    {
        const FBox Drawn = Block->Bounds.GetBox();
        TestTrue(TEXT("The blocks fill exactly the box that collides"), Walls.ContainsByPredicate([&](const FBox& Wall)
            { return Wall.Min.Equals(Drawn.Min, .1) && Wall.Max.Equals(Drawn.Max, .1); }));
        TestTrue(TEXT("The blocks are in the stair's light and in the bounce light"),
            !Block->LightingChannels.bChannel0 && Block->LightingChannels.bChannel1 && Block->bVisibleInRayTracing &&
            Block->GetMeshDrawPath() == EDynamicMeshDrawPath::StaticDraw);
        TestTrue(TEXT("The blocks have their imported paint"), Block->GetMaterial(0) &&
            Block->GetMaterial(0)->GetName().Contains(TEXT("Stair_BlockWalk")));
        Block->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            const auto* Metres = Mesh.Attributes()->PrimaryUV();
            double Worst = 0., Level = 0.;
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                FVector P[3];
                FVector2f T[3];
                Mesh.GetTriVertices(Triangle, P[0], P[1], P[2]);
                Metres->GetTriElements(Triangle, T[0], T[1], T[2]);
                const double Area = ((P[1] - P[0]) ^ (P[2] - P[0])).Size() * 1e-4;
                Worst = FMath::Max(Worst, FMath::Abs(FMath::Abs((T[1] - T[0]) ^ (T[2] - T[0])) - Area));
                if (FMath::Abs(Mesh.GetTriNormal(Triangle).Z) < .5)
                    for (int32 Corner = 0; Corner < 3; ++Corner)
                        Level = FMath::Max(Level, FMath::Abs(T[Corner].Y - 1. + P[Corner].Z * .01));
            }
            TestEqual(TEXT("One metre of wall is one metre of pattern"), Worst, 0., .001);
            TestEqual(TEXT("The courses are level all the way round"), Level, 0., .001);
        });
    }

    CheckSurfaceCards(*this, Owner);
    for (const StairBox& Shape : Shapes)
    {
        if (Shape.kind != StairColliderKind::HoseStation && Shape.kind != StairColliderKind::Riser) continue;
        const FBox Blocked = Space(Shape);
        FBox Seen(ForceInit);
        for (const TCHAR* Tag : {TEXT("FrontRooms.Stair.HoseValve"), TEXT("FrontRooms.Stair.Riser")})
            for (const UPrimitiveComponent* Part : Tagged<UPrimitiveComponent>(Owner, Tag))
                if (Part->Bounds.GetBox().Intersect(Blocked)) Seen += Part->Bounds.GetBox().Overlap(Blocked);
        const FVector Share = Seen.IsValid ? Seen.GetSize() / Blocked.GetSize() : FVector::ZeroVector;
        TestTrue(FString::Printf(TEXT("What stops the player can be seen (%s of it)"), *Share.ToCompactString()),
            Share.X > .5 && Share.Y > .5 && Share.Z > .9);
    }

    const auto Steps = Tagged<UStaticMeshComponent>(Owner, TEXT("FrontRooms.Stair.Flight"));
    TestEqual(TEXT("Both flights are the steel stair"), Steps.Num(), 2);
    for (const auto& Flight : Geometry::Flights)
    {
        const auto Found = Steps.FindByPredicate([&](const auto* Part) { return Part->GetRelativeLocation().Equals(Cm(Flight.top), .01); });
        if (!TestNotNull(TEXT("The flight starts at its landing"), Found ? *Found : nullptr)) continue;
        for (int32 Tread = 1; Tread <= Geometry::Treads; ++Tread)
        {
            const StairBox Step = Geometry::VisualTread(Flight, Tread);
            const double Top = (Step.center.y + Step.size.y * .5f) * 100.;
            TestEqual(FString::Printf(TEXT("Tread %d lies where the stair is walked"), Tread),
                SurfaceUnder(**Found, FVector(Cm(Step.center).X, Cm(Step.center).Y, Top + 12.)), Top, .6);
        }
    }

    AFrontRoomsStreamedDoor* Door = Stair.GetFarDoor();
    USceneComponent* Leaf = Door ? Door->GetLeafHinge() : nullptr;
    if (TestNotNull(TEXT("The lower door has a leaf"), Leaf)) CheckCloser(*this, *Door, *Leaf, 1.);
    auto* Exit = Owner.GetWorld()->SpawnActor<AFrontRoomsStreamedDoor>(FVector(0., 2000., 0.), FRotator::ZeroRotator);
    FFrontRoomsExitEnvironment ExitArt;
    if (TestTrue(TEXT("The maze's EXIT is dressed"), Exit && Exit->UseExitAppearance(ExitArt)))
    {
        CheckCloser(*this, *Exit, *Exit->GetLeafHinge(), -1.);
        // The parts of a broken leaf stay empty on a door that cannot break, and the chain stays with the frame's maze side.
        const auto StaysInTheMaze = [](const USceneComponent* Part)
        {
            for (; Part; Part = Part->GetAttachParent())
                if (Part->ComponentTags.ContainsByPredicate([](FName Tag) { return Tag.ToString().StartsWith(TEXT("FrontRoomsExitChain")); }))
                    return true;
            return false;
        };
        TInlineComponentArray<UMeshComponent*> ExitParts(Exit);
        int32 Seen = 0;
        for (const UMeshComponent* Part : ExitParts)
        {
            const auto* Static = Cast<UStaticMeshComponent>(Part);
            if (!Part->IsVisible() || (Static && !Static->GetStaticMesh()) || StaysInTheMaze(Part)) continue;
            ++Seen;
            TestTrue(FString::Printf(TEXT("The stair lights %s (%s) when the leaf stands open"), *Part->GetName(),
                Static ? *Static->GetStaticMesh()->GetName() : TEXT("drawn")), Part->LightingChannels.bChannel1);
        }
        TestTrue(TEXT("The leaf, its frame and its hardware are looked at"), Seen >= 6);
        for (const UMeshComponent* Part : {Exit->FindComponentByTag<UMeshComponent>(TEXT("FrontRoomsExitCrossbar")),
            Exit->FindComponentByTag<UMeshComponent>(TEXT("FrontRooms.Stair.KickPlate")),
            Exit->FindComponentByTag<UMeshComponent>(FrontRoomsStairExitPlateVisual::LetterTag)})
            TestTrue(TEXT("The maze lights what it sees of the EXIT"), Part && Part->LightingChannels.bChannel0);
        // In the hinge's own space: X along the leaf, +Y the maze.
        const auto InHinge = [&](FName Tag)
        {
            const auto* Part = Exit->FindComponentByTag<UMeshComponent>(Tag);
            return Part && Part->GetAttachParent() == Exit->GetLeafHinge() ? Part->CalcBounds(Part->GetRelativeTransform()).GetBox() : FBox(ForceInit);
        };
        const auto Lies = [](const FBox& Box, const FVector& Min, const FVector& Max)
            { return Box.IsValid && Box.Min.Equals(Min, .02) && Box.Max.Equals(Max, .02); };
        TestTrue(TEXT("A ten inch kick plate is fixed to the foot of the maze's face"),
            Lies(InHinge(TEXT("FrontRooms.Stair.KickPlate")), {3.5, 2.5, 1.2}, {96.5, 2.66, 26.6}));
        TestTrue(TEXT("The stair's letter is a foot square, at eye height, short of the glass"),
            Lies(InHinge(FrontRoomsStairExitPlateVisual::LetterTag), {27.76, 2.6, 137.16}, {58.24, 2.76, 167.64}));
    }
    // A map that streams back in dresses a door that already stands open.
    AActor* Reloaded = Owner.GetWorld()->SpawnActor<AActor>();
    auto* Post = NewObject<USceneComponent>(Reloaded);
    Reloaded->SetRootComponent(Post);
    Post->RegisterComponent();
    auto* Open = NewObject<USceneComponent>(Reloaded);
    Open->SetupAttachment(Post);
    Open->SetRelativeRotation(FRotator(0., -95., 0.));
    Open->RegisterComponent();
    TArray<TWeakObjectPtr<USceneComponent>> Hung;
    FrontRoomsStairDoorHardware::MountCloser(*Reloaded, *Open, *Post, true, FrontRoomsStairDoorHardware::ExitShoeCm, Hung);
    CheckCloser(*this, *Reloaded, *Open, -1., true);

    const auto Solids = [&]
    {
        TInlineComponentArray<UBoxComponent*> Boxes(&Owner);
        TArray<FBox> Result;
        for (const UBoxComponent* Box : Boxes) Result.Add(Box->Bounds.GetBox());
        return Result;
    };
    const TArray<FBox> Before = Solids();
    UMaterialInterface* Paper = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Wallpaper.M_L0_Wallpaper"));
    if (!TestNotNull(TEXT("The next floor's paper"), Paper)) return false;
    for (const float Ceiling : {2.4f, 5.4f})
    {
        Stair.JoinNextFloor(Ceiling, Paper);
        TInlineComponentArray<UStaticMeshComponent*> Faces(&Owner);
        int32 Papered = 0;
        double Top = -MAX_dbl;
        for (const UStaticMeshComponent* Face : Faces)
        {
            if (Face->GetMaterial(0) != Paper) continue;
            ++Papered;
            Top = FMath::Max(Top, Face->Bounds.GetBox().Max.Z);
            TestTrue(TEXT("The corridor's lamps light the corridor's side"),
                Face->LightingChannels.bChannel0 && !Face->LightingChannels.bChannel1);
        }
        TestEqual(TEXT("The far door wall's two sides and its head take the next floor's paper"), Papered, 3);
        TestEqual(TEXT("They reach that floor's ceiling"), Top, (Geometry::FarY + Geometry::FarWallTopFor(Ceiling)) * 100., .1);
    }
    TestTrue(TEXT("Nothing that collides moves with the paper"), Solids() == Before);
    Stair.Rebase();
    CheckFloors(TEXT("No floor of the stair lies in the plane of the next floor"));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsVestibuleShellTest, "FrontRooms.Stair.VestibuleFinish",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsVestibuleShellTest::RunTest(const FString& Parameters)
{
    FStage Stage;
    AActor& Owner = *Stage.Owner;
    FFrontRoomsVestibuleScene Vestibule;
    if (!TestTrue(TEXT("The vestibule builds"), Stage.Cube && Vestibule.Build(Owner, *Stage.Root, *Stage.Cube, FTransform::Identity, 1)))
        return false;
    ON_SCOPE_EXIT { Vestibule.Destroy(Owner); };

    TInlineComponentArray<UPrimitiveComponent*> Everything(&Owner);
    int32 Solid = 0;
    for (const UPrimitiveComponent* Part : Everything)
    {
        if (Part->IsA<UBoxComponent>()) ++Solid;
        else TestTrue(TEXT("Only the shell's boxes block the player"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    }
    TestEqual(TEXT("Floor, ceiling, two walls, two door walls of three boxes and the sealed leaf"), Solid, 11);

    int32 Painted = 0;
    for (const UPrimitiveComponent* Part : Everything)
    {
        const auto* Strip = Cast<UStaticMeshComponent>(Part);
        const UMaterialInterface* Paint = Strip ? Strip->GetMaterial(0) : nullptr;
        if (!Paint || (Paint->GetName() != TEXT("M_Stair_Band") && Paint->GetName() != TEXT("M_Stair_CutIn"))) continue;
        ++Painted;
        const FBox Drawn = Strip->Bounds.GetBox();
        const bool bDoorWall = FMath::Min(FMath::Abs(Drawn.GetCenter().X - 17.), FMath::Abs(Drawn.GetCenter().X - 283.)) < 1.;
        TestTrue(TEXT("The band is thinner than a coat of paint may stand out"), Drawn.GetSize().GetMin() < .25);
        TestTrue(TEXT("The band stops at the doors"), !bDoorWall || FMath::Min(FMath::Abs(Drawn.Min.Y), FMath::Abs(Drawn.Max.Y)) > 54.);
    }
    TestEqual(TEXT("Two walls and four pieces beside the doors carry the band and its line"), Painted, 12);
    CheckSurfaceCards(*this, Owner);
    return !HasAnyErrors();
}

#endif
