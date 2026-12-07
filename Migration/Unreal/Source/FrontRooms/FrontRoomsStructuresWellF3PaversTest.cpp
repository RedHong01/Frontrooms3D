#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellF3Pavers.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellF3Pavers,"FrontRooms.Structures.SP2.F3GlassPavers",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellF3Pavers::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the authored F3 E7 glass floor"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A separate district owner mounts art"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresWellF3Pavers::FParts Art;
    if (!TestTrue(TEXT("The F3 E7 glass pavers and aluminium accents mount"),
        FrontRoomsStructuresWellF3Pavers::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("The source glass and grid add no collision and cast no shadows"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Draw->CastShadow))
        return false;
    const FName Materials[]={TEXT("M_Prop_GlassBlock"),TEXT("M_Trans_AluminiumSatin")};
    bool bOk=TestEqual(TEXT("Desktop glass and the aluminium T-grid and trim use the original two finishes"),
        Draw->GetNumMaterials(), static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("F3 E7 finish slot %d is the original opaque material"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("All 21,864 authored vertices and 10,572 source triangles are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==21864 && Mesh->TriangleCount()==10572)) return false;
    const auto& A=*Mesh->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[3]{};
    for (const int32 I : Mesh->TriangleIndicesItr())
    {
        const int32 Batch=Mesh->GetTriangleGroup(I);
        const int32 Slot=A.GetMaterialID()->GetValue(I);
        if (Batch<0 || Batch>=UE_ARRAY_COUNT(BatchCounts)) return false;
        ++BatchCounts[Batch];
        const auto Vertices=Mesh->GetTriangle(I);
        const auto UVs=A.PrimaryUV()->GetTriangle(I);
        const auto Normals=A.PrimaryNormals()->GetTriangle(I);
        Write(Batch);
        Write(Slot);
        for (int32 Corner=0;Corner<3;++Corner)
        {
            const FVector P=Mesh->GetVertex(Vertices[Corner]);
            const FVector2f UV=A.PrimaryUV()->GetElement(UVs[Corner]);
            const FVector3f N=A.PrimaryNormals()->GetElement(Normals[Corner]);
            Write(P.X);
            Write(P.Y);
            Write(P.Z);
            Write(N.X);
            Write(N.Y);
            Write(N.Z);
            Write(UV.X);
            Write(UV.Y);
        }
    }
    FSHAHash Observed;
    Digest.Final();
    Digest.GetHash(Observed.Hash);
    constexpr int32 ExpectedCounts[]={10080,480,12};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("F3 E7 paver, grid or trim batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("E160E37238B989C76763B7A82879AB5F354C05EE"),ESearchCase::IgnoreCase));
    bOk &= TestTrue(TEXT("Building twice retains the one E7 mesh"),
        FrontRoomsStructuresWellF3Pavers::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    bOk &= TestTrue(TEXT("The source phone tier switches only the authored glass slot"),
        FrontRoomsStructuresWellF3Pavers::Build(*Owner,*Root,Art,true) && Art.Draw.Get()==Draw &&
        Draw->GetMesh()==Mesh && Draw->GetMaterial(0) && Draw->GetMaterial(0)->GetFName()==TEXT("M_Prop_GlassBlock_Phone") &&
        Draw->GetMaterial(0)->GetBlendMode()==BLEND_Opaque && Draw->GetMaterial(1)->GetFName()==Materials[1]);
    return bOk;
}

#endif
