#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellF1MeshGuard.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellF1MeshGuard,"FrontRooms.Structures.SP2.F1MeshGuard",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellF1MeshGuard::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the F1 service-gallery mesh guard"),World)) return false;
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

    FrontRoomsStructuresWellF1MeshGuard::FParts Art;
    if (!TestTrue(TEXT("The six F1 bays mount with their authored finishes"),
        FrontRoomsStructuresWellF1MeshGuard::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("The mesh guard preserves the existing physical strip"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    TestTrue(TEXT("Rays pass its wire panels, which they would take for boards"),Draw->bVisibleInRayTracing==0);
    const FName Materials[]={TEXT("M_Prop_StainlessSatin"),TEXT("M_Prop_WireMesh")};
    bool bOk=TestEqual(TEXT("Opaque frame and cutout wire occupy two original slots"),
        Draw->GetNumMaterials(), static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("F1 guard finish slot %d keeps the original material and blend mode"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==(Slot==0?BLEND_Opaque:BLEND_Masked));

    const auto* Wire=Draw->GetMaterial(1);
    if (!TestNotNull(TEXT("The authored masked wire finish is installed"),Wire)) return false;
    bOk &= TestTrue(TEXT("Cutout keeps the source 0.5 alpha threshold"),
        FMath::IsNearlyEqual(Wire->GetOpacityMaskClipValue(),.5f));
    bool bAlbedo=false,bNormal=false;
    for (const auto& Texture:Wire->GetReferencedTextures())
    {
        if (!Texture) continue;
        bAlbedo |= Texture->GetFName()==TEXT("WireMesh_A");
        bNormal |= Texture->GetFName()==TEXT("WireMesh_N");
    }
    bOk &= TestTrue(TEXT("The real wire alpha map and original woven normal map resolve in the native material"),
        bAlbedo && bNormal);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("All 1,320 authored vertices and 680 source triangles are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==1320 && Mesh->TriangleCount()==680)) return false;
    const auto& A=*Mesh->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[4]{};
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
    constexpr int32 ExpectedCounts[]={84,92,480,24};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("F1 post, tube, frame or wire batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("CD6C23F1A00C77846C879C6C2DEC45B053D6D404"),ESearchCase::IgnoreCase));
    bOk &= TestTrue(TEXT("Building twice retains the one visual mesh guard"),
        FrontRoomsStructuresWellF1MeshGuard::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    return bOk;
}

#endif
