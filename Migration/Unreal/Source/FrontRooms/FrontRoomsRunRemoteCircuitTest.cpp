#include "FrontRoomsRunRemoteCircuit.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunRemoteCircuitTest,
    "FrontRooms.Run.Emergency.RemoteCircuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunRemoteCircuitTest::RunTest(const FString&)
{
    using namespace FrontRoomsRunRemoteCircuit;
    namespace Run = frontrooms::migration::run_rooms;
    namespace Source = Run::remote_circuit;

    // Original Unity 6000.6.3f1, 58356626, public FrontRoomsRunDress.Build on each ordinary room size.
    constexpr int32 Counts[][3] = {{15,13,2},{15,13,2},{27,22,2},{27,22,2},{39,31,2},{39,31,2},{51,40,2},{51,40,2}};
    for (int32 Cells = 7; Cells <= 14; ++Cells)
    {
        int32 Seen[3]{};
        for (const auto& Part : Source::Plan({Cells})) ++Seen[static_cast<int32>(Part.kind)];
        for (int32 I = 0; I < 3; ++I) TestEqual(TEXT("Actual original tube, strap and bend counts"),Seen[I],Counts[Cells-7][I]);
    }

    UWorld* World = GEngine ? UWorld::CreateWorld(EWorldType::Game,false) : nullptr;
    if (!World) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!Owner) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocationAndRotation(FVector(-90.,410.,85.),FRotator(0.,37.,0.));

    Run::PlainCorridor Corridor;
    Corridor.axis = {-1,0};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({4-I,12});
    const Run::PlainRoomFrame Frame(Corridor);
    TArray<TWeakObjectPtr<USceneComponent>> Components;
    const auto Expected = Source::Plan({Frame.cells});
    if (!TestTrue(TEXT("Mount the new route on the normal Run room basis using the actual imported art"),
        Mount(*Owner,*Root,Frame,Components) && Components.Num() == 51 && Components.Num() == Expected.size())) return false;

    const auto Axes = [](Run::AlarmPoint P) { return FVector(P.z,P.x,P.y); };
    const FQuat RoomRotation = FVector(Frame.axis.y,Frame.axis.x,0.).Rotation().Quaternion();
    UStaticMesh* SharedBend = nullptr;
    int32 FullTiles = 0, ReducedTiles = 0;
    const TCHAR* Tags[] = {TileTag,StrapTag,BendTag};
    const TCHAR* MeshNames[] = {TEXT("Kit_ConduitEMT_Kit_ConduitEMT_LOD0"),TEXT("Kit_ConduitStrap_Kit_ConduitStrap_LOD0")};
    for (int32 I = 0; I < Components.Num(); ++I)
    {
        const auto& Ref = Expected[I];
        auto* Component = Cast<UStaticMeshComponent>(Components[I]);
        if (!TestTrue(TEXT("Route piece is a registered visual component with mesh"),
            Component && Component->IsRegistered() && Component->GetStaticMesh())) return false;
        const int32 Kind = static_cast<int32>(Ref.kind);
        TestTrue(TEXT("Each placed route piece is tagged, non-colliding and casts no shadow"),
            Component->ComponentHasTag(Tags[Kind]) && Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision
            && !Component->CastShadow && !Component->CanEverAffectNavigation());
        const FVector At = Root->GetComponentTransform().TransformPosition(Axes(Frame.ToMap(Ref.origin))*100.);
        const auto Dir = [&](Run::AlarmPoint P) { return Root->GetComponentQuat().RotateVector(RoomRotation.RotateVector(Axes(P))); };
        TestTrue(TEXT("Native component uses the live transformed room pivot and authored kit axes"),
            Component->GetComponentLocation().Equals(At,.0002) &&
            Component->GetForwardVector().Equals(Dir(Ref.forward),.00002) &&
            Component->GetUpVector().Equals(Dir(Ref.up),.00002));
        TestTrue(TEXT("Only the local named length axis is scaled on a final pipe tile"),
            Component->GetRelativeScale3D().Equals(FVector(1.,1.,Ref.lengthScale),.00002));

        UStaticMesh* Mesh = Component->GetStaticMesh();
        if (Ref.kind == Source::PartKind::Bend)
        {
            if (!SharedBend) SharedBend = Mesh;
            const auto* Material = Component->GetMaterial(0);
            TestTrue(TEXT("Two bends share the real 288-triangle native mesh and authored aluminium"),
                Mesh == SharedBend && Mesh->GetNumTriangles(0) == Source::bendTriangles &&
                Material && Material->GetName() == TEXT("M_Prop_Aluminium"));
        }
        else
        {
            TestEqual(TEXT("The original imported kit backs this straight pipe or strap"),
                Mesh->GetName(),FString(MeshNames[Kind]));
            if (Ref.kind == Source::PartKind::Tile)
                FMath::IsNearlyEqual(Ref.lengthScale,1.f) ? ++FullTiles : ++ReducedTiles;
        }
    }
    return TestTrue(TEXT("The 9-cell circuit includes both original 1-metre tubes and scoped final lengths"),
        FullTiles == 23 && ReducedTiles == 4);
}

#endif
