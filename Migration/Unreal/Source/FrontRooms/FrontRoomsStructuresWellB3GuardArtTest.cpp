#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellB3GuardArt.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP2WellB3DryGuardArt,"FrontRooms.Structures.SP2.B3DryGuardArt",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP2WellB3DryGuardArt::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native test world hosts the authored B3 scissor walls and guard"),World)) return false;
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

    FrontRoomsStructuresWellB3GuardArt::FParts Art;
    if (!TestTrue(TEXT("The four B3 scissor walls and top guard mount with authored finishes"),
        FrontRoomsStructuresWellB3GuardArt::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Draw=Art.Draw.Get();
    if (!TestTrue(TEXT("B3 walls and rails add no collision"),
        Draw && Draw->GetAttachParent()==Root && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;
    const FName Materials[]={TEXT("M_Prop_PoolTile_FieldMesh"),TEXT("M_RunB_BlockUpper"),
        TEXT("M_Office_Wall"),TEXT("M_Prop_StainlessSatin")};
    bool bOk=TestEqual(TEXT("The two tiled walls, Run wall, Office wall and guard use four original slots"),
        Draw->GetNumMaterials(), static_cast<int32>(UE_ARRAY_COUNT(Materials)));
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(Materials);++Slot)
        bOk &= TestTrue(FString::Printf(TEXT("B3 finish slot %d is the original opaque material"),Slot),
            Draw->GetMaterial(Slot) && Draw->GetMaterial(Slot)->GetFName()==Materials[Slot] &&
            Draw->GetMaterial(Slot)->GetBlendMode()==BLEND_Opaque);

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("All 1,312 authored vertices and 952 source triangles are installed"),
        Mesh && Mesh->HasAttributes() && Mesh->VertexCount()==1312 && Mesh->TriangleCount()==952)) return false;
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
    constexpr int32 ExpectedCounts[]={132,12,12,144,92,80,384,96};
    for (int32 Batch=0;Batch<UE_ARRAY_COUNT(ExpectedCounts);++Batch)
        bOk &= TestEqual(FString::Printf(TEXT("B3 scissor wall, tube, weld or picket batch %d retains source triangles"),Batch),
            BatchCounts[Batch],ExpectedCounts[Batch]);
    bOk &= TestTrue(TEXT("Native positions, normals, UV metres, winding and material IDs match the converted Unity bytes"),
        Observed.ToString().Equals(TEXT("02F971FE4F7A37599C2452F4B2F3A1BAFE9478BB"),ESearchCase::IgnoreCase));
    const FName FittingNames[]={
        TEXT("Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0"),
        TEXT("Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0"),
        TEXT("Kit_RailEnd_Cap_Kit_RailEnd_Cap_LOD0")
    };
    const FVector SourceSizeCm[]={FVector(10.2,10.2,4.5), FVector(4.42,5.,2.935), FVector(4.22,.95,4.22)};
    const int32 ExpectedMesh[]={0,1,0,1,0,1,2,2};
    const double ExpectedEast[]={2110.,2110.,2180.,2180.,2250.,2250.,2110.,2250.};
    const double ExpectedZ[]={1680.,1780.89,1680.,1780.89,1680.,1780.89,1784.89,1784.89};
    if (!TestEqual(TEXT("Three flange and saddle pairs and two caps mount"),Art.Fittings.Num(),8)) return false;
    for (int32 Index=0;Index<Art.Fittings.Num();++Index)
    {
        const auto* Fitting=Art.Fittings[Index].Get();
        const auto* Asset=Fitting?Fitting->GetStaticMesh().Get():nullptr;
        const int32 Expected=ExpectedMesh[Index];
        const FVector Size=Asset?Asset->GetBounds().BoxExtent*2.:FVector::ZeroVector;
        if (!TestTrue(FString::Printf(TEXT("B3 fitting %d matches original mesh, finish, and cm bounds (%s)"),Index,*Size.ToCompactString()),
            Asset && Asset->GetFName()==FittingNames[Expected] &&
            Size.Equals(SourceSizeCm[Expected],.02) &&
            Fitting->GetMaterial(0) && Fitting->GetMaterial(0)->GetFName()==Materials[3])) return false;
        const FVector Along=Fitting->GetRelativeRotation().RotateVector(FVector::RightVector);
        bOk &= TestTrue(FString::Printf(TEXT("B3 fitting %d uses the original pivot, outward axis and collision"),Index),
            Fitting->GetAttachParent()==Root &&
            Fitting->GetRelativeLocation().Equals(FVector(1190.,ExpectedEast[Index],ExpectedZ[Index]),.002) &&
            Along.Equals((Index==6?-1.:1.)*FVector::RightVector,UE_KINDA_SMALL_NUMBER) &&
            Fitting->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Fitting->CastShadow);
    }
    const auto FirstFitting=Art.Fittings[0];
    bOk &= TestTrue(TEXT("Building twice retains one scissor mesh and the same fasteners"),
        FrontRoomsStructuresWellB3GuardArt::Build(*Owner,*Root,Art) && Art.Draw.Get()==Draw &&
        Art.Fittings.Num()==8 && Art.Fittings[0]==FirstFitting);
    return bOk;
}

#endif
