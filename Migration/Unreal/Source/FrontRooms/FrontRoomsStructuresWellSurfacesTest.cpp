#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellSurfaces.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UDynamicMesh.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2UpperSurfaces,"FrontRooms.Structures.SP2.FourDrySurfaces",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2UpperSurfaces::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresWellSurfaces;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Independent render world for the original dry three upper floors"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if(!TestNotNull(TEXT("Visible SP2 dry shell owner"),Owner))return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->SetRelativeLocation(SourceSite);
    Root->RegisterComponent();

    FParts Actual;
    if(!TestTrue(TEXT("Build the original upper plates with imported materials"),BuildDryShell(*Owner,*Root,Actual)))return false;
    TestEqual(TEXT("The lower tile hall and six original upper draw batches are present"),Actual.Batches.Num(),7);

    const TArray<FString> ExpectedWalls={TEXT("M_RunB_BlockUpper"),TEXT("M_Office_Wall"),TEXT("M_L0_Wallpaper")};
    const TArray<FString> ExpectedFloors={TEXT("M_RunB_FloorWax"),TEXT("M_Office_Carpet"),TEXT("M_L0_Carpet")};
    const TArray<FString> ExpectedCeilings={TEXT("M_RunB_Soffit"),TEXT("M_Office_Ceiling"),TEXT("M_L0_Ceiling")};
    for(const FBatch& Draw:Actual.Batches)
    {
        if(!TestTrue(TEXT("Each dry shell section uses the physics-only source collision paired at runtime"),
            !Draw.Pieces.IsEmpty() && !Draw.Pieces.ContainsByPredicate([](const UDynamicMeshComponent* Piece)
                {return Piece->GetCollisionEnabled()!=ECollisionEnabled::NoCollision;})))return false;
        TSet<FString> Used;
        for(const UDynamicMeshComponent* Piece:Draw.Pieces)Piece->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            if(!Mesh.HasAttributes() || !Mesh.Attributes()->GetMaterialID())return;
            for(int32 Triangle:Mesh.TriangleIndicesItr())
            {
                const int32 Slot=Mesh.Attributes()->GetMaterialID()->GetValue(Triangle);
                if(const auto* Material=Piece->GetMaterial(Slot))Used.Add(Material->GetName());
            }
        });
        if(Draw.Storey==0)
            TestTrue(TEXT("The ground level is using the original Field porcelain"),Used.Num()==1 && Used.Contains(TEXT("M_Prop_PoolTile_Field")));
        else if(Draw.bGlazing)
            TestTrue(TEXT("True imported glazing is the only used slot in the transparent batch"),
                Used.Num()==1 && Used.Contains(TEXT("M_Glass_Window")));
        else
        {
            const int32 Layer=Draw.Storey-1;
            TestTrue(TEXT("The actual triangles use wall, floor and ceiling materials for their authored floor"),
                ExpectedWalls.IsValidIndex(Layer) && Used.Contains(ExpectedWalls[Layer]) &&
                Used.Contains(ExpectedFloors[Layer]) && Used.Contains(ExpectedCeilings[Layer]) && !Used.Contains(TEXT("M_Glass_Window")));
        }
    }
    return !HasAnyErrors();
}

#endif
