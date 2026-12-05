#include "FrontRoomsChunkRoomMarkers.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Compare.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsWalkableStairScene.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    const FName MarkerLod0(TEXT("FrontRooms.RoomMarkerLOD0"));
    const FName StairMarker(TEXT("FrontRooms.StairRoomMarker"));

    bool IsGenuineMarker(const UStaticMeshComponent* Part)
    {
        const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
        return Mesh && Mesh->GetName() == TEXT("Kit_CeilingSensor_Kit_CeilingSensor_LOD0") &&
            Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CastShadow;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRoomMarkerStreamTest, "FrontRooms.RoomMarkers.StreamedAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRoomMarkerStreamTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Room marker test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Native streamed map"), Runtime)) return false;
    Runtime->Seed = 2554;
    Runtime->bUseAuthoredModules = true;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;

    const FVector Start = Runtime->GetPreviewSpawnWorldLocation();
    if (!TestTrue(TEXT("Normal map stream builds its first chunk"), Runtime->RefreshAtWorldLocation(Start))) return false;
    const auto First = Runtime->GetLoadedRoomMarkers();
    if (!TestTrue(TEXT("The generated rooms have HALVERSON sensors"), !First.IsEmpty())) return false;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Runtime);
    const int32 Installed = Meshes.FilterByPredicate([](const UStaticMeshComponent* Mesh)
    {
        return Mesh->ComponentHasTag(MarkerLod0) && IsGenuineMarker(Mesh);
    }).Num();
    TestEqual(TEXT("Every placement has its real imported, non-colliding marker"), Installed, First.Num());
    for (const auto& P : First)
    {
        const int32 A = P.Tile % 5, B = P.Tile / 5;
        TestTrue(TEXT("Plate attaches to the tile centre in the correct occupied cell"),
            P.Tile >= 0 && P.Tile < 25 &&
            FMath::IsNearlyEqual(P.RelativeLocation.Y, P.Cell.X * 300. + 60. * (A + .5), .01) &&
            FMath::IsNearlyEqual(P.RelativeLocation.X, P.Cell.Y * 300. + 60. * (B + .5), .01) &&
            P.RelativeLocation.Z > 200.);
    }

    TWeakObjectPtr<UStaticMeshComponent> OldMarker;
    for (auto* Mesh : Meshes)
        if (Mesh->ComponentHasTag(MarkerLod0)) { OldMarker = Mesh; break; }
    const FIntPoint FirstChunk = Runtime->GetActiveChunk();
    const FVector Far = Start + FVector(0., 3 * frontrooms::migration::MapConstants::ChunkSizeMeters * 100., 0.);
    TestTrue(TEXT("Streaming away removes the first chunk and its marker components"),
        Runtime->RefreshAtWorldLocation(Far) && !Runtime->IsChunkLoaded(FirstChunk) &&
        (!OldMarker.IsValid() || !OldMarker->IsRegistered()));
    if (!TestTrue(TEXT("Normal stream can return to original chunk"), Runtime->RefreshAtWorldLocation(Start))) return false;
    const auto Restored = Runtime->GetLoadedRoomMarkers();
    TestTrue(TEXT("Reload re-creates the same room cells, tile choices, and lamp-end orientations"),
        First.Num() == Restored.Num() && Algo::Compare(First, Restored,
            [](const auto& A, const auto& B)
            {
                return A.Room == B.Room && A.Cell == B.Cell && A.Tile == B.Tile && A.Relax == B.Relax &&
                    A.RelativeLocation.Equals(B.RelativeLocation) && A.Yaw == B.Yaw;
            }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairMarkerTest, "FrontRooms.RoomMarkers.StairLandings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairMarkerTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Stair marker test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* ShellOwner = World->SpawnActor<AActor>();
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Shell owner"), ShellOwner) || !TestNotNull(TEXT("Base shell mesh"), Cube)) return false;
    auto* Parent = NewObject<USceneComponent>(ShellOwner);
    ShellOwner->SetRootComponent(Parent);
    Parent->RegisterComponent();

    FFrontRoomsWalkableStairScene Stair;
    const FTransform Threshold(FVector(-1350., 450., 0.));
    if (!TestTrue(TEXT("Normal walkable stair with both doors"), Stair.Build(*ShellOwner, *Parent, *Cube, Threshold, 2.9f))) return false;
    ON_SCOPE_EXIT { Stair.Destroy(*ShellOwner); };
    TInlineComponentArray<UStaticMeshComponent*> Parts(ShellOwner);
    TArray<UStaticMeshComponent*> Markers;
    for (UStaticMeshComponent* Part : Parts)
        if (Part->ComponentHasTag(MarkerLod0) && Part->ComponentHasTag(StairMarker) && IsGenuineMarker(Part)) Markers.Add(Part);
    TestEqual(TEXT("Both stair landings have their authored LOD0 sensor"), Markers.Num(), 2);
    TestTrue(TEXT("The far indicator hangs from the actual steel pan, not from the collider"),
        Parts.ContainsByPredicate([](const UStaticMeshComponent* Part)
        {
            return Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("Kit_StairLanding_SteelPan_Kit_StairLanding_SteelPan_LOD0");
        }));
    TestTrue(TEXT("STAIR A and LANDING occupy the two authored slab/pan locations"),
        Markers.ContainsByPredicate([](const UStaticMeshComponent* Part)
        {
            return Part->GetRelativeLocation().Equals(FVector(145., 0., 330.), .01);
        }) &&
        Markers.ContainsByPredicate([](const UStaticMeshComponent* Part)
        {
            return Part->GetRelativeLocation().Equals(FVector(80., -45., -5.3), .01);
        }));
    for (const auto* Marker : Markers)
    {
        bool bGreen = false;
        for (int32 Slot = 0; Slot < Marker->GetNumMaterials(); ++Slot)
            if (const auto* Mat = Marker->GetMaterial(Slot); Mat && Mat->GetName() == TEXT("M_Prop_LEDGreen_StairInside"))
                bGreen = true;
        TestTrue(TEXT("The imported stair material drives the steady green pilot"), bGreen);
    }
    return true;
}

#endif
