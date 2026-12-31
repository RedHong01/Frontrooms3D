#include "FrontRoomsWallCorners.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsShellDetailTest.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallCornersTest, "FrontRooms.Structures.WallCorners",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallCornersTest::RunTest(const FString&)
{
    using namespace FrontRoomsWallCorners;
    constexpr int32 Lobby = 0, Office = 1, Station = 2, Elsewhere = INDEX_NONE;
    constexpr int32 South = 1, North = 2, West = 4, East = 8;
    // Papers and ceilings of the cells south-west, south-east, north-west and north-east of the point.
    struct FSetting
    {
        int32 Walls;
        int32 Papers[4] = {Lobby, Lobby, Lobby, Lobby};
        double Ceilings[4] = {290., 290., 290., 290.};
        int32 Excluded = INDEX_NONE;
    };
    const auto Posts = [](const FSetting& Setting)
    {
        const auto Quarter = [](GridCoord Cell) { return (Cell.x + 1) + (Cell.y + 1) * 2; };
        const auto Edge = [&](GridCoord A, GridCoord B)
        {
            const int32 Wall = A.y == B.y ? (A.y < 0 ? South : North) : (A.x < 0 ? West : East);
            return (Setting.Walls & Wall) ? EdgeKind::Wall : EdgeKind::Open;
        };
        const auto Paper = [&](GridCoord Cell) { return Setting.Papers[Quarter(Cell)]; };
        const auto Ceiling = [&](GridCoord Cell) { return Setting.Ceilings[Quarter(Cell)]; };
        const auto Special = [&](GridCoord Cell) { return Quarter(Cell) == Setting.Excluded; };
        return Close({0, 0}, {Edge, Paper, Ceiling, Special, Office});
    };
    const auto TestPiece = [&](const TCHAR* What, const FPieces& Pieces, int32 Index, FVector Centre, FVector Size, int32 Paper)
    {
        if (!TestTrue(What, Pieces.IsValidIndex(Index))) return;
        TestTrue(FString::Printf(TEXT("%s: place %s"), What, *Pieces[Index].Centre.ToString()), Pieces[Index].Centre.Equals(Centre, .001));
        TestTrue(FString::Printf(TEXT("%s: size %s"), What, *Pieces[Index].Size.ToString()), Pieces[Index].Size.Equals(Size, .001));
        TestEqual(FString::Printf(TEXT("%s: paper"), What), Pieces[Index].Paper, Paper);
    };

    for (const int32 Walls : {0, South | North, West | East, South | North | East, West | East | South, South | North | West | East})
        TestTrue(FString::Printf(TEXT("Nothing is missing where walls %d meet"), Walls), Posts({Walls}).IsEmpty());

    // An outside corner lacks the quarter that lies away from both walls.
    TestPiece(TEXT("Walls to the north and east"), Posts({North | East}), 0, {-4., -4., 145.}, {8., 8., 290.}, Lobby);
    TestPiece(TEXT("Walls to the south and west"), Posts({South | West}), 0, {4., 4., 145.}, {8., 8., 290.}, Lobby);
    TestPiece(TEXT("Walls to the south and east"), Posts({South | East}), 0, {4., -4., 145.}, {8., 8., 290.}, Lobby);
    TestPiece(TEXT("Walls to the north and west"), Posts({North | West}), 0, {-4., 4., 145.}, {8., 8., 290.}, Lobby);
    TestEqual(TEXT("An outside corner is one piece"), Posts({North | East}).Num(), 1);
    TestPiece(TEXT("A room's own paper stays inside"), Posts({North | East, {Lobby, Lobby, Lobby, Station}}), 0,
        {-4., -4., 145.}, {8., 8., 290.}, Lobby);
    TestPiece(TEXT("The higher wall sets the height"), Posts({North | East, {Lobby, Lobby, Lobby, Lobby}, {240., 240., 290., 240.}}), 0,
        {-4., -4., 145.}, {8., 8., 290.}, Lobby);
    // Unity's owner rule: the office first, else the wall that runs east.
    TestPiece(TEXT("The office owns the post from the north wall"), Posts({North | East, {Lobby, Lobby, Office, Lobby}}), 0,
        {-4., -4., 145.}, {8., 8., 290.}, Office);
    TestPiece(TEXT("The office owns the post from the east wall"), Posts({North | East, {Lobby, Office, Lobby, Lobby}}), 0,
        {-4., -4., 145.}, {8., 8., 290.}, Office);
    TestPiece(TEXT("The wall that runs east breaks a tie"), Posts({North | East, {Lobby, Station, Lobby, Lobby}}), 0,
        {-4., -4., 145.}, {8., 8., 290.}, Station);

    TestPiece(TEXT("End of a wall from the south"), Posts({South}), 0, {4., 0., 145.}, {8., 16., 290.}, Lobby);
    TestPiece(TEXT("End of a wall from the east"), Posts({East}), 0, {0., -4., 145.}, {16., 8., 290.}, Lobby);
    const FPieces Ends = Posts({West, {Lobby, Lobby, Station, Lobby}});
    TestEqual(TEXT("An end between two rooms is split"), Ends.Num(), 2);
    TestPiece(TEXT("South half of a split end"), Ends, 0, {-4., 4., 145.}, {8., 8., 290.}, Lobby);
    TestPiece(TEXT("North half of a split end"), Ends, 1, {4., 4., 145.}, {8., 8., 290.}, Station);
    // Unity's end cap: 12 mm of office paint across an end of its border, unless the border runs on without a wall.
    for (const FSetting& Setting : {FSetting{West, {Lobby, Lobby, Office, Lobby}}, FSetting{West, {Lobby, Office, Office, Office}}})
    {
        const FPieces Cap = Posts(Setting);
        TestEqual(TEXT("The end of an office border has a plate"), Cap.Num(), 3);
        TestPiece(TEXT("South half behind the plate"), Cap, 0, {-4., 3.4, 145.}, {8., 6.8, 290.}, Lobby);
        TestPiece(TEXT("North half behind the plate"), Cap, 1, {4., 3.4, 145.}, {8., 6.8, 290.}, Office);
        TestPiece(TEXT("The plate"), Cap, 2, {0., 7.4, 145.}, {16., 1.2, 290.}, Office);
    }
    TestEqual(TEXT("A portal stands at the end of a border that runs on"), Posts({West, {Lobby, Lobby, Office, Office}}).Num(), 2);
    TestEqual(TEXT("A wall that ends at an excluded room gets no plate"),
        Posts({West, {Lobby, Lobby, Office, Lobby}, {290., 290., 290., 290.}, 3}).Num(), 2);

    TestTrue(TEXT("No wall reaches into a room of another scene"),
        Posts({North | East, {Elsewhere, Lobby, Lobby, Lobby}}).IsEmpty() && Posts({South, {Lobby, Lobby, Elsewhere, Lobby}}).IsEmpty());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallCornersWorldTest, "FrontRooms.Structures.WallCornersInTheMaze",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallCornersWorldTest::RunTest(const FString&)
{
    // The plain boxes. FrontRooms.Structures.ShellDetail.Parts looks for the same holes with the worn edges.
    const FFrontRoomsScopedShellDetail Plain(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World for the walls"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Map"), Map)) return false;
    Map->Seed = 2554;
    Map->bUseAuthoredModules = true;
    Map->bFollowPlayer = false;
    Map->ChunkRadius = 1;
    if (!TestTrue(TEXT("The map builds"), Map->RefreshAtWorldLocation(FVector(1200., 1200., 162.)))) return false;

    TArray<FBox> Walls, Corners;
    TSet<const UMaterialInterface*> WallPapers, CornerPapers;
    TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Map);
    for (const UInstancedStaticMeshComponent* Part : Parts)
    {
        const bool bCorner = Part->ComponentHasTag(TEXT("FrontRooms.WallCorner"));
        if (bCorner)
        {
            TestTrue(TEXT("A corner blocks nothing"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
            TestTrue(TEXT("A corner stops light like its walls"), Part->CastShadow && Part->bVisibleInRayTracing);
            CornerPapers.Add(Part->GetMaterial(0));
        }
        else if (Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision || !Part->GetStaticMesh() ||
            Part->GetStaticMesh()->GetName() != TEXT("Cube")) continue;
        for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
        {
            FTransform Pose;
            Part->GetInstanceTransform(Index, Pose, true);
            const FBox Box = FBox::BuildAABB(Pose.GetLocation(), Pose.GetScale3D() * 50.);
            if (!bCorner && (Box.Min.Z > 100. || Box.Max.Z < 100.)) continue;
            (bCorner ? Corners : Walls).Add(Box);
            if (!bCorner) WallPapers.Add(Part->GetMaterial(0));
        }
    }
    TestTrue(TEXT("The maze has corners to close"), Corners.Num() > 50);
    TestTrue(TEXT("Corners wear the papers of the walls"), WallPapers.Includes(CornerPapers));

    // The quarters of a post are solid together or not at all. The chunk to the north or east closes the posts on the rim.
    int32 Whole = 0, Open = 0, Doubled = 0;
    const auto Covers = [](const TArray<FBox>& Boxes, const FVector& At)
    {
        return Boxes.ContainsByPredicate([&](const FBox& Box) { return Box.IsInside(At); });
    };
    for (int32 North = -7; North < 16; ++North)
        for (int32 East = -7; East < 16; ++East)
        {
            int32 Solid = 0;
            for (const double X : {-4., 4.})
                for (const double Y : {-4., 4.})
                {
                    const FVector At(North * 300. + X, East * 300. + Y, 100.);
                    const bool bWall = Covers(Walls, At), bCorner = Covers(Corners, At);
                    Solid += bWall || bCorner;
                    Doubled += bWall && bCorner;
                }
            Whole += Solid == 4;
            Open += Solid > 0 && Solid < 4;
        }
    AddInfo(FString::Printf(TEXT("%d corner pieces, %d whole posts"), Corners.Num(), Whole));
    TestTrue(TEXT("The maze has posts"), Whole > 100);
    TestEqual(TEXT("No post has a hole"), Open, 0);
    TestEqual(TEXT("No piece lies inside a wall"), Doubled, 0);
    return !HasAnyErrors();
}

#endif
