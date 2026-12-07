#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4LaylightArt.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4LaylightArt,"FrontRooms.Structures.SP4.LaylightArt",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP4LaylightArt::RunTest(const FString&)
{
    if (!GEngine) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native Office district world exists"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A district owner exists for the original laylight set"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresSP4LaylightArt::FParts Art;
    if (!TestTrue(TEXT("The original SP4 laylight assembly mounts"),FrontRoomsStructuresSP4LaylightArt::Build(*Owner,*Root,Art)))
    {
        AddError(Art.Error);
        return false;
    }

    const auto* Canopy=Art.Canopy.Get();
    if (!TestTrue(TEXT("The original opaque canopy casts shadows without adding collision"),
        Canopy && Canopy->GetAttachParent()==Root && Canopy->CastShadow &&
        Canopy->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        Canopy->GetMaterial(0) && Canopy->GetMaterial(0)->GetFName()==TEXT("M_Office_Wall"))) return false;
    const auto* Geometry=Canopy->GetMesh();
    if (!TestTrue(TEXT("The beveled source builder emitted the exact uncut 24 vertex canopy"),
        Geometry && Geometry->HasAttributes() && Geometry->VertexCount()==24 && Geometry->TriangleCount()==12)) return false;
    const auto& Attrib=*Geometry->Attributes();
    FSHA1 Digest;
    const auto Write=[&](const auto& Value)
    {
        Digest.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    };
    for (const int32 Triangle:Geometry->TriangleIndicesItr())
    {
        const auto Vertices=Geometry->GetTriangle(Triangle);
        const auto Normals=Attrib.PrimaryNormals()->GetTriangle(Triangle);
        const auto UVs=Attrib.PrimaryUV()->GetTriangle(Triangle);
        if (!TestEqual(TEXT("The canopy material ID is the original wall slot"),Attrib.GetMaterialID()->GetValue(Triangle),0))
            return false;
        for (int32 Corner=0;Corner<3;++Corner)
        {
            const auto P=Geometry->GetVertex(Vertices[Corner]);
            const auto N=Attrib.PrimaryNormals()->GetElement(Normals[Corner]);
            const auto UV=Attrib.PrimaryUV()->GetElement(UVs[Corner]);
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
    FSHAHash Actual;
    Digest.Final();
    Digest.GetHash(Actual.Hash);
    bool bOk=TestEqual(TEXT("Original canopy planes, inward view normals and world-phased UVs survive native conversion"),
        Actual.ToString(),FString(TEXT("DF81FC222AAC61629F46C2706CAB780592745C8B")));

    constexpr const TCHAR* Variants[]={TEXT("Kit_Laylight_Module"),TEXT("Kit_Laylight_Module_B"),
        TEXT("Kit_Laylight_Module_C"),TEXT("Kit_Laylight_Module_DeadRow")};
    constexpr uint8 SourceVariants[5][4]={{1,0,2,1},{0,1,0,2},{2,0,1,0},{0,3,2,1},{2,0,1,0}};
    constexpr int32 Counts[]={8,6,5,1};
    if (!TestEqual(TEXT("All four source laylight meshes, including DeadRow, are mounted"),Art.BaysByVariant.Num(),4)) return false;
    bool Published[5][4]={};
    for (int32 Variant=0;Variant<4;++Variant)
    {
        const auto* Batch=Art.BaysByVariant[Variant].Get();
        const FString ExpectedMesh=FString::Printf(TEXT("%s_%s_LOD0"),Variants[Variant],Variants[Variant]);
        if (!TestTrue(FString::Printf(TEXT("Source package %s is render-only"),Variants[Variant]),
            Batch && Batch->GetAttachParent()==Root && !Batch->CastShadow &&
            Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Batch->GetStaticMesh() &&
            Batch->GetStaticMesh()->GetFName()==*ExpectedMesh)) return false;
        bOk &= TestEqual(TEXT("Variant count follows the source deterministic selection"),Batch->GetInstanceCount(),Counts[Variant]);
        TSet<FName> Finishes;
        for (int32 Slot=0;Slot<Batch->GetNumMaterials();++Slot)
        {
            const auto* Material=Batch->GetMaterial(Slot);
            if (Material) Finishes.Add(Material->GetFName());
        }
        bOk &= TestTrue(TEXT("Each real LOD0 retains both authored grid and prismatic diffuser slots"),
            Finishes.Num()==2 && Finishes.Contains(TEXT("M_Prop_LaylightDiffuser")) &&
            Finishes.Contains(TEXT("M_Painted_Metal")));
        for (int32 Index=0;Index<Batch->GetInstanceCount();++Index)
        {
            FTransform Pose;
            if (!TestTrue(TEXT("The source matrix is present in the native instance group"),
                Batch->GetInstanceTransform(Index,Pose,false))) return false;
            const FVector P=Pose.GetLocation();
            const int32 East=FMath::RoundToInt((P.Y-450.)/300.);
            const int32 North=FMath::RoundToInt((P.X-450.)/300.);
            if (!TestTrue(TEXT("Each 3 m bay preserves its original position, orientation and selected kit"),
                East>=0 && East<5 && North>=0 && North<4 && !Published[East][North] && SourceVariants[East][North]==Variant &&
                P.Equals(FVector(450+300*North,450+300*East,1070.),.001) &&
                Pose.GetRotation().Equals(FQuat::Identity,1.e-6) && Pose.GetScale3D().Equals(FVector::OneVector)))
                return false;
            Published[East][North]=true;
        }
    }
    for (const auto& Row:Published)
        for (const bool bBay:Row)
            bOk &= TestTrue(TEXT("Every original atrium roof cell has a bay"),bBay);

    const int32 Components=Owner->GetComponents().Num();
    bOk &= TestTrue(TEXT("Reapplying to the same district root preserves the installed original art"),
        FrontRoomsStructuresSP4LaylightArt::Build(*Owner,*Root,Art) && Art.Canopy.Get()==Canopy &&
        Owner->GetComponents().Num()==Components);
    TInlineComponentArray<ULightComponent*> Lights;
    Owner->GetComponents(Lights);
    bOk &= TestTrue(TEXT("The authored dry-art set leaves the existing lighting configuration alone"),Lights.IsEmpty());
    return bOk;
}

#endif
