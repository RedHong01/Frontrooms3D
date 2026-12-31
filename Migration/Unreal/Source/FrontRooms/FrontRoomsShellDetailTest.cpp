#include "FrontRoomsShellDetailTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsDoorUse.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsVariation.h"
#include "FrontRoomsWallEdgeMesh.h"
#include "FrontRoomsWallEdges.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/DefinePrivateMemberPtr.h"
#include "Misc/ScopeExit.h"

UE_DEFINE_PRIVATE_MEMBER_PTR((TMap<FIntPoint, int32>), MetChunks, AFrontRoomsProceduralWorld, ChunkGenerationTiers);
UE_DEFINE_PRIVATE_MEMBER_PTR(int32(frontrooms::migration::GridCoord, int32, FrontRoomsWallEdges::FUse, int32) const, EdgeLevel,
    FrontRoomsWallEdges::FBuilder, LevelFor);

namespace
{
    /** A few rooms of the maze, up for as long as this lives. */
    struct FMaze
    {
        explicit FMaze(bool bDetail, int32 Seed = 2554, FVector At = FVector(1200., 1200., 162.))
            : Detail(bDetail), World(UWorld::CreateWorld(EWorldType::Game, false))
        {
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
            Map->Seed = Seed;
            Map->bUseAuthoredModules = true;
            Map->bFollowPlayer = false;
            Map->ChunkRadius = 1;
            bBuilt = Map->RefreshAtWorldLocation(At);
        }
        ~FMaze()
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        FFrontRoomsScopedShellDetail Detail;
        UWorld* World;
        AFrontRoomsProceduralWorld* Map;
        bool bBuilt;
    };

    /** Every box and mesh of the map that something can run into, one line each. */
    TArray<FString> Colliders(const AFrontRoomsProceduralWorld& Map)
    {
        TArray<FString> Lines;
        TInlineComponentArray<UPrimitiveComponent*> Parts(&Map);
        for (const UPrimitiveComponent* Part : Parts)
        {
            if (Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision) continue;
            const FString Answers = FString::Printf(TEXT("%d %s"), int32(Part->GetCollisionEnabled()), *Part->GetCollisionProfileName().ToString());
            if (const auto* Many = Cast<UInstancedStaticMeshComponent>(Part))
                for (int32 Index = 0; Index < Many->GetInstanceCount(); ++Index)
                {
                    FTransform Pose;
                    Many->GetInstanceTransform(Index, Pose, true);
                    Lines.Add(FString::Printf(TEXT("%s %s %s"), *GetNameSafe(Many->GetStaticMesh()), *Pose.ToHumanReadableString(), *Answers));
                }
            else Lines.Add(FString::Printf(TEXT("%s %s %s"), *Part->GetClass()->GetName(), *Part->Bounds.GetBox().ToString(), *Answers));
        }
        Lines.Sort();
        return Lines;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsShellDetailCollisionTest, "FrontRooms.Structures.ShellDetail.Collision",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsShellDetailCollisionTest::RunTest(const FString&)
{
    TArray<FString> Plain, Detailed;
    for (const bool bDetail : {false, true})
    {
        const FMaze Maze(bDetail);
        if (!TestTrue(TEXT("The map builds"), Maze.bBuilt)) return false;
        (bDetail ? Detailed : Plain) = Colliders(*Maze.Map);
    }
    TestTrue(TEXT("The maze has walls to run into"), Plain.Num() > 1000);
    TestEqual(TEXT("As many things collide with the detail as without"), Detailed.Num(), Plain.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < FMath::Min(Plain.Num(), Detailed.Num()); ++Index)
        if (Plain[Index] != Detailed[Index] && ++Different <= 5) AddError(FString::Printf(TEXT("plain %s, detailed %s"), *Plain[Index], *Detailed[Index]));
    TestEqual(TEXT("The detail moves nothing that collides"), Different, 0);
    AddInfo(FString::Printf(TEXT("%d things collide"), Plain.Num()));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsShellDetailMapTest, "FrontRooms.Structures.ShellDetail.LeavesMapAlone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsShellDetailMapTest::RunTest(const FString&)
{
    // Whoever asks first for an edge of a chunk that is not there yet settles how hard that chunk will be, and with that its rooms.
    struct FSite { int32 Seed; FVector At; };
    for (const FSite& Site : {FSite{2554, FVector(1200., 1200., 162.)}, FSite{516574485, FVector(60150., 79350., 162.)}})
    {
        TMap<FIntPoint, int32> Met[2];
        for (const bool bDetail : {false, true})
        {
            const FMaze Maze(bDetail, Site.Seed, Site.At);
            if (!TestTrue(TEXT("The map builds"), Maze.bBuilt)) return false;
            Met[bDetail] = Maze.Map->*MetChunks;
        }
        AddInfo(FString::Printf(TEXT("seed %d: %d chunks met without the detail, %d with it"), Site.Seed, Met[0].Num(), Met[1].Num()));
        TestTrue(TEXT("The map asks about rooms beyond the nine chunks it builds"), Met[0].Num() > 9);
        TestTrue(TEXT("The detail settles nothing about rooms that are not there yet"), Met[1].OrderIndependentCompareEqual(Met[0]));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsShellDetailPartsTest, "FrontRooms.Structures.ShellDetail.Parts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsShellDetailPartsTest::RunTest(const FString&)
{
    const FMaze Maze(true);
    if (!TestTrue(TEXT("The map builds"), Maze.bBuilt)) return false;
    TMap<FName, int32> Pieces;
    TSet<FString> Shapes;
    TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Maze.Map);
    const FName Tags[] = {TEXT("FrontRooms.WallEdge"), TEXT("FrontRooms.OfficeWallBase"), TEXT("FrontRooms.CeilingTiles"), TEXT("FrontRooms.CarpetTuck")};
    TArray<FBox> Solid;
    for (const UInstancedStaticMeshComponent* Part : Parts)
    {
        if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("Cube") && Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
            for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
            {
                FTransform Pose;
                Part->GetInstanceTransform(Index, Pose, true);
                Solid.Add(FBox::BuildAABB(Pose.GetLocation(), Pose.GetScale3D() * 50.));
            }
        for (const FName Tag : Tags)
        {
            if (!Part->ComponentHasTag(Tag)) continue;
            Pieces.FindOrAdd(Tag) += Part->GetInstanceCount();
            Shapes.Add(GetNameSafe(Part->GetStaticMesh()));
            TestTrue(FString::Printf(TEXT("%s blocks nothing"), *Tag.ToString()), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
            for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
                TestTrue(FString::Printf(TEXT("%s has its own material in slot %d"), *Tag.ToString(), Slot),
                    Part->GetMaterial(Slot) && Part->GetMaterial(Slot)->GetBaseMaterial()->GetPathName().StartsWith(TEXT("/Game/FrontRooms/")));
        }
    }
    for (const FName Tag : Tags) TestTrue(FString::Printf(TEXT("The maze has %s"), *Tag.ToString()), Pieces.FindRef(Tag) > 50);
    TestTrue(TEXT("Neighbours differ: many meshes are in use"), Shapes.Num() > 24);

    // The quarters of a post are solid together or not at all, as with the plain boxes: a corner fills one, an end two.
    TArray<FVector> Quarters;
    for (const UInstancedStaticMeshComponent* Part : Parts)
    {
        const FString Shape = GetNameSafe(Part->GetStaticMesh());
        const bool bEnd = Shape.Contains(TEXT("_End_"));
        if (!Part->ComponentHasTag(TEXT("FrontRooms.WallEdge")) || !(bEnd || Shape.Contains(TEXT("_Corner_")))) continue;
        for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
        {
            FTransform Pose;
            Part->GetInstanceTransform(Index, Pose, true);
            const FVector In = Pose.GetLocation() - Pose.GetUnitAxis(EAxis::X) * 4. + FVector(0., 0., 100.), Side = Pose.GetUnitAxis(EAxis::Y) * 4.;
            Quarters.Add(In - Side);
            if (bEnd) Quarters.Add(In + Side);
        }
    }
    TInlineComponentArray<UInstancedStaticMeshComponent*> Boxes(Maze.Map);
    for (const UInstancedStaticMeshComponent* Part : Boxes)      // an end between two finishes keeps its boxes
        if (Part->ComponentHasTag(TEXT("FrontRooms.WallCorner")))
            for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
            {
                FTransform Pose;
                Part->GetInstanceTransform(Index, Pose, true);
                Solid.Add(FBox::BuildAABB(Pose.GetLocation(), Pose.GetScale3D() * 50.));
            }
    int32 Whole = 0, Open = 0;
    for (int32 North = -7; North < 16; ++North)
        for (int32 East = -7; East < 16; ++East)
        {
            int32 Filled = 0;
            for (const double X : {-4., 4.})
                for (const double Y : {-4., 4.})
                {
                    const FVector At(North * 300. + X, East * 300. + Y, 100.);
                    Filled += Solid.ContainsByPredicate([&](const FBox& Box) { return Box.IsInside(At); }) ||
                        Quarters.ContainsByPredicate([&](const FVector& Quarter) { return Quarter.Equals(At, 1.); });
                }
            Whole += Filled == 4;
            Open += Filled > 0 && Filled < 4;
        }
    TestTrue(TEXT("The maze has posts"), Whole > 100);
    TestEqual(TEXT("No post has a hole"), Open, 0);

    // An edge stands where a wall ends: just inside it there is something solid, half a wall further back, and outside there is air.
    int32 Checked = 0, Astray = 0;
    const auto IsSolid = [&](const FVector& At) { return Solid.ContainsByPredicate([&](const FBox& Box) { return Box.IsInside(At); }); };
    for (const UInstancedStaticMeshComponent* Part : Parts)
    {
        if (!Part->ComponentHasTag(TEXT("FrontRooms.WallEdge")) || !GetNameSafe(Part->GetStaticMesh()).Contains(TEXT("_End_"))) continue;
        for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
        {
            FTransform Pose;
            Part->GetInstanceTransform(Index, Pose, true);
            // A wall between two finishes is two sheets that meet in the middle, so both halves are looked at.
            const FVector Middle = Pose.GetLocation() + FVector(0., 0., 100.), Out = Pose.GetUnitAxis(EAxis::X), Half = Pose.GetUnitAxis(EAxis::Y) * 4.;
            ++Checked;
            const bool bInside = IsSolid(Middle - Out * 12. + Half) && IsSolid(Middle - Out * 12. - Half);
            const bool bOutside = IsSolid(Middle + Out * 2. + Half) || IsSolid(Middle + Out * 2. - Half);
            if (bInside && !bOutside) continue;
            ++Astray;
            AddInfo(FString::Printf(TEXT("%s at %s towards %s: %s"), *GetNameSafe(Part->GetStaticMesh()), *Middle.ToCompactString(), *Out.ToCompactString(),
                bInside ? TEXT("something stands in front of it") : TEXT("no wall behind it")));
        }
    }
    TestTrue(TEXT("The maze has walls that end in the open"), Checked > 20);

    // The place decides how worn an edge is: mostly medium, and never as good as new right beside a door or an opening.
    int32 Levels[3] = {}, Posts[3] = {}, Spared = 0;
    TArray<FVector2D> Passages, Light;
    for (TActorIterator<AFrontRoomsStreamedDoor> It(Maze.World); It; ++It) Passages.Emplace(It->GetActorTransform().TransformPosition(FVector(50., 0., 0.)));
    for (const UInstancedStaticMeshComponent* Part : Parts)
    {
        if (!Part->ComponentHasTag(TEXT("FrontRooms.WallEdge"))) continue;
        const FString Shape = GetNameSafe(Part->GetStaticMesh());
        const int32 Level = Shape[Shape.Len() - 2] - TEXT('0');
        if (!TestTrue(TEXT("The name of an edge tells how worn it is"), Level >= 0 && Level < 3)) return false;
        Levels[Level] += Part->GetInstanceCount();
        if (Shape.Contains(TEXT("_End_")) || Shape.Contains(TEXT("_Corner_"))) Posts[Level] += Part->GetInstanceCount();
        for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
        {
            FTransform Pose;
            Part->GetInstanceTransform(Index, Pose, true);
            if (Shape.Contains(TEXT("_Arch_"))) Passages.Emplace(Pose.GetLocation());
            else if (Level == 0 && Shape.Contains(TEXT("_End_"))) Light.Emplace(Pose.GetLocation());
            TestFalse(TEXT("An opening is never as good as new"), Level == 0 && (Shape.Contains(TEXT("_Arch_")) || Shape.Contains(TEXT("_Lintel_"))));
        }
    }
    // From an end to an opening in another wall it is three metres at least, but for the wall's own thickness.
    for (const FVector2D& At : Light)
        Spared += Passages.ContainsByPredicate([&](const FVector2D& Passage) { return FVector2D::DistSquared(At, Passage) < 280. * 280.; });
    const int32 All = Levels[0] + Levels[1] + Levels[2];
    AddInfo(FString::Printf(TEXT("%d light, %d medium, %d heavy edges, of which corners and ends %d, %d, %d, in %d parts"), Levels[0], Levels[1], Levels[2],
        Posts[0], Posts[1], Posts[2],
        Parts.FilterByPredicate([](const auto* Part) { return Part->ComponentHasTag(TEXT("FrontRooms.WallEdge")); }).Num()));
    TestTrue(TEXT("Most edges are medium"), Levels[1] * 2 > All && Levels[0] > 0 && Levels[2] > Levels[0]);
    TestTrue(TEXT("Corners and ends come in all three"), FMath::Min3(Posts[0], Posts[1], Posts[2]) * 20 > Posts[0] + Posts[1] + Posts[2]);
    TestTrue(TEXT("Some ends are light"), Light.Num() > 0);
    TestEqual(TEXT("No light end stands beside a door or an opening"), Spared, 0);
    TestEqual(TEXT("Every end closes a wall"), Astray, 0);
    AddInfo(FString::Printf(TEXT("%d edges, %d lengths of skirting, %d ceiling cells, %d carpet edges, %d different meshes"),
        Pieces.FindRef(Tags[0]), Pieces.FindRef(Tags[1]), Pieces.FindRef(Tags[2]), Pieces.FindRef(Tags[3]), Shapes.Num()));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorUseTest, "FrontRooms.Structures.ShellDetail.Doors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorUseTest::RunTest(const FString&)
{
    const auto UseOf = [](const UPrimitiveComponent& Part)
    {
        const TArray<float>& Data = Part.GetCustomPrimitiveData().Data;
        return Data.IsValidIndex(FrontRoomsDoorUse::DataSlot) ? Data[FrontRoomsDoorUse::DataSlot] : 0.f;
    };
    const auto DoorsOf = [&](const FMaze& Maze)
    {
        TMap<FString, float> Doors;
        for (TActorIterator<AFrontRoomsStreamedDoor> It(Maze.World); It; ++It)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
            const float Use = UseOf(*Parts[0]);
            Doors.Add(It->GetActorLocation().ToCompactString() + It->GetActorRotation().ToCompactString(), FMath::Abs(Use));
            // One number for the whole door, below 0 only on what is drawn mirrored.
            for (const UStaticMeshComponent* Part : Parts)
                TestTrue(TEXT("Every part of a door has the door's number"), FMath::Abs(UseOf(*Part)) == FMath::Abs(Use) &&
                    (Use == 0.f || (UseOf(*Part) < 0.f) == (Part->GetComponentTransform().GetDeterminant() < 0.)));
        }
        return Doors;
    };
    TMap<FString, float> First, Again, Plain;
    { const FMaze Maze(true); First = DoorsOf(Maze); }
    { const FMaze Maze(false); Plain = DoorsOf(Maze); }
    const FMaze Maze(true);
    Again = DoorsOf(Maze);
    TestTrue(TEXT("The maze has doors"), First.Num() > 5);
    TestTrue(TEXT("A door looks the same on every visit"), First.OrderIndependentCompareEqual(Again));
    TSet<float> Numbers;
    for (const auto& [Place, Use] : First)
    {
        TestTrue(TEXT("Every door of the map has been used"), Use > 0.f && Use <= 1.f);
        Numbers.Add(Use);
        TestTrue(TEXT("Without the detail a door is new, and stands where it stood"), Plain.FindRef(Place) == 0.f && Plain.Contains(Place));
    }
    TestTrue(TEXT("Neighbours differ"), Numbers.Num() > First.Num() * 9 / 10);

    // A struck door keeps its marks: its new parts have the same number, and what is drawn from the other side has it turned.
    int32 Struck = 0;
    for (TActorIterator<AFrontRoomsStreamedDoor> It(Maze.World); It && Struck < 3; ++It)
        Struck += It->BreakForRelay(It->GetActorLocation() + It->GetActorRotation().RotateVector(FVector(50., Struck & 1 ? 120. : -120., 0.)));
    TestTrue(TEXT("Doors can be struck"), Struck > 0);
    TestTrue(TEXT("A struck door is still the same door"), DoorsOf(Maze).OrderIndependentCompareEqual(First));
    AddInfo(FString::Printf(TEXT("%d doors, %d numbers, %d struck"), First.Num(), Numbers.Num(), Struck));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsVariationTest, "FrontRooms.Structures.ShellDetail.Variation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsVariationTest::RunTest(const FString&)
{
    using namespace FrontRoomsVariation;
    int32 Picks[4] = {}, Repeats = 0;
    double Sum = 0.;
    float Low = 1.f, High = -1.f;
    constexpr int32 Side = 64;
    for (int32 Y = 0; Y < Side; ++Y)
        for (int32 X = 0; X < Side; ++X)
        {
            const FIntPoint Cell(X - 30, Y - 30);
            const int32 Here = Pick(20656951, Cell, EKind::WallEdge, 0, 4);
            ++Picks[Here];
            Repeats += Here == Pick(20656951, Cell + FIntPoint(1, 0), EKind::WallEdge, 0, 4);
            TestEqual(TEXT("A place looks the same on every visit"), Pick(20656951, Cell, EKind::WallEdge, 0, 4), Here);
            const float Off = Slip(20656951, Cell, EKind::WallBase, 3);
            Sum += Off;
            Low = FMath::Min(Low, Off);
            High = FMath::Max(High, Off);
        }
    for (const int32 Count : Picks) TestTrue(FString::Printf(TEXT("Each of four shapes comes up about as often (%d)"), Count), FMath::Abs(Count - Side * Side / 4) < 160);
    TestTrue(TEXT("Neighbours are alike no more often than chance"), FMath::Abs(Repeats - Side * Side / 4) < 160);
    TestTrue(TEXT("Slips lie round zero, within one"), FMath::Abs(Sum / (Side * Side)) < .03 && Low >= -1.f && Low < -.8f && High <= 1.f && High > .8f);
    // How much a place is used, and that the answer comes from the walls right round it.
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;
    TMap<TPair<FIntPoint, FIntPoint>, EdgeKind> Walls;      // by the lower cell and the higher
    int32 Beyond = 0;
    const auto EdgeOf = [&](GridCoord A, GridCoord B)
    {
        const auto IsNear = [](GridCoord Cell) { return Cell.x >= 6 && Cell.x <= 7 && Cell.y >= 2 && Cell.y <= 3; };
        Beyond += !IsNear(A) && !IsNear(B);
        if (A.x > B.x || A.y > B.y) Swap(A, B);
        const EdgeKind* Kind = Walls.Find(TPair<FIntPoint, FIntPoint>(FIntPoint(A.x, A.y), FIntPoint(B.x, B.y)));
        return Kind ? *Kind : EdgeKind::Open;
    };
    const auto Use = [&] { return FrontRoomsWallEdges::UseOf({7, 3}, EdgeOf); };
    using FBetween = TPair<FIntPoint, FIntPoint>;
    const FBetween Own(FIntPoint(6, 2), FIntPoint(7, 2)), Beside(FIntPoint(5, 2), FIntPoint(6, 2)), Opposite(FIntPoint(7, 3), FIntPoint(8, 3));
    Walls.Add(Own, EdgeKind::Wall);
    const auto Open = Use();
    Walls.Add(Opposite, EdgeKind::Door);
    const auto Near = Use();
    Walls.Add(Own, EdgeKind::Arch);
    const auto Arch = Use();
    Walls.Add(Own, EdgeKind::Door);
    const auto Door = Use();
    for (const FIntPoint Cell : {FIntPoint(6, 1), FIntPoint(7, 1)}) Walls.Add(FBetween(Cell, Cell + FIntPoint(0, 1)), EdgeKind::Wall);
    Walls.Add(Beside, EdgeKind::Wall);
    const auto Narrow = Use();
    TestTrue(TEXT("A door wears a wall most, an opening less, a way close by a little"),
        Door.Score > Arch.Score && Arch.Score > Near.Score && Near.Score > Open.Score && Narrow.Score > Door.Score);
    TestTrue(TEXT("Only its own door or opening makes a place a passage"), Door.bPassage && Arch.bPassage && !Near.bPassage && !Open.bPassage);
    TestEqual(TEXT("It asks for no wall beyond those four cells"), Beyond, 0);

    // The owner chose how much of a floor is light, medium and heavy. Counted on the maps the game plays, whose rooms end at doorways.
    using namespace frontrooms::migration;
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!TestTrue(TEXT("The room catalogue opens"), FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))) return false;
    Catalog.Generation.doorRooms = true;
    int32 Shares[3] = {};
    for (const int32 Seed : {2554, 20656951})
    {
        MapGenerator Generator(Catalog.Settings(Seed), Catalog.Modules);
        TMap<FIntPoint, ChunkSnapshot> Chunks;
        const auto EdgeAt = [&](GridCoord A, GridCoord B)
        {
            if (A.x > B.x || A.y > B.y) Swap(A, B);
            const GridCoord Owner = MapGenerator::ChunkOf(A), Corner = MapGenerator::Cell(Owner, 0, 0);
            const ChunkSnapshot* Chunk = Chunks.Find(FIntPoint(Owner.x, Owner.y));
            if (!Chunk) Chunk = &Chunks.Add(FIntPoint(Owner.x, Owner.y), Generator.Generate(Owner));
            const int32 Index = LocalIndex(A.x - Corner.x, A.y - Corner.y);
            return A.x == B.x ? Chunk->north[Index] : Chunk->east[Index];
        };
        const FrontRoomsWallEdges::FBuilder Edges(Seed, EdgeAt);
        for (int32 Y = 0; Y < 48; ++Y)
            for (int32 X = 0; X < 48; ++X)
            {
                const GridCoord Here{X, Y}, West{X - 1, Y}, South{X, Y - 1}, Across{X - 1, Y - 1};
                const bool bNorthArm = EdgeAt(West, Here) != EdgeKind::Open, bSouthArm = EdgeAt(Across, South) != EdgeKind::Open;
                const bool bEastArm = EdgeAt(South, Here) != EdgeKind::Open, bWestArm = EdgeAt(Across, West) != EdgeKind::Open;
                // A corner or the end of a wall. Where a wall runs on or others join it, there is no edge.
                if ((bNorthArm && bSouthArm) || (bEastArm && bWestArm) || !(bNorthArm || bSouthArm || bEastArm || bWestArm)) continue;
                ++Shares[(Edges.*EdgeLevel)(Here, 0, FrontRoomsWallEdges::UseOf(Here, EdgeAt), Generator.ZoneOf(Here).theme == ZoneTheme::Level0 ? 0 : 1)];
            }
    }
    const double Hundredth = (Shares[0] + Shares[1] + Shares[2]) * .01;
    AddInfo(FString::Printf(TEXT("In a hundred corners and ends %.1f are light, %.1f medium, %.1f heavy"), Shares[0] / Hundredth, Shares[1] / Hundredth, Shares[2] / Hundredth));
    TestTrue(TEXT("Light, medium and heavy are shared out as chosen, about 14, 57 and 29 in a hundred"), FMath::Abs(Shares[0] / Hundredth - 14.) < 5. &&
        FMath::Abs(Shares[1] / Hundredth - 57.) < 7. && FMath::Abs(Shares[2] / Hundredth - 29.) < 7.);

    TestTrue(TEXT("Another floor looks different"), Hash(1, {3, 4}, EKind::WallEdge, 0) != Hash(2, {3, 4}, EKind::WallEdge, 0));
    TestTrue(TEXT("Two kinds in one cell do not follow each other"), Hash(1, {3, 4}, EKind::WallEdge, 0) != Hash(1, {3, 4}, EKind::WallBase, 0));
    return !HasAnyErrors();
}

#endif
