#include "FrontRoomsRenovation.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStreamedDoor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace frontrooms::migration;

    const FName WallTag(TEXT("FrontRooms.Renovation.Wall"));
    const FName PaperTag(TEXT("FrontRooms.Renovation.Paper"));
    const FName TrimTag(TEXT("FrontRooms.Renovation.Trim"));
    const FName LooseTag(TEXT("FrontRooms.Renovation.Loose"));
    const FName ToolTag(TEXT("FrontRooms.Renovation.Tool"));
    const FName CollisionTag(TEXT("FrontRooms.Renovation.Collision"));

    struct FDressing
    {
        TArray<UDynamicMeshComponent*> Meshes;
        TArray<UStaticMeshComponent*> Tools;
        TArray<UInstancedStaticMeshComponent*> Collision;

        explicit FDressing(const AActor& Map)
        {
            TInlineComponentArray<UPrimitiveComponent*> Parts(&Map);
            for (UPrimitiveComponent* Part : Parts)
            {
                if (Part->ComponentHasTag(ToolTag)) Tools.Add(CastChecked<UStaticMeshComponent>(Part));
                else if (Part->ComponentHasTag(CollisionTag)) Collision.Add(CastChecked<UInstancedStaticMeshComponent>(Part));
                else if (Part->ComponentHasTag(WallTag) || Part->ComponentHasTag(PaperTag) || Part->ComponentHasTag(TrimTag) || Part->ComponentHasTag(LooseTag))
                    Meshes.Add(CastChecked<UDynamicMeshComponent>(Part));
            }
        }

        TArray<FVector> Points() const
        {
            TArray<FVector> Result;
            for (UDynamicMeshComponent* Part : Meshes)
            {
                const FTransform& Pose = Part->GetComponentTransform();
                Part->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    for (const FVector3d P : Mesh.VerticesItr()) Result.Add(Pose.TransformPosition(P));
                });
            }
            for (const UStaticMeshComponent* Tool : Tools)
            {
                const FBox Box = Tool->Bounds.GetBox();
                for (int32 I = 0; I < 27; ++I)
                    Result.Add(Box.Min + Box.GetSize() * FVector(I % 3, I / 3 % 3, I / 9) * .5);
            }
            return Result;
        }

        uint32 Signature() const
        {
            TArray<uint32> Parts;
            for (UDynamicMeshComponent* Part : Meshes)
            {
                uint32 Hash = GetTypeHash(Part->GetRelativeLocation());
                Part->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    for (const FVector3d P : Mesh.VerticesItr()) Hash = HashCombineFast(Hash, GetTypeHash(P));
                });
                Parts.Add(Hash);
            }
            for (const UStaticMeshComponent* Tool : Tools)
                Parts.Add(HashCombineFast(GetTypeHash(Tool->GetStaticMesh()->GetName()), GetTypeHash(Tool->GetRelativeLocation())));
            Parts.Sort();
            return FCrc::MemCrc32(Parts.GetData(), Parts.Num() * sizeof(uint32));
        }
    };

    /** The upright skins of the dressed walls, in the map's own space. */
    class FSkins
    {
    public:
        explicit FSkins(const FDressing& Dressing, const FTransform& Map)
        {
            for (UDynamicMeshComponent* Part : Dressing.Meshes)
            {
                if (!Part->ComponentHasTag(WallTag)) continue;
                const FTransform Pose = Part->GetComponentTransform().GetRelativeTransform(Map);
                Part->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    for (const int32 T : Mesh.TriangleIndicesItr())
                    {
                        FVector3d A, B, C;
                        Mesh.GetTriVertices(T, A, B, C);
                        Triangles.Add({Pose.TransformPosition(A), Pose.TransformPosition(B), Pose.TransformPosition(C),
                            Part->GetMaterial(Mesh.Attributes()->GetMaterialID()->GetValue(T))});
                    }
                });
            }
        }

        /** What covers a wall there, looking along Facing's opposite. Null where the plain paper shows. */
        const UMaterialInterface* At(const FVector& Point, const FVector& Facing) const
        {
            for (const FTriangle& T : Triangles)
            {
                const FVector Normal = FVector::CrossProduct(T.B - T.A, T.C - T.A).GetSafeNormal();
                if (FMath::Abs(Normal | Facing) < .99 || FMath::Abs((Point - T.A) | Facing) > .1) continue;
                const FVector P = Point - Facing * ((Point - T.A) | Facing);
                const double U = FVector::CrossProduct(T.B - T.A, P - T.A) | Normal, V = FVector::CrossProduct(T.C - T.B, P - T.B) | Normal,
                    W = FVector::CrossProduct(T.A - T.C, P - T.C) | Normal;
                if (U >= 0. && V >= 0. && W >= 0.) return T.Finish;
            }
            return nullptr;
        }

    private:
        struct FTriangle { FVector A, B, C; const UMaterialInterface* Finish; };
        TArray<FTriangle> Triangles;
    };

    /** The pieces that close the wall corners, gathered by the lattice point they stand at. */
    TMap<FIntPoint, TArray<TPair<FBox, const UMaterialInterface*>>> ClosedPosts(const AActor& Map)
    {
        TMap<FIntPoint, TArray<TPair<FBox, const UMaterialInterface*>>> Posts;
        TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(&Map);
        for (const UInstancedStaticMeshComponent* Part : Parts)
        {
            if (!Part->ComponentHasTag(TEXT("FrontRooms.WallCorner"))) continue;
            for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
            {
                FTransform Pose;
                Part->GetInstanceTransform(Index, Pose, true);
                const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Pose.GetRelativeTransform(Map.GetActorTransform()));
                const FVector Centre = Box.GetCenter();
                Posts.FindOrAdd({FMath::RoundToInt32(Centre.X / 300.), FMath::RoundToInt32(Centre.Y / 300.)}).Add({Box, Part->GetMaterial(0)});
            }
        }
        return Posts;
    }

    /** The most leaf corners any pose from closed to wide open, on either side, would push into Points. */
    int32 InLeaf(const FTransform& Closed, TConstArrayView<FVector> Points)
    {
        const FBox Leaf(FVector(1.1, -2.1, .1), FVector(98.9, 2.1, 208.));
        int32 Hits = 0;
        for (const FVector& World : Points)
        {
            const FVector P = Closed.InverseTransformPosition(World);
            if (P.Z < 1.2 || P.Z > 210. || P.SizeSquared2D() > 130. * 130.) continue;
            for (int32 Degrees = -95; Degrees <= 95; Degrees += 5)
                if (Leaf.IsInside(P.RotateAngleAxis(-Degrees, FVector::UpVector))) { ++Hits; break; }
        }
        return Hits;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRenovationSlabsTest, "FrontRooms.Office.RenovatedCrossings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRenovationSlabsTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsRenovation;
    FString Error;
    FFrontRoomsModuleCatalog Catalog;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error)) { AddError(Error); return false; }
    MapGenerator Generator(Catalog.Settings(516574485), Catalog.Modules);
    TMap<FIntPoint, ChunkSnapshot> Snapshots;
    const auto Snapshot = [&](GridCoord Chunk) -> const ChunkSnapshot&
    {
        const FIntPoint Key(Chunk.x, Chunk.y);
        if (const ChunkSnapshot* Found = Snapshots.Find(Key)) return *Found;
        return Snapshots.Add(Key, Generator.Generate(Chunk, 0, 1));
    };
    const auto Edge = [&](GridCoord A, GridCoord B)
    {
        if (A.x > B.x || A.y > B.y) Swap(A, B);
        const GridCoord Chunk = MapGenerator::ChunkOf(A), Corner = MapGenerator::Cell(Chunk, 0, 0);
        const int32 Index = LocalIndex(A.x - Corner.x, A.y - Corner.y);
        const ChunkSnapshot& Data = Snapshot(Chunk);
        return A.x == B.x ? Data.north[Index] : Data.east[Index];
    };
    const auto Theme = [&](GridCoord P) { return Generator.ZoneOf(P).theme; };
    const auto Special = [](GridCoord) { return false; };
    const FTopology Topology{Edge, Theme, Special};
    const auto Ceiling = [&](GridCoord P) { return MapConstants::CeilingMeters(Generator.ZoneOf(P).height); };
    const auto Arch = [](GridCoord, bool) { return FSpan{.6f, 2.4f}; };

    int32 Crossings = 0, Tools = 0, Rows = 0;
    for (int32 Y = 22; Y < 28; ++Y)
        for (int32 X = 30; X < 36; ++X)
        {
            const ChunkSnapshot Data = Snapshot({X, Y});
            FBuilder Builder({Data, Generator, Topology, Ceiling, Arch, Special});
            double Before[int32(ESlab::Count)] = {};
            int32 Pieces[int32(ESlab::Count)] = {};
            for (int32 J = 0; J < MapConstants::ChunkCells; ++J)
                for (int32 I = 0; I < MapConstants::ChunkCells; ++I)
                {
                    const GridCoord Cell = MapGenerator::Cell(Data.coord, I, J);
                    const bool bCrossing = Builder.AddCell(Cell, Ceiling(Cell));
                    double Area[int32(ESlab::Count)];
                    const FBox2D Inside(FVector2D(J, I) * 300. - .01, FVector2D(J + 1, I + 1) * 300. + .01);
                    bool bInside = true;
                    for (int32 Kind = 0; Kind < int32(ESlab::Count); ++Kind)
                    {
                        const TArray<FTransform>& Slabs = Builder.Slabs(ESlab(Kind));
                        double Sum = 0.;
                        for (int32 Index = 0; Index < Slabs.Num(); ++Index)
                        {
                            const FVector Size = Slabs[Index].GetScale3D(), Centre = Slabs[Index].GetLocation();
                            Sum += Size.X * Size.Y;
                            if (Index >= Pieces[Kind])
                                bInside &= Inside.IsInside(FVector2D(Centre - Size * 50.)) && Inside.IsInside(FVector2D(Centre + Size * 50.));
                        }
                        Area[Kind] = Sum - Before[Kind];
                        Before[Kind] = Sum;
                        Pieces[Kind] = Slabs.Num();
                    }
                    const double Floor = Area[int32(ESlab::Carpet)] + Area[int32(ESlab::Bare)];
                    const double Roof = Area[int32(ESlab::Ceiling)] + Area[int32(ESlab::NewCeiling)];
                    if (!bCrossing)
                    {
                        TestTrue(TEXT("An ordinary cell keeps its own slabs"), Floor == 0. && Roof == 0.);
                        continue;
                    }
                    ++Crossings;
                    TestEqual(TEXT("The pieces of a crossing's floor fill the cell once"), Floor, 9., .001);
                    TestTrue(TEXT("The slab lies bare along the border"), Area[int32(ESlab::Bare)] > .5);
                    TestTrue(FString::Printf(TEXT("One or two tiles are missing from the ceiling, no more (%.3f m2)"), Roof), Roof > 8.3 && Roof < 8.76);
                    TestTrue(TEXT("Every piece lies in its own cell"), bInside);
                }
            for (int32 J = 0; J < MapConstants::ChunkCells; ++J)
                for (int32 I = 0; I < MapConstants::ChunkCells; ++I)
                    for (const bool bNorth : {false, true})
                    {
                        const GridCoord A = MapGenerator::Cell(Data.coord, I, J), B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
                        const EdgeKind Kind = Edge(A, B);
                        const FSpan Opening = Kind == EdgeKind::Door ? FSpan{1.f, 2.f} : Kind == EdgeKind::Window ? FSpan{.8f, 2.2f} :
                            Kind == EdgeKind::Arch ? FSpan{.6f, 2.4f} : FSpan{};
                        const float Top = Kind == EdgeKind::Door ? 2.1f : Kind == EdgeKind::Window ? 2.f : Kind == EdgeKind::Arch ? 2.2f : 0.f;
                        Builder.AddWall({A, bNorth, Kind, Opening, Top, Kind == EdgeKind::Window ? .35f : 0.f, FMath::Max(Ceiling(A), Ceiling(B))});
                    }
            for (size_t First = 0; First < Builder.ToolSpace.size(); ++First)
                for (size_t Second = First + 1; Second < Builder.ToolSpace.size(); ++Second)
                {
                    const auto &P = Builder.ToolSpace[First], &Q = Builder.ToolSpace[Second];
                    TestFalse(TEXT("No two tools share a spot"), P.minX < Q.maxX && Q.minX < P.maxX && P.minZ < Q.maxZ && Q.minZ < P.maxZ);
                }
            Tools += int32(Builder.ToolSpace.size());
            Rows += int32(Builder.CeilingRows.size());
        }
    AddInfo(FString::Printf(TEXT("%d crossings, %d tools, %d ceiling rows without a marker"), Crossings, Tools, Rows));
    TestTrue(TEXT("The site has crossings and tools"), Crossings > 5 && Tools > 5);
    TestEqual(TEXT("Every dressed ceiling keeps two rows free of markers"), Rows, Crossings * 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRenovationWorldTest, "FrontRooms.Office.RenovatedBorders",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRenovationWorldTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World for the building site"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    int32 Dressed = 0;
    // The two places that the original's own check of these kits builds.
    struct FSite { int32 Seed; FVector At; };
    for (const FSite& Site : {FSite{516574485, FVector(60150., 79350., 162.)}, FSite{2554, FVector(3600., 3600., 162.)}})
    {
        auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
        if (!TestNotNull(TEXT("Map"), Map)) return false;
        ON_SCOPE_EXIT { Map->Destroy(); };
        Map->Seed = Site.Seed;
        Map->bUseAuthoredModules = true;
        Map->bFollowPlayer = false;
        Map->ChunkRadius = 1;
        if (!TestTrue(TEXT("The map builds"), Map->RefreshAtWorldLocation(Site.At))) return false;

        const FDressing Dressing(*Map);
        TestTrue(TEXT("Some borders are being rebuilt"), !Dressing.Meshes.IsEmpty() && !Dressing.Tools.IsEmpty() && !Dressing.Collision.IsEmpty());
        int32 Triangles = 0;
        for (UDynamicMeshComponent* Part : Dressing.Meshes)
        {
            const bool bLoose = Part->ComponentHasTag(LooseTag);
            TestTrue(TEXT("The dressing blocks nothing"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
            TestTrue(TEXT("The dressing lights the room like the walls do"), Part->GetMeshDrawPath() == EDynamicMeshDrawPath::StaticDraw);
            TestTrue(TEXT("Only loose things cast a shadow"), Part->CastShadow == bLoose);
            TestTrue(TEXT("Rays meet the walls and the loose things"), Part->bVisibleInRayTracing == (bLoose || Part->ComponentHasTag(WallTag)));
            // Lumen's cards miss a run-time sheet without depth, and it then shows black in bounced light and reflections.
            if (Part->ComponentHasTag(WallTag))
                TestTrue(TEXT("A wall's new finish has depth for its surface cards"), Part->GetLocalBounds().BoxExtent.GetMin() > .1);
            for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
            {
                // Papers are instances made at run time, so their material is what counts.
                const UMaterialInterface* Surface = Part->GetMaterial(Slot);
                const UMaterial* Material = Surface ? Surface->GetMaterial() : nullptr;
                TestTrue(FString::Printf(TEXT("Every piece has an imported surface (%s)"), *GetPathNameSafe(Material)),
                    Material && Material->GetPathName().StartsWith(TEXT("/Game/")));
            }
            Part->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh) { Triangles += Mesh.TriangleCount(); });
        }
        for (const UStaticMeshComponent* Tool : Dressing.Tools)
            TestTrue(TEXT("A tool stands on the floor and blocks nothing"), Tool->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                FMath::Abs(Tool->Bounds.GetBox().Min.Z - Map->GetActorLocation().Z) < 1.);
        for (const UInstancedStaticMeshComponent* Part : Dressing.Collision)
            TestTrue(TEXT("A crossing collides with whole boxes that nobody sees"), Part->bHiddenInGame && !Part->CastShadow &&
                Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision && Part->GetInstanceCount() % 2 == 0);

        const TArray<FVector> Points = Dressing.Points();
        TestFalse(TEXT("Every corner is finite"), Points.ContainsByPredicate([](const FVector& P) { return P.ContainsNaN(); }));
        int32 Doors = 0, Hits = 0;
        for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It)
        {
            const USceneComponent* Hinge = It->GetOwner() == Map || It->GetAttachParentActor() == Map ? It->GetLeafHinge() : nullptr;
            if (!Hinge) continue;
            ++Doors;
            Hits += InLeaf(Hinge->GetComponentTransform(), Points);
        }
        AddInfo(FString::Printf(TEXT("seed %d: %d meshes, %d triangles, %d tools, %d doors"),
            Site.Seed, Dressing.Meshes.Num(), Triangles, Dressing.Tools.Num(), Doors));
        TestTrue(TEXT("The place has doors"), Doors > 0);
        TestEqual(TEXT("No door leaf meets anything of the building site"), Hits, 0);

        // A dressed wall keeps its finish over the post at its end. The posts on the rim belong to chunks that are not there.
        const FSkins Skins(Dressing, Map->GetActorTransform());
        const FBox Built = Map->GetComponentsBoundingBox(true).ShiftBy(-Map->GetActorLocation());
        int32 Ends = 0, Corners = 0, Capped = 0;
        for (const auto& [Post, Pieces] : ClosedPosts(*Map))
        {
            const FVector At = FVector(Post.X, Post.Y, 0.) * 300.;
            if (At.X < Built.Min.X + 300. || At.Y < Built.Min.Y + 300. || At.X > Built.Max.X - 300. || At.Y > Built.Max.Y - 300.) continue;
            FBox All(ForceInit);
            for (const auto& Piece : Pieces) All += Piece.Key;
            const FVector Open = All.GetCenter() - At;
            constexpr double Skin = 8.05;
            for (const double Z : {30., 120., 200.})
            {
                const auto Finish = [&](const FVector& Along, const FVector& Facing) { return Skins.At(At + Along + Facing * Skin + FVector(0., 0., Z), Facing); };
                if (FMath::Abs(Open.X) > 1. && FMath::Abs(Open.Y) > 1.)
                {
                    // An outside corner: the wall that runs east wraps it, unless the other one is the Office's.
                    const FVector North(FMath::Sign(Open.X), 0., 0.), East(0., FMath::Sign(Open.Y), 0.);
                    const bool bOffice = Pieces[0].Value && Pieces[0].Value->GetName().Contains(TEXT("Office"));
                    const UMaterialInterface* Expected = bOffice ? nullptr : Finish(East * -6., North);
                    TestTrue(TEXT("The outside corner wears the finish of the wall that goes round it"),
                        Finish(East * 4., North) == Expected && Finish(North * 4., East) == Expected);
                    Corners += Expected != nullptr && Z == 30.;
                    continue;
                }
                const FVector End = (FMath::Abs(Open.X) > 1. ? FVector(Open.X, 0., 0.) : FVector(0., Open.Y, 0.)).GetSafeNormal();
                // Where a border of the office stops, a third piece closes the end: the office's plate.
                const bool bCapped = Pieces.Num() == 3;
                for (const double Side : {-1., 1.})
                {
                    const FVector Facing = FVector(End.Y, End.X, 0.) * Side;
                    const UMaterialInterface* Expected = Finish(End * -6., Facing);
                    TestTrue(TEXT("A free end wears the finish of the wall on either side"),
                        Finish(End * 4., Facing) == Expected && Finish(Facing * 4., End) == (bCapped ? nullptr : Expected));
                    Ends += Expected != nullptr && Z == 30.;
                    Capped += Expected != nullptr && bCapped && Z == 30.;
                }
            }
        }
        AddInfo(FString::Printf(TEXT("seed %d: %d dressed wall ends, %d of them up to a plate of the office's, %d dressed corners"),
            Site.Seed, Ends, Capped, Corners));
        Dressed += Ends + Corners;

        const uint32 First = Dressing.Signature();
        TestTrue(TEXT("Streaming away takes the site with it"), Map->RefreshAtWorldLocation(Site.At + FVector(0., 24000., 0.)) &&
            Map->RefreshAtWorldLocation(Site.At));
        TestEqual(TEXT("The site looks the same on return"), FDressing(*Map).Signature(), First);
    }
    TestTrue(TEXT("Some dressed walls end at a post of their own"), Dressed > 0);
    return true;
}

#endif
