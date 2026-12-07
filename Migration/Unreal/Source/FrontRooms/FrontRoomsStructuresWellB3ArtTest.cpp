#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellB3Art.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellB3DryStairArt,"FrontRooms.Structures.SP2.B3DryStairArt",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellB3DryStairArt::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the authored B3 stair"),World)) return false;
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

    FrontRoomsStructuresWellB3Art::FParts Art;
    if (!TestTrue(TEXT("The eight B3 flights and landings mount with their authored finishes"),
        FrontRoomsStructuresWellB3Art::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("B3 art adds no collision"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    const FName Materials[]={TEXT("M_Prop_PoolTile_FieldMesh"),TEXT("M_Prop_PoolTile_Nosing"),
        TEXT("M_Stair_Slab"),TEXT("M_Prop_StructTrim")};
    bool bOk=TestEqual(TEXT("The lower and upper treads and nosings use four real finish slots"),
        Draw->GetNumMaterials(), static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("B3 finish slot %d is the original opaque material"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("All 15,282 authored vertices and 9,160 source triangles are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==15282 && Mesh->TriangleCount()==9160)) return false;
    const auto& A=*Mesh->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[8]{};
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
    constexpr int32 ExpectedCounts[]={2832,192,48,960,4176,384,48,520};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("B3 tread, waist, landing and nosing batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("647DCF36157E18B33F59D22EE3E258F5C7B1D546"),ESearchCase::IgnoreCase));
    bOk &= TestTrue(TEXT("Building twice retains the one visual stair component"),
        FrontRoomsStructuresWellB3Art::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    return bOk;
}

#endif
