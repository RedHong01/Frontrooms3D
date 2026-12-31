#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresKitRow.h"
#include "../../../UnrealCore/FrontRoomsStructuresKitRowPhysical.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UDynamicMesh.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKitRowDryGeometry,"FrontRooms.Structures.KitRow.DryGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKitRowDryGeometry::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresKitRow;
    using namespace Source;

    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("World with native KIT collision"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FrontRoomsStructuresKitRow::FScene Scene;
    ON_SCOPE_EXIT
    {
        Scene.Reset();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    if (!TestTrue(TEXT("Both native halls mount using source materials and fittings"),Scene.Build(*World))) return false;
    const auto* Owner=Scene.GetOwner();
    if (!TestNotNull(TEXT("KIT scene owner"),Owner)) return false;

    TArray<UBoxComponent*> Collision;
    TArray<UStaticMeshComponent*> Hardware;
    TArray<UDynamicMeshComponent*> Draw;
    Owner->GetComponents(Collision);
    Owner->GetComponents(Hardware);
    Owner->GetComponents(Draw);
    TestEqual(TEXT("Both halls registered every planned collision element"),Collision.Num(),int32(Physical(Hall::Level0).size()+Physical(Hall::Tile).size()));
    TestTrue(TEXT("Original imported fittings are mounted as render-only static meshes"),Hardware.Num()>0 &&
        Hardware.ContainsByPredicate([](const UStaticMeshComponent* Part)
        { return Part->GetStaticMesh() && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision; }));

    TSet<FString> Used;
    for (auto* Component:Draw)
    {
        TestTrue(TEXT("Draw batches keep collision on exclusive physical shapes"),Component->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        bool bWire=false;
        Component->GetDynamicMesh()->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            if (!Mesh.HasAttributes()||!Mesh.Attributes()->GetMaterialID()) return;
            for (int32 Id:Mesh.TriangleIndicesItr())
            {
                const int32 Slot=Mesh.Attributes()->GetMaterialID()->GetValue(Id);
                if (const auto* Material=Component->GetMaterial(Slot))
                {
                    Used.Add(Material->GetName());
                    bWire|=Material->GetFName()==TEXT("M_Prop_WireMesh");
                }
            }
        });
        TestEqual(TEXT("Wire mesh, and nothing else, stays out of the rays, which would take it for a board"),Component->bVisibleInRayTracing==0,bWire);
    }
    for (const TCHAR* Required:{TEXT("M_L0_Wallpaper"),TEXT("M_L0_Carpet"),TEXT("M_L0_Ceiling"),
        TEXT("M_Prop_PoolTile_FieldMesh"),TEXT("M_Prop_PoolTile_Nosing"),TEXT("M_Glass_Window"),TEXT("M_Prop_WireMesh"),
        TEXT("M_Prop_WoodOak"),TEXT("M_Prop_Fireproofing")})
        TestTrue(FString::Printf(TEXT("The scene actually draws %s"),Required),Used.Contains(Required));

    auto Ray=[&](Point A,Point B,FHitResult& Hit)
    {
        return World->LineTraceSingleByChannel(Hit,ToWorld(A),ToWorld(B),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsKitDry),false));
    };

    int32 StairSamples=0,StairHits=0;
    for (auto Which:{Hall::Level0,Hall::Tile})
    {
        const float Z=HallZ(Which);
        for (int K=1;K<=6;++K)
        {
            const float X=(2*K-.5f)*Cell;
            FHitResult Hit;
            TestTrue(FString::Printf(TEXT("Native hall %d has original plinth %d height"),int32(Which),K),
                Ray({X,2.f,Z+7.5f},{X,-.5f,Z+7.5f},Hit) && FMath::IsNearlyEqual(ToLocal(Hit.ImpactPoint).y,.30f*K,.005f));
        }
        for (const auto& Op:Build(Which))
        {
            const auto* F=std::get_if<Flight>(&Op);
            if (!F) continue;
            const auto S=Steps(*F);
            const auto Start=F->edge-F->up*(S.count*Tread);
            for (int32 I=0;I<S.count;++I)
            {
                const float Alpha=(I+.5f)/S.count;
                auto P=Start+(F->edge-Start)*Alpha;
                P.y=F->low+(F->high-F->low)*Alpha;
                ++StairSamples;
                FHitResult Hit;
                if (Ray(P+Up*.10f,P-Up*.22f,Hit) && FMath::IsNearlyEqual(ToLocal(Hit.ImpactPoint).y,P.y,.009f)) ++StairHits;
            }
        }
        FHitResult Void,Wall;
        TestTrue(TEXT("The actual cut has no floor at grade and exposes its original lower room"),
            Ray({37.5f,.30f,Z+4.5f},{37.5f,-6.f,Z+4.5f},Void) && FMath::IsNearlyEqual(ToLocal(Void.ImpactPoint).y,BelowY(Which),.01f));
        TestTrue(TEXT("South, north, west and east native guards protect the cut"),
            Ray({37.5f,.60f,Z+2.4f},{37.5f,.60f,Z+3.1f},Wall) &&
            Ray({37.5f,.60f,Z+6.6f},{37.5f,.60f,Z+5.9f},Wall) &&
            Ray({35.4f,.60f,Z+4.5f},{36.1f,.60f,Z+4.5f},Wall) &&
            Ray({39.6f,.60f,Z+4.5f},{38.9f,.60f,Z+4.5f},Wall));
        TestTrue(TEXT("South-facing plinth 6 guard blocks direct access and the 12-riser ramp is in its own cell"),
            Ray({34.5f,1.9f,Z+5.6f},{34.5f,1.9f,Z+6.2f},Wall));
    }
    TestEqual(TEXT("The source generated all 88 sampled nosing positions across both halls"),StairSamples,88);
    TestEqual(TEXT("Chaos supports every sampled position"),StairHits,StairSamples);
    return !HasAnyErrors();
}

#endif