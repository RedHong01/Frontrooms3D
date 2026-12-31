#include "FrontRoomsRunOverhead.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source = frontrooms::migration::run_overhead;
    namespace Run = frontrooms::migration::run_rooms;

    const UStaticMeshComponent* FindPart(TConstArrayView<TWeakObjectPtr<USceneComponent>> Parts,FName Tag)
    {
        for (const auto& Reference : Parts)
            if (const auto* Mesh = Cast<UStaticMeshComponent>(Reference.Get()); Mesh && Mesh->ComponentHasTag(Tag)) return Mesh;
        return nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunOverheadSourceLayout,"FrontRooms.Run.Overhead.SourceLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunOverheadSourceLayout::RunTest(const FString&)
{
    constexpr int32 Counts[] = {179,205,224,249,271,297,316,341};
    for (int32 I = 0; I < UE_ARRAY_COUNT(Counts); ++I)
    {
        const auto Arch = Source::Build({I+7});
        const auto Door = Source::Build({I+7},true,true);
        TestTrue(TEXT("The original overhead geometry has matching counts for both entrance shapes"),
            Arch.duct.Valid() && Door.duct.Valid() && Arch.parts.size() == Counts[I] && Door.parts.size() == Counts[I] &&
            FMath::IsNearlyEqual(Arch.duct.start,Door.duct.start,.000001f) &&
            FMath::IsNearlyEqual(Arch.duct.end,Door.duct.end,.000001f));
    }
    const auto Tie = Source::Build({11}).duct;
    TestTrue(TEXT("The source at 11 cells picks the later clearance interval and both ends elbow into the wall"),
        FMath::IsNearlyEqual(Tie.start,15.623f,.00001f) && FMath::IsNearlyEqual(Tie.end,26.377f,.00001f) &&
            !Tie.wallStart && !Tie.wallEnd);
    const auto Early = Source::Build({9},false);
    return TestTrue(TEXT("The source older-service control retains the fixtures with no supply duct"),
        Early.parts.size() == 207 && !Early.duct.Valid());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunOverheadNativeMount,"FrontRooms.Run.Overhead.NativeMount",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunOverheadNativeMount::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Run overhead component world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Run overhead owner"),Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    Run::PlainCorridor Corridor;
    Corridor.axis = {0,1};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({-7,-8+I});
    const Run::PlainRoomFrame Frame(Corridor);
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    if (!TestTrue(TEXT("Mounts all imported native Run overhead fixtures"),
        FrontRoomsRunOverhead::Mount(*Owner,*Root,Frame,Parts))) return false;

    constexpr const TCHAR* KitNames[] = {
        TEXT("Kit_SprinklerMain_3m"),TEXT("Kit_SprinklerHead_Upright"),TEXT("Kit_PipeHanger_Band"),
        TEXT("Kit_CableTray_3m"),TEXT("Kit_ConduitEMT"),TEXT("Kit_ConduitStrap"),TEXT("Kit_OutletHandyBox"),
        TEXT("Kit_Duct_3m"),TEXT("Kit_DuctHanger"),TEXT("Kit_DuctWallCollar"),TEXT("Kit_Duct_0500")
    };
    int32 Instances = 0;
    for (const TCHAR* Name : KitNames)
    {
        const auto* Batch = Cast<UInstancedStaticMeshComponent>(FindPart(Parts,FName(Name)));
        if (!TestNotNull(FString::Printf(TEXT("Native overhead source kit %s"),Name),Batch)) continue;
        const UStaticMesh* Asset = Batch->GetStaticMesh();
        TestTrue(FString::Printf(TEXT("Batched %s uses its original imported package"),Name),Asset &&
            Asset->GetName().Equals(FString::Printf(TEXT("%s_%s_LOD0"),Name,Name)) &&
            Batch->GetInstanceCount() > 0);
        TestTrue(TEXT("Original overhead props stay render-only and shadowless"),
            Batch->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Batch->CastShadow);
        Instances += Batch->GetInstanceCount();
    }
    TestEqual(TEXT("All source imported kit placements for the 9-cell corridor"),Instances,192);

    const auto* Sheets = FindPart(Parts,TEXT("FrontRooms.RunOverhead.Sheets"));
    TestTrue(TEXT("Original 32 trays/rods/caps make all 384 body triangles and use both real galvanised surfaces"),
        Sheets && Sheets->GetStaticMesh() && Sheets->GetStaticMesh()->GetNumTriangles(0) == 384 &&
        Sheets->GetNumMaterials() == 2 && Sheets->GetMaterial(0)->GetFName() == TEXT("M_RunB_GalvSteel") &&
        Sheets->GetMaterial(1)->GetFName() == TEXT("M_Prop_DoorSlatGalv"));
    const auto* Tray = Cast<UInstancedStaticMeshComponent>(FindPart(Parts,TEXT("Kit_CableTray_3m")));
    FTransform First;
    TestTrue(TEXT("Tray starts at the original hanging position and uses its turned source kit basis"),
        Tray && Tray->GetInstanceCount() == 9 && Tray->GetInstanceTransform(0,First,false) &&
        First.GetLocation().Equals(FVector(0.,-60.,270.),.001) &&
        First.GetUnitAxis(EAxis::X).Equals(FVector::RightVector,.00001));
    const auto* Junction = FindPart(Parts,TEXT("Kit_OutletHandyBox"));
    if (TestNotNull(TEXT("Actual junction fixture"),Junction))
    {
        const auto Materials = Junction->GetMaterials();
        TestTrue(TEXT("The embedded ivory slot has a dedicated native finish with the other authored slots intact"),
            Materials.Num() == 4 && Materials.ContainsByPredicate([](const UMaterialInterface* Material)
            {
                return Material && Material->GetFName() == TEXT("M_Run_OverheadNylonIvory");
            }) && !Materials.ContainsByPredicate([](const UMaterialInterface* Material)
            {
                return Material && Material->GetFName() == TEXT("M_Prop_PlasticPutty");
            }));
        TestFalse(TEXT("Every finish of the junction fixture may be drawn as instances, so none falls back to the grey default"),
            Materials.ContainsByPredicate([](const UMaterialInterface* Material)
            {
                return !Material || !Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes);
            }));
    }
    return true;
}
#endif
