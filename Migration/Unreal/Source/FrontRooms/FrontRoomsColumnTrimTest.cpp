#include "FrontRoomsProceduralWorld.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsShellDetailTest.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "UDynamicMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsColumnTrimTest,"FrontRooms.Structures.OfficeColumnTrim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsColumnTrimTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    const FFrontRoomsScopedShellDetail Plain(false);    // the boxes and the strip that the detail stands on
    FString Error;
    FFrontRoomsModuleCatalog Catalog;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(),Catalog,Error)) { AddError(Error); return false; }
    constexpr int Seed=2554;
    MapGenerator Generator(Catalog.Settings(Seed),Catalog.Modules);
    GridCoord Coordinate{};
    TArray<FTransform> Coves,Beams;
    for (int Y=-8; Y<=8 && Beams.IsEmpty(); ++Y)
    for (int X=-8; X<=8 && Beams.IsEmpty(); ++X)
    {
        Coordinate={X,Y};
        const auto Data=Generator.Generate(Coordinate,0,1);
        Coves.Reset();
        for (int J=0; J<8; ++J)
        for (int I=0; I<8; ++I)
        {
            const auto V=I+J*9;
            if (!Data.pillar[V]) continue;
            const auto Style=Data.pillarStyle[V];
            const double Width=Style&ChunkSnapshot::ColumnLarge ? 90. : 60.;
            const FVector Centre(J*300.,I*300.,0.);
            Coves.Emplace(FQuat::Identity,Centre+FVector(0,0,5),FVector(Width+1.2,Width+1.2,10.)/100.);
            const auto Zone=Generator.ZoneOf({X*8+I,Y*8+J});
            if (Zone.theme!=ZoneTheme::Office) continue;
            const double Z=MapConstants::CeilingMeters(Zone.height)*100.-17.5;
            if (Style&ChunkSnapshot::ColumnBeamEast)
                Beams.Emplace(FQuat::Identity,Centre+FVector(0,300.,Z),FVector(Width,600.-Width,35.)/100.);
            if (Style&ChunkSnapshot::ColumnBeamNorth)
                Beams.Emplace(FQuat::Identity,Centre+FVector(300.,0,Z),FVector(600.-Width,Width,35.)/100.);
        }
    }
    if (!TestTrue(TEXT("Pinned generator supplies Office bulkheads and their column bases"),!Beams.IsEmpty() && !Coves.IsEmpty())) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!World) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Runtime=World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed=Seed;
    Runtime->bUseAuthoredModules=true;
    Runtime->bFollowPlayer=false;
    Runtime->ChunkRadius=0;
    if (!Runtime->RefreshAtWorldLocation(FVector((Coordinate.y+.5)*2400.,(Coordinate.x+.5)*2400.,90.))) return false;
    const auto MatchesParent=[](UMaterialInterface* Material,const FName& Name)
    {
        while (Material && Material->GetFName()!=Name)
        {
            const auto* Instance=Cast<UMaterialInstance>(Material);
            Material=Instance?Instance->Parent.Get():nullptr;
        }
        return Material!=nullptr;
    };
    const auto Verify=[&](FName Tag,FName Parent,const TArray<FTransform>& Expected)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Runtime);
        auto** Found=Components.FindByPredicate([&](const auto* C){return C->ComponentHasTag(Tag);});
        if (!TestTrue(*Tag.ToString(),Found!=nullptr)) return;
        auto* Mesh=*Found;
        TestTrue(TEXT("Source surface bound through actual UE material"),MatchesParent(Mesh->GetMaterial(0),Parent));
        TestTrue(TEXT("Trim and bulkhead are render-only in the source"),Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        TestEqual(TEXT("Source draw count"),Mesh->GetInstanceCount(),Expected.Num());
        for (int I=0; I<FMath::Min(Mesh->GetInstanceCount(),Expected.Num()); ++I)
        {
            FTransform Pose;
            Mesh->GetInstanceTransform(I,Pose,false);
            if (!Pose.Equals(Expected[I],.0001))
            {
                AddError(TEXT("Unexpected column trim pose or size: ")+Pose.ToString()+TEXT(" expected ")+Expected[I].ToString());
                break;
            }
        }
    };
    Verify(TEXT("FrontRooms.ColumnCove"),TEXT("M_Cove_Base"),Coves);
    Verify(TEXT("FrontRooms.ColumnBulkhead"),TEXT("M_Office_Wall"),Beams);
    const auto FindWallBase = [&]() -> UDynamicMeshComponent*
    {
        TInlineComponentArray<UDynamicMeshComponent*> Parts(Runtime);
        for (auto* Part : Parts)
            if (Part->ComponentHasTag(TEXT("FrontRooms.OfficeWallBase"))) return Part;
        return nullptr;
    };
    UDynamicMeshComponent* Base = FindWallBase();
    if (!TestNotNull(TEXT("Office chunk builds its wall cove in the streamed world"), Base)) return false;
    const FVector ChunkOffset(Coordinate.y*2400., Coordinate.x*2400., 0.);
    const int32 TriangleCount = Base->GetDynamicMesh()->GetTriangleCount();
    TestTrue(TEXT("Generated cove has geometry"), TriangleCount > 0);
    TestTrue(TEXT("Wall cove uses the rubber source material"), MatchesParent(Base->GetMaterial(0), TEXT("M_Cove_Base")));
    TestTrue(TEXT("Wall cove is positioned in the owning chunk"), Base->GetRelativeLocation().Equals(ChunkOffset));
    TestTrue(TEXT("Wall cove does not obstruct walking"), Base->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TWeakObjectPtr<UDynamicMeshComponent> RetiredBase(Base);
    if (!Runtime->RefreshAtWorldLocation(ChunkOffset + FVector(12100., 12100., 90.))) return false;
    TestFalse(TEXT("Streaming out releases the original wall cove mesh"), RetiredBase.IsValid());
    if (!Runtime->RefreshAtWorldLocation(ChunkOffset + FVector(1200., 1200., 90.))) return false;
    UDynamicMeshComponent* RebuiltBase = FindWallBase();
    if (!TestNotNull(TEXT("Returning to the Office regenerates the cove"), RebuiltBase)) return false;
    TestEqual(TEXT("Wall cove mesh survives stream round trip"), RebuiltBase->GetDynamicMesh()->GetTriangleCount(), TriangleCount);
    AddInfo(FString::Printf(TEXT("Verified %d column bases, %d office bulkheads and a %d-triangle streamed wall cove"),
        Coves.Num(), Beams.Num(), TriangleCount));
    return !HasAnyErrors();
}
#endif
