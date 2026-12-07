#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellF2GlassGuard.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellF2GlassGuard,"FrontRooms.Structures.SP2.F2GlassGuardHardware",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellF2GlassGuard::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the F2 west gallery and bridge rail hardware"),World)) return false;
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

    FrontRoomsStructuresWellF2GlassGuard::FParts Art;
    if (!TestTrue(TEXT("F2 guard hardware mounts with original shoes, caps, gaskets and fittings"),
        FrontRoomsStructuresWellF2GlassGuard::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("The guard hardware leaves original glass and collision untouched"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    const FName Materials[]={TEXT("M_Prop_StructTrim"),TEXT("M_Prop_Rubber")};
    bool bOk=TestEqual(TEXT("The two authored sweep finishes are installed"),
        Draw->GetNumMaterials(), static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("F2 glazing hardware finish slot %d is the original opaque material"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("F2 keeps the 840 Metal and EPDM triangles with no glass overlay"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==1404 && Mesh->TriangleCount()==840)) return false;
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
    constexpr int32 ExpectedCounts[]={264,144,432};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("F2 shoe, gasket or cap-rail batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("A4EC90DA358064F250259049574C89D68E57034F"),ESearchCase::IgnoreCase));
    const auto* Ends=Art.ShoeEnds.Get();
    if (!TestTrue(TEXT("The twelve original stainless shoe ends share the imported fitting batch"),
        Ends && Ends->GetAttachParent()==Root && Ends->GetInstanceCount()==12 &&
        Ends->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Ends->CastShadow &&
        Ends->GetStaticMesh() &&
        Ends->GetStaticMesh()->GetFName()==TEXT("Kit_GlassShoe_EndCap_Stainless_Kit_GlassShoe_EndCap_LOD0") &&
        Ends->GetMaterial(0) && Ends->GetMaterial(0)->GetFName()==TEXT("M_Prop_StainlessSatin"))) return false;
    const FVector Dimensions=Ends->GetStaticMesh()->GetBounds().BoxExtent*2.;
    bOk &= TestTrue(TEXT("The fitting keeps the 66 mm shoe width and 106 mm height"),
        Dimensions.Equals(FVector(6.6,.334272,10.6),.03));

    const double North[]={900.,1200.,1200.,1275.,1425.,1500.,1500.,1800.,1280.,1280.,1420.,1420.};
    const double East[]={592.,592.,592.,592.,592.,592.,592.,592.,600.,1500.,600.,1500.};
    for (int32 Index=0;Index<Ends->GetInstanceCount();++Index)
    {
        FTransform Xf=FTransform::Identity;
        if (!Ends->GetInstanceTransform(Index,Xf,false)) return false;
        const FVector Side=Xf.GetRotation().RotateVector(FVector::RightVector);
        const FVector Expected=(Index<8?FVector::ForwardVector:FVector::RightVector)*(Index%2==0?-1.:1.);
        bOk &= TestTrue(FString::Printf(TEXT("F2 end cap %d preserves the source pivot and outward direction"),Index),
            Xf.GetLocation().Equals(FVector(North[Index],East[Index],1290.),.002) &&
            Side.Equals(Expected,UE_KINDA_SMALL_NUMBER));
    }
    bOk &= TestTrue(TEXT("Building twice preserves one hardware mesh and the same actual fitting batch"),
        FrontRoomsStructuresWellF2GlassGuard::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw &&
        Art.ShoeEnds.Get()==Ends && Ends->GetInstanceCount()==12);
    return bOk;
}

#endif
