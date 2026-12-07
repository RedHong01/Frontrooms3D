#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresKitTileFinish.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UDynamicMesh.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKitTileFinishTest,"FrontRooms.Structures.KitRow.TileFinish",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKitTileFinishTest::RunTest(const FString&)
{
    using FrontRoomsStructuresKitTileFinish::FState;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("The original KIT tile finishes mount in an isolated world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FState State;
    ON_SCOPE_EXIT
    {
        State.Reset();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    if (!TestTrue(TEXT("All KIT tile finishes and the real deck fitting are available"),State.Build(*World))) return false;

    struct FCase
    {
        FName Tag,Material;
        int32 Triangles;
        FVector Min,Max;
    };
    const FCase Cases[]={
        {TEXT("KitRowDeckCove"),TEXT("M_Prop_PoolTile_Cove"),1180,{1507.8,7.8,-.2},{2392.2,4192.1997,10.2}},
        {TEXT("KitRowDeckEJ171"),TEXT("M_Prop_StructTrim"),984,{1508.0354,8.035355,.02},{2391.9645,4191.9647,539.70003}},
        {TEXT("KitRowRollOut"),TEXT("M_Prop_PoolTile_Gutter"),32,{2221.75,600,-32},{2250.15,900,5}},
        {TEXT("KitRowRimFlow"),TEXT("M_Prop_PoolTile_Gutter"),32,{2221.75,1200,-32},{2250.15,1500,.15}},
        {TEXT("KitRowRecessed"),TEXT("M_Prop_PoolTile_Gutter"),40,{2207.15,1800,-44.85},{2254.15,2100,.15}}
    };
    TInlineComponentArray<UPrimitiveComponent*> Parts;
    State.GetOwner()->GetComponents(Parts);
    TestEqual(TEXT("Five source finish meshes and the one deck drain are registered"),Parts.Num(),6);
    bool bCoveUV=false,bDrain=false;
    int32 Tested=0;
    for (auto* Part:Parts)
    {
        TestTrue(TEXT("A KIT tile finish leaves the existing player collision untouched"),
            Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        if (const auto* Fit=Cast<UStaticMeshComponent>(Part))
        {
            bDrain=Fit->GetStaticMesh() && Fit->GetStaticMesh()->GetFName()==TEXT("Kit_FloorDrain_Kit_FloorDrain_LOD0")
                && Fit->GetComponentLocation().Equals(FVector(2167.5013,757.50732,0.),.001) && !Fit->CastShadow;
            continue;
        }
        auto* Draw=Cast<UDynamicMeshComponent>(Part);
        if (!Draw) continue;
        for (const auto& Case:Cases)
        {
            if (!Draw->ComponentHasTag(Case.Tag)) continue;
            ++Tested;
            const auto* Material=Draw->GetMaterial(0);
            TestTrue(TEXT("Each mesh uses the original cove, trim, or gutter material"),
                Material && Material->GetFName()==Case.Material);
            Draw->GetDynamicMesh()->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
            {
                const auto Bounds=Mesh.GetBounds();
                TestTrue(Case.Tag.ToString(),Mesh.TriangleCount()==Case.Triangles &&
                    Bounds.Min.Equals(Case.Min,.005) && Bounds.Max.Equals(Case.Max,.005));
                if (Case.Tag==TEXT("KitRowDeckCove"))
                {
                    const auto P=Mesh.Attributes()->PrimaryUV()->GetElement(3);
                    bCoveUV=P.Equals(FVector2f(1572.1f,.95f),.0001f) &&
                        Mesh.Attributes()->PrimaryNormals()->GetElement(3).Equals(FVector3f(-.06540315f,0,.99785894f),.0001f);
                }
            });
            break;
        }
    }
    TestEqual(TEXT("All per-role bounds and triangle counts match the original source replay"),Tested,5);
    TestTrue(TEXT("The cove carries the original world-aligned U, metre V and curved-face normal"),bCoveUV);
    TestTrue(TEXT("The 140 mm deck drain uses the imported mesh at the exact 150 mm world lattice offset"),bDrain);
    State.Reset();
    TestNull(TEXT("Unloading KIT releases its tile finish actor"),State.GetOwner());
    return !HasAnyErrors();
}

#endif
