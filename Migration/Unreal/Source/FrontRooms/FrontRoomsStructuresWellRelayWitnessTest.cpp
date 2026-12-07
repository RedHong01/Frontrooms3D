#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellRelayWitness.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellF1RelayWitness,"FrontRooms.Structures.SP2.F1RelayWitness",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellF1RelayWitness::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An Unreal world hosts the original static Relay sightline witness"),World)) return false;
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

    FrontRoomsStructuresWellRelayWitness::FParts Art;
    if (!TestTrue(TEXT("The original stock Unity capsule and head mount"),
        FrontRoomsStructuresWellRelayWitness::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("The sightline mount leaves SP2's collision unchanged"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    bool bOk=TestTrue(TEXT("The witness uses the shared opaque scene 4 material"),
        Draw->GetNumMaterials()==1 && Draw->GetMaterial(0) &&
        Draw->GetMaterial(0)->GetFName()==TEXT("M_SP3RelayWitness") && Draw->GetMaterial(0)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("The original capsule and sphere keep 1,065 vertices and 1,600 triangles"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==1065 && Mesh->TriangleCount()==1600)) return false;
    const auto Bounds=Mesh->GetBounds();
    const FVector Centre=(Bounds.Min+Bounds.Max)*.5;
    bOk &= TestTrue(TEXT("The witness stands on F1 at the source plan anchor and reaches 2.05 m"),
        FMath::IsNearlyEqual(Centre.X,1050.,.01) && FMath::IsNearlyEqual(Centre.Y,1630.,.01) &&
        FMath::IsNearlyEqual(Bounds.Min.Z,900.,.01) && FMath::IsNearlyEqual(Bounds.Max.Z,1105.,.01));
    const auto& A=*Mesh->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[2]{};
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
    constexpr int32 ExpectedCounts[]={832,768};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("Original witness body/head batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("8CD6ED690383A3BEA0658AF868FDE92473A3C546"),ESearchCase::IgnoreCase));
    bOk &= TestTrue(TEXT("Building twice retains the one stationary sightline mesh"),
        FrontRoomsStructuresWellRelayWitness::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    return bOk;
}

#endif
