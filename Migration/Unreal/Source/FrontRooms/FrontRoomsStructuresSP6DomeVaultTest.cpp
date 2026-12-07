#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeVault.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP6DomeVault,"FrontRooms.Structures.SP6.DomeVault",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP6DomeVault::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the D4 saucer vault"),World)) return false;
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

    FrontRoomsStructuresSP6DomeVault::FParts Art;
    if (!TestTrue(TEXT("The tiled D4 vault and original slab contact mount"),
        FrontRoomsStructuresSP6DomeVault::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    const auto* Contact=Art.SlabContact.Get();
    if (!TestTrue(TEXT("The vault and shaft draw without collision and only the slab collider is registered"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        Contact && Contact->GetAttachParent()==Root && !Contact->IsVisible() && Contact->IsRegistered() &&
        Contact->GetBodySetup() && Contact->GetBodySetup()->CollisionTraceFlag==CTF_UseComplexAsSimple &&
        !Contact->GetBodySetup()->bDoubleSidedGeometry)) return false;

    const FName Materials[]={TEXT("M_Prop_PoolTile_FieldMesh"),TEXT("M_Prop_PoolTile_Field75Mesh")};
    bool bOk=TestEqual(TEXT("The source vault and shaft keep the 150 and 75 mm tile slots"),
        Draw->GetNumMaterials(),static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("SP6 vault tile slot %d is the actual opaque finish"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    const auto* Slab=Contact->GetMesh();
    if (!TestTrue(TEXT("All authored render surfaces and the 48 physical top sectors are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==24568 && Mesh->TriangleCount()==12854 &&
        Slab && Slab->HasAttributes() && Slab->VertexCount()==192 && Slab->TriangleCount()==96)) return false;
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    int32 BatchCounts[5]{};
    for (const auto* Part:{Mesh,Slab})
    {
        const auto& A=*Part->Attributes();
        for (const int32 I:Part->TriangleIndicesItr())
        {
            const int32 Batch=Part->GetTriangleGroup(I);
            const int32 Slot=A.GetMaterialID()->GetValue(I);
            if (Batch<0 || Batch>=UE_ARRAY_COUNT(BatchCounts)) return false;
            ++BatchCounts[Batch];
            const auto Vertices=Part->GetTriangle(I);
            const auto UVs=A.PrimaryUV()->GetTriangle(I);
            const auto Normals=A.PrimaryNormals()->GetTriangle(I);
            Write(Batch);
            Write(Slot);
            for (int32 Corner=0;Corner<3;++Corner)
            {
                const FVector P=Part->GetVertex(Vertices[Corner]);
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
    }
    FSHAHash Observed;
    Digest.Final();
    Digest.GetHash(Observed.Hash);
    constexpr int32 ExpectedCounts[]={192,11662,700,300,96};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("SP6 slab, vault, shaft, lid or contact batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("DDB41E735A4FDE9636D4F7746F211770DFA18411"),ESearchCase::IgnoreCase));
    const auto TraceTop=[&](double Radius, double Angle, bool bExpectSlab)
    {
        const FVector Top((42.+Radius*FMath::Sin(Angle))*100.,(3.+Radius*FMath::Cos(Angle))*100.,800.);
        FHitResult Hit;
        const bool bHit=World->LineTraceSingleByChannel(Hit,Top,FVector(Top.X,Top.Y,320.),ECC_Visibility);
        return bExpectSlab ? bHit && Hit.GetComponent()==Contact &&
            FMath::IsNearlyEqual(Hit.ImpactPoint.Z,376.,.01) && Hit.ImpactNormal.Z>.99 : !bHit;
    };
    const double MidWedge=6.5*(2.*UE_DOUBLE_PI/48.);
    const double ChordRadius=6.*FMath::Cos(UE_DOUBLE_PI/48.);
    bOk &= TestTrue(TEXT("The roof contact has the real inscribed 48-sided opening and no spherical shell or lid collision"),
        TraceTop(0.,0.,false) && TraceTop(3.,MidWedge,false) &&
        TraceTop(ChordRadius-.008,MidWedge,false) && TraceTop(ChordRadius+.006,MidWedge,true) &&
        TraceTop(6.2,MidWedge,true) && TraceTop(9.,MidWedge,false));
    bOk &= TestTrue(TEXT("Building twice retains the same shell and top-contact components"),
        FrontRoomsStructuresSP6DomeVault::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw && Art.SlabContact.Get()==Contact);
    const auto* Today=Art.TodayDraw.Get();
    if (!TestTrue(TEXT("D4 TODAY uses the original untiled-course envelope and only the existing 150 mm tile"),
        Today && Today->GetMesh() && Today->GetMesh()->VertexCount()==3824 && Today->GetMesh()->TriangleCount()==1912 &&
        Today->GetMaterial(0)==Draw->GetMaterial(0) && Today->GetNumMaterials()==1 &&
        Today->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;
    bOk &= TestTrue(TEXT("NEW is the initial D4 draw"),Draw->GetVisibleFlag() && !Today->GetVisibleFlag());
    FSHA1 OldDigest;
    const auto OldWrite=[&](const auto& Value)
    {
        OldDigest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    const auto& Old=*Today->GetMesh();
    const auto& Attr=*Old.Attributes();
    for (const int32 I:Old.TriangleIndicesItr())
    {
        const int32 Group=Old.GetTriangleGroup(I),Slot=Attr.GetMaterialID()->GetValue(I);
        OldWrite(Group);
        OldWrite(Slot);
        const auto Vertices=Old.GetTriangle(I);
        const auto UVs=Attr.PrimaryUV()->GetTriangle(I);
        const auto Normals=Attr.PrimaryNormals()->GetTriangle(I);
        for (int32 J=0;J<3;++J)
        {
            const auto P=Old.GetVertex(Vertices[J]);
            const auto N=Attr.PrimaryNormals()->GetElement(Normals[J]);
            const auto UV=Attr.PrimaryUV()->GetElement(UVs[J]);
            OldWrite(P.X); OldWrite(P.Y); OldWrite(P.Z);
            OldWrite(N.X); OldWrite(N.Y); OldWrite(N.Z);
            OldWrite(UV.X); OldWrite(UV.Y);
        }
    }
    FSHAHash OldObserved;
    OldDigest.Final();
    OldDigest.GetHash(OldObserved.Hash);
    bOk &= TestTrue(TEXT("TODAY positions, normals, UV metres and source winding match pinned C# geometry"),
        OldObserved.ToString().Equals(TEXT("3e3d941783537c660546c40661c380c1f84a69fd"),ESearchCase::IgnoreCase));
    Art.SetAssetsToday(true);
    bOk &= TestTrue(TEXT("TODAY swaps only view geometry and the same tested slab retains both edge ray results"),
        Today->GetVisibleFlag() && !Draw->GetVisibleFlag() && Art.SlabContact.Get()==Contact &&
        TraceTop(ChordRadius-.008,MidWedge,false) && TraceTop(ChordRadius+.006,MidWedge,true));
    Art.SetAssetsToday(false);
    bOk &= TestTrue(TEXT("NEW restores the original visible piece with the same two physical results"),
        Draw->GetVisibleFlag() && !Today->GetVisibleFlag() && Art.SlabContact.Get()==Contact &&
        TraceTop(ChordRadius-.008,MidWedge,false) && TraceTop(ChordRadius+.006,MidWedge,true));
    return bOk;
}

#endif
