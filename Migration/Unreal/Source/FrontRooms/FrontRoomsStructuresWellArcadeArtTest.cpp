#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellArcadeArt.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellArcadeDryArt,"FrontRooms.Structures.SP2.ArcadeDryArt",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellArcadeDryArt::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the original three-arch wall"),World)) return false;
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

    FrontRoomsStructuresWellArcadeArt::FParts Art;
    if (!TestTrue(TEXT("The original arcade heads and piers mount without a fallback"),
        FrontRoomsStructuresWellArcadeArt::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("The visible arcade uses the existing structural collision"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    bool bOk=TestTrue(TEXT("Both slots resolve to the existing imported opaque tile assets"),
        Draw->GetNumMaterials()==2 && Draw->GetMaterial(0) && Draw->GetMaterial(1) &&
        Draw->GetMaterial(0)->GetFName()==TEXT("M_Prop_PoolTile_FieldMesh") &&
        Draw->GetMaterial(1)->GetFName()==TEXT("M_Prop_PoolTile_Field108Mesh"));

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("All 2,744 original vertices and 3,306 source triangles are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==2744 && Mesh->TriangleCount()==3306)) return false;
    const auto& A=*Mesh->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[6]{};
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
    AddInfo(FString::Printf(TEXT("SP2 arcade art source-ordered digest %s; head 1 %d+%d, head 2 %d+%d, head 3 %d, piers %d."),
        *Observed.ToString(),BatchCounts[0],BatchCounts[1],BatchCounts[2],BatchCounts[3],BatchCounts[4],BatchCounts[5]));
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("8FEA174B86C49A7025B680272D0B1EB63C998A32"),ESearchCase::IgnoreCase));
    bOk &= TestTrue(TEXT("Building twice leaves one art component and the existing physical wall untouched"),
        FrontRoomsStructuresWellArcadeArt::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    return bOk;
}

#endif
