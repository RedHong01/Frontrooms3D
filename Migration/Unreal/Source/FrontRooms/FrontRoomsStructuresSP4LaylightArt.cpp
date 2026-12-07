#include "FrontRoomsStructuresSP4LaylightArt.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsStructuresSP4LaylightArtData.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresSP4LaylightArt
{
namespace
{
    namespace Data=FrontRoomsStructuresSP4LaylightArtData;

    constexpr const TCHAR* Variants[]={
        TEXT("Kit_Laylight_Module"),TEXT("Kit_Laylight_Module_B"),
        TEXT("Kit_Laylight_Module_C"),TEXT("Kit_Laylight_Module_DeadRow")
    };
    constexpr const TCHAR* FinishNames[]={TEXT("Prop_LaylightDiffuser"),TEXT("Painted_Metal")};

    struct FBayAsset
    {
        UStaticMesh* Mesh=nullptr;
        int32 Diffuser=INDEX_NONE;
        int32 Grid=INDEX_NONE;
    };

    UMaterialInterface* Finish(const TCHAR* Name)
    {
        const FString Path=FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn));
    }

    int32 FindAuthoredSlot(const UStaticMesh& Mesh,const TCHAR* Name)
    {
        const int32 Slot=Mesh.GetMaterialIndex(FName(Name));
        if (Slot!=INDEX_NONE) return Slot;

        // An existing material binding identifies the same source slot after an importer rename.
        const FName BoundName(*FString::Printf(TEXT("M_%s"),Name));
        const auto& Materials=Mesh.GetStaticMaterials();
        for (int32 Index=0;Index<Materials.Num();++Index)
        {
            const auto* Bound=Materials[Index].MaterialInterface.Get();
            if (Bound && Bound->GetFName()==BoundName) return Index;
        }
        return INDEX_NONE;
    }

    bool ReadBay(const TCHAR* Name,FBayAsset& Out)
    {
        const FString Object=FString::Printf(TEXT("%s_%s_LOD0"),Name,Name);
        const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),
            Name,*Object,*Object);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn);
        if (!Mesh || Mesh->GetStaticMaterials().Num()!=2) return false;
        const int32 Diffuser=FindAuthoredSlot(*Mesh,FinishNames[0]);
        const int32 Grid=FindAuthoredSlot(*Mesh,FinishNames[1]);
        if (Diffuser==INDEX_NONE || Grid==INDEX_NONE || Diffuser==Grid) return false;
        Out={FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh),Diffuser,Grid};
        return Out.Mesh!=nullptr;
    }

    template<typename Component>
    Component* MakeRenderPart(AActor& Owner,USceneComponent& Root)
    {
        auto* Result=NewObject<Component>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Result);
        Result->SetupAttachment(&Root);
        Result->SetMobility(Root.Mobility);
        Result->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Result->SetCanEverAffectNavigation(false);
        return Result;
    }

    UE::Geometry::FDynamicMesh3 CanopyMesh()
    {
        UE::Geometry::FDynamicMesh3 Result;
        Result.EnableAttributes();
        auto& Attributes=*Result.Attributes();
        Attributes.EnableMaterialID();
        auto& Normals=*Attributes.PrimaryNormals();
        auto& UVs=*Attributes.PrimaryUV();
        for (const auto& V:Data::CanopyVertices)
        {
            Result.AppendVertex(FVector(V.North,V.East,V.Up)*100.);
            Normals.AppendElement(FVector3f(V.NNorth,V.NEast,V.NUp));
            UVs.AppendElement(FVector2f(V.U,1.f-V.V));
        }
        static_assert(UE_ARRAY_COUNT(Data::CanopyTriangles)%3==0);
        for (int32 Offset=0;Offset<UE_ARRAY_COUNT(Data::CanopyTriangles);Offset+=3)
        {
            // Unity Y-up vertices and UVs use the existing imported mesh convention.
            const UE::Geometry::FIndex3i Corners(Data::CanopyTriangles[Offset],
                Data::CanopyTriangles[Offset+2],Data::CanopyTriangles[Offset+1]);
            const int32 Id=Result.AppendTriangle(Corners);
            check(Id>=0);
            Normals.SetTriangle(Id,Corners);
            UVs.SetTriangle(Id,Corners);
            Attributes.GetMaterialID()->SetScalarValue(Id,0);
        }
        return Result;
    }
}

bool Build(AActor& Owner,USceneComponent& Root,FParts& Out)
{
    if (const auto* Canopy=Out.Canopy.Get())
    {
        if (Canopy->GetOwner()!=&Owner || Canopy->GetAttachParent()!=&Root ||
            Out.BaysByVariant.Num()!=UE_ARRAY_COUNT(Variants)) return false;
        for (const auto& Part:Out.BaysByVariant)
        {
            const auto* Batch=Part.Get();
            if (!Batch || Batch->GetOwner()!=&Owner || Batch->GetAttachParent()!=&Root) return false;
        }
        return true;
    }

    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("SP4 laylight art needs its own district root.");
        return false;
    }
    auto* Diffuser=Finish(FinishNames[0]);
    auto* Grid=Finish(FinishNames[1]);
    auto* Wall=Finish(TEXT("Office_Wall"));
    if (!Diffuser || !Grid || !Wall)
    {
        Out.Error=TEXT("SP4 laylight art needs the original diffuser, painted grid and Office_Wall materials.");
        return false;
    }
    FBayAsset Meshes[UE_ARRAY_COUNT(Variants)];
    for (int32 Variant=0;Variant<UE_ARRAY_COUNT(Variants);++Variant)
    {
        if (!ReadBay(Variants[Variant],Meshes[Variant]))
        {
            Out.Error=FString::Printf(TEXT("SP4 laylight mesh %s lacks its original diffuser and grid slots."),
                Variants[Variant]);
            return false;
        }
    }

    auto* Canopy=MakeRenderPart<UDynamicMeshComponent>(Owner,Root);
    Canopy->ConfigureMaterialSet(TArray<UMaterialInterface*>{Wall});
    Canopy->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Canopy->SetMesh(CanopyMesh());
    Canopy->RegisterComponent();
    Out.Canopy=Canopy;

    for (int32 Variant=0;Variant<UE_ARRAY_COUNT(Variants);++Variant)
    {
        const auto& Asset=Meshes[Variant];
        auto* Batch=MakeRenderPart<UInstancedStaticMeshComponent>(Owner,Root);
        Batch->SetStaticMesh(Asset.Mesh);
        Batch->SetMaterial(Asset.Diffuser,Diffuser);
        Batch->SetMaterial(Asset.Grid,Grid);
        Batch->SetCastShadow(false);
        for (const auto& Bay:Data::Bays)
        {
            if (Bay.Variant==Variant)
                Batch->AddInstance(FTransform(FVector(Bay.North,Bay.East,Bay.Up)*100.));
        }
        Batch->RegisterComponent();
        Out.BaysByVariant.Add(Batch);
    }
    return true;
}
}
