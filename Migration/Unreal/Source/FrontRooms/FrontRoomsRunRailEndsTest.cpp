#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRunDressing.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshResources.h"

namespace
{
    /** How far the tile stands off the wall at one of its ends, in cm. Side is 1 for its own +Y. */
    float DepthAt(const UStaticMesh& Tile, float Side)
    {
        const auto& Positions = Tile.GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
        float End = 0.f, Depth = 0.f;
        for (uint32 Index = 0; Index < Positions.GetNumVertices(); ++Index) End = FMath::Max(End, Positions.VertexPosition(Index).Y * Side);
        for (uint32 Index = 0; Index < Positions.GetNumVertices(); ++Index)
            if (const FVector3f At = Positions.VertexPosition(Index); At.Y * Side > End - .05f) Depth = FMath::Max(Depth, At.X);
        return Depth;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunRailEndsTest, "FrontRooms.Run.RailEnds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A run of bumper rail comes back to the wall where it ends, and nowhere between. */
bool FFrontRoomsRunRailEndsTest::RunTest(const FString&)
{
    namespace Run = frontrooms::migration::run_rooms;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world for the corridor"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    for (const int32 Cells : {7, 9, 14})
    {
        auto* Owner = World->SpawnActor<AActor>();
        auto* Root = NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        Run::PlainCorridor Corridor;
        Corridor.axis = {-1, 0};
        for (int32 Cell = 0; Cell < Cells; ++Cell) Corridor.cells.push_back({-7 - Cell, -8});
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<FFrontRoomsRunSideLock> Locks;
        if (!TestTrue(TEXT("The corridor is dressed"), FrontRoomsRunDressing::Mount(*Owner, *Root, Run::PlainRoomFrame(Corridor), Parts, Locks))) return false;

        TArray<const UStaticMeshComponent*> Tiles;
        for (const auto& Part : Parts)
            if (const auto* Tile = Cast<UStaticMeshComponent>(Part.Get()); Tile && Tile->GetStaticMesh() && Tile->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_BumperRail_1200")))
                Tiles.Add(Tile);
        int32 Ends = 0, Wrong = 0;
        for (const auto* Tile : Tiles)
            for (const float Side : {1.f, -1.f})
            {
                const FVector Beside = Tile->GetComponentTransform().TransformPosition(FVector(0., Side * 120., 0.));
                const bool bGoesOn = Tiles.ContainsByPredicate([&](const auto* Next) { return Next->GetComponentLocation().Equals(Beside, 5.); });
                const float Depth = DepthAt(*Tile->GetStaticMesh(), Side);
                Ends += !bGoesOn;
                Wrong += bGoesOn ? Depth < 4.5f : Depth > 2.5f;
            }
        AddInfo(FString::Printf(TEXT("%d cells: %d tiles, %d ends"), Cells, Tiles.Num(), Ends));
        TestTrue(TEXT("There is rail, in several runs"), Tiles.Num() > 10 && Ends >= 4 && Ends % 2 == 0);
        TestEqual(TEXT("Every end is capped, and no joint"), Wrong, 0);
        Owner->Destroy();
    }
    return !HasAnyErrors();
}

#endif
