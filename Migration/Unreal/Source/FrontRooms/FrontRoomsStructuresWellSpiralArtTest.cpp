#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellSpiralArt.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellSpiralDryArt,"FrontRooms.Structures.SP2.SpiralDryArt",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellSpiralDryArt::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the original B4-L art"),World)) return false;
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

    FrontRoomsStructuresWellSpiralArt::FParts Art;
    if (!TestTrue(TEXT("The original tiled steps and both ribbons mount without a fallback"),
        FrontRoomsStructuresWellSpiralArt::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    const auto CheckVariant=[&](bool bToday)
    {
        if (!TestTrue(TEXT("The visible spiral only renders, leaving the verified gameplay contact separate"),
            Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
            return false;
        bool bOk=TestTrue(TEXT("The selected finish uses the original tile and nosing materials"),
            Draw->GetNumMaterials()==2 && Draw->GetMaterial(0) && Draw->GetMaterial(1) &&
            Draw->GetMaterial(0)->GetFName()==TEXT("M_Prop_PoolTile_FieldMesh") &&
            Draw->GetMaterial(1)->GetFName()==(bToday ? TEXT("M_RoutePoolNosing") : TEXT("M_Prop_PoolTile_Nosing")));

        const auto* Mesh=Draw->GetMesh();
        if (!TestTrue(TEXT("All vertices and triangles of the original variant are installed"),
            Art.bToday==bToday && Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==(bToday ? 2464 : 7826) &&
            Mesh->TriangleCount()==(bToday ? 1232 : 6228))) return false;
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
        AddInfo(FString::Printf(TEXT("SP2 spiral art source-ordered digest %s; treads %d, nosing %d, outer %d, inner %d."),
            *Observed.ToString(),BatchCounts[0],BatchCounts[1],BatchCounts[2],BatchCounts[3]));
        bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
            Observed.ToString().Equals(bToday ? TEXT("CE4EE6EBDC4997F8785ED0E15DC984EDD9377965") :
                TEXT("1912B2957385E5DC1B07501E909FF9E930BAB0E7"),ESearchCase::IgnoreCase));
        return bOk;
    };

    bool bOk=CheckVariant(false);
    bOk &= TestTrue(TEXT("TODAY swaps into the same render-only component"),
        FrontRoomsStructuresWellSpiralArt::Build(*Owner,*Root,Art,true) && Art.Draw.Get()==Draw);
    bOk &= CheckVariant(true);
    bOk &= TestTrue(TEXT("A repeat TODAY build keeps one art component"),
        FrontRoomsStructuresWellSpiralArt::Build(*Owner,*Root,Art,true) && Art.Draw.Get()==Draw);
    bOk &= TestTrue(TEXT("The default NEW geometry can be restored in place"),
        FrontRoomsStructuresWellSpiralArt::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw);
    bOk &= CheckVariant(false);
    return bOk;
}

#endif
