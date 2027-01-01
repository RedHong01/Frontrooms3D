#include "FrontRoomsProceduralWorld.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/WorldSettings.h"
#include "MeshAdapter.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Spatial/FastWinding.h"
#include "Spatial/MeshAABBTree3.h"
#include "StaticMeshAttributes.h"

namespace
{
    using FFaces = UE::Geometry::FTriangleMeshAdapterd;

    /** The faces one sees of a thing, where it stands. */
    struct FSeen
    {
        FString Name;
        TArray<FVector> Points;
        TArray<UE::Geometry::FIndex3i> Triangles;
        FFaces Faces;
        TUniquePtr<UE::Geometry::TMeshAABBTree3<FFaces>> Tree;
        TUniquePtr<UE::Geometry::TFastWindingTree<FFaces>> Solid;
        FBox Box = FBox(ForceInit);
        bool bRoom = false;             // A wall or a lining of the room: it needs no hold.
        bool bHeld = false;
        double Gap = 100.;              // To the nearest other thing, or to the room.
        FString Nearest = TEXT("nothing");

        FSeen(const UStaticMesh& Mesh, const FTransform& Pose, bool bInRoom) : Name(Mesh.GetName()), bRoom(bInRoom), bHeld(bInRoom)
        {
            const FMeshDescription* Source = Mesh.GetMeshDescription(0);
            if (!Source) return;
            const auto Positions = FStaticMeshConstAttributes(*Source).GetVertexPositions();
            TArray<int32> Index;
            Index.Init(INDEX_NONE, Source->Vertices().GetArraySize());
            for (const FVertexID Vertex : Source->Vertices().GetElementIDs())
            {
                Index[Vertex.GetValue()] = Points.Add(Pose.TransformPosition(FVector(Positions[Vertex])));
                Box += Points.Last();
            }
            for (const FTriangleID Triangle : Source->Triangles().GetElementIDs())
            {
                const auto Corners = Source->GetTriangleVertices(Triangle);
                Triangles.Add({Index[Corners[0].GetValue()], Index[Corners[1].GetValue()], Index[Corners[2].GetValue()]});
            }
            Faces.IsTriangle = [this](int32 At) { return Triangles.IsValidIndex(At); };
            Faces.IsVertex = [this](int32 At) { return Points.IsValidIndex(At); };
            Faces.MaxTriangleID = Faces.TriangleCount = [this] { return Triangles.Num(); };
            Faces.MaxVertexID = Faces.VertexCount = [this] { return Points.Num(); };
            Faces.GetChangeStamp = [] { return uint64(1); };
            Faces.GetTriangle = [this](int32 At) { return Triangles[At]; };
            Faces.GetVertex = [this](int32 At) { return Points[At]; };
            Tree = MakeUnique<UE::Geometry::TMeshAABBTree3<FFaces>>(&Faces);
            Solid = MakeUnique<UE::Geometry::TFastWindingTree<FFaces>>(Tree.Get());
        }
        FSeen(const FSeen&) = delete;
        FSeen& operator=(const FSeen&) = delete;

        void Note(double Away, const FString& Of)
        {
            if (Away >= Gap) return;
            Gap = Away;
            Nearest = Of;
        }

        /** How deep the deepest point of another thing stands in this one. */
        double Holds(const FSeen& Other) const
        {
            double Deepest = 0.;
            for (const FVector& Point : Other.Points)
            {
                if (!Box.IsInside(Point) || FMath::Abs(Solid->FastWindingNumber(Point)) < .5) continue;
                double Away = 0.;
                Tree->FindNearestTriangle(Point, Away);
                Deepest = FMath::Max(Deepest, FMath::Sqrt(Away));
            }
            return Deepest;
        }
    };

    /** Built into each other on purpose: the pieces of the counter, and the television with the bracket that holds it and the cords that feed it. */
    bool AreJoined(const FString& A, const FString& B)
    {
        const auto IsCounter = [](const FString& Name) { return Name.StartsWith(TEXT("Kit_StationCounter_")); };
        const auto IsTelevision = [](const FString& Name) { return Name.StartsWith(TEXT("Kit_TV")) || Name.StartsWith(TEXT("Kit_CRTTV_")); };
        return (IsCounter(A) && IsCounter(B)) || (IsTelevision(A) && IsTelevision(B));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomRestTest, "FrontRooms.FirstRoom.NothingHangs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Measured on the faces one sees, not on the boxes that stop a player: whatever stands in the first room and at the far desk behind its
// glass rests on the floor, is fixed to a wall, or lies on a thing that does, in each of its forms, and nothing stands deep in another.
bool FFrontRoomsFirstRoomRestTest::RunTest(const FString&)
{
    constexpr double Touch = .3, Deep = .6;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World for the first room"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    auto* Map = World->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(), FTransform::Identity);
    if (!TestNotNull(TEXT("Streamed campaign"), Map)) return false;
    Map->Seed = 20656951;                                              // In a world of its own this one has the hall.
    Map->ChunkRadius = 1;
    Map->bUseAuthoredModules = Map->bUseReceptionOpening = Map->bUseExitSequence = true;
    Map->Rules = FFrontRoomsGameRules::Current();
    Map->FinishSpawning(FTransform::Identity);
    const auto* Station = Map->GetOpeningStation();
    const auto* Hall = Map->GetHall();
    if (!TestTrue(TEXT("The room and the hall behind its glass"), Station && Hall && Hall->Furniture.Num() == 3)) return false;

    TArray<const UStaticMeshComponent*> Parts;
    // What the room's own walls and floor are asked for: never the boxes of its things.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsFirstRoomRest), true);
    const auto Take = [&](const USceneComponent* Part)
    {
        if (const auto* Solid = Cast<UPrimitiveComponent>(Part)) Query.AddIgnoredComponent(Solid);
        if (const auto* Mesh = Cast<UStaticMeshComponent>(Part); Mesh && Mesh->GetStaticMesh()) Parts.Add(Mesh);
    };
    for (const auto& Part : Station->Components) Take(Part.Get());
    for (const auto& Part : Hall->Furniture) Take(Part.Get());

    for (int32 Form = 0, Forms = 1; Form < Forms; ++Form)
    {
        TArray<TUniquePtr<FSeen>> Seen;
        for (const auto* Part : Parts)
        {
            UStaticMesh* Mesh = Part->GetStaticMesh();
            const bool bKit = Mesh->GetName().StartsWith(TEXT("Kit_"));
            // Another form of the same thing for each round.
            TArray<UStaticMesh*> Same{Mesh};
            for (int32 Place = 0; bKit && Place < 64; ++Place) Same.AddUnique(FrontRoomsPropForms::At(Mesh, FVector(Place * 10., 0., 0.)));
            Forms = FMath::Max(Forms, Same.Num());
            auto Thing = MakeUnique<FSeen>(*Same[Form % Same.Num()], Part->GetComponentTransform(), !bKit);
            if (!TestTrue(Mesh->GetName() + TEXT(" has faces to look at"), Thing->Triangles.Num() > 0)) continue;
            Seen.Add(MoveTemp(Thing));
        }

        // To the room itself: from the outermost points of a thing, along that side.
        for (auto& Thing : Seen)
        {
            if (Thing->bRoom) continue;
            for (const FVector& Way : {FVector::DownVector, FVector::UpVector, FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector, FVector::LeftVector})
            {
                double Outermost = -TNumericLimits<double>::Max();
                for (const FVector& Point : Thing->Points) Outermost = FMath::Max(Outermost, FVector::DotProduct(Point, Way));
                int32 Left = 400;
                for (const FVector& Point : Thing->Points)
                {
                    if (FVector::DotProduct(Point, Way) < Outermost - .2 || Left-- <= 0) continue;
                    FHitResult Hit;
                    if (World->LineTraceSingleByChannel(Hit, Point - Way, Point + Way * 2., ECC_Visibility, Query))
                        Thing->Note(FMath::Max(0., Hit.Distance - 1.), TEXT("the room"));
                }
            }
            Thing->bHeld = Thing->Gap <= Touch;
        }
        struct FPair { FSeen* A; FSeen* B; };
        TArray<FPair> Touching;
        for (int32 First = 0; First < Seen.Num(); ++First)
            for (int32 Second = First + 1; Second < Seen.Num(); ++Second)
            {
                auto& A = *Seen[First];
                auto& B = *Seen[Second];
                if ((A.bRoom && B.bRoom) || !A.Box.ExpandBy(5.).Intersect(B.Box)) continue;
                double Away = 100.;
                A.Tree->FindNearestTriangles(*B.Tree, nullptr, Away);
                A.Note(Away, B.Name);
                B.Note(Away, A.Name);
                if (Away <= Touch) Touching.Add({&A, &B});
                if (A.bRoom || B.bRoom) continue;
                const double In = FMath::Max(A.Holds(B), B.Holds(A));
                if (In > .1) AddInfo(FString::Printf(TEXT("form %d: %s and %s stand %.1f mm in each other"), Form, *A.Name, *B.Name, In * 10.));
                TestTrue(FString::Printf(TEXT("%s and %s do not stand in each other"), *A.Name, *B.Name), In <= Deep || AreJoined(A.Name, B.Name));
            }
        for (bool bMore = true; bMore;)
        {
            bMore = false;
            for (const FPair& Pair : Touching)
                if (Pair.A->bHeld != Pair.B->bHeld) Pair.A->bHeld = Pair.B->bHeld = bMore = true;
        }
        for (const auto& Thing : Seen)
        {
            if (Thing->bRoom) continue;
            AddInfo(FString::Printf(TEXT("form %d: %s, %d faces, %.2f mm from %s"), Form, *Thing->Name, Thing->Triangles.Num(), Thing->Gap * 10., *Thing->Nearest));
            TestTrue(Thing->Name + TEXT(" does not hang in the air"), Thing->bHeld);
        }
    }
    return !HasAnyErrors();
}

#endif
