#include "FrontRoomsStructuresSP6DomeVault.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsStructuresSP6DomeVaultData.inl"
#include "FrontRoomsStructuresSP6DomeTodayData.inl"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresSP6DomeVault
{
namespace
{
    namespace Data=FrontRoomsStructuresSP6DomeVaultData;

    constexpr const TCHAR* SurfacePaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_FieldMesh.M_Prop_PoolTile_FieldMesh"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_Field75Mesh.M_Prop_PoolTile_Field75Mesh")
    };
    constexpr int32 ContactGroup=4;
    struct FBatch { int32 Vertices,Indices,Slot; };
    constexpr FBatch NewBatches[]={{384,576,0},{23215,34986,0},{561,2100,1},{408,900,0},{192,288,0}};
    constexpr FBatch TodayBatches[]={{384,576,0},{3024,4536,0},{392,588,0},{24,36,0}};
    static_assert(UE_ARRAY_COUNT(NewBatches)==Data::Batches);
    static_assert(UE_ARRAY_COUNT(TodayBatches)==ContactGroup);

    struct FSourceGeometryData
    {
        int32 Base64Chars,CompressedBytes,GeometryBytes;
        TConstArrayView<const ANSICHAR*> Chunks;
        TConstArrayView<FBatch> Batches;
    };
    constexpr FSourceGeometryData NewData{Data::Base64Chars,Data::CompressedBytes,Data::GeometryBytes,Data::Chunks,NewBatches};
    namespace Today=FrontRoomsStructuresSP6DomeTodayData;
    constexpr FSourceGeometryData TodayData{Today::Base64Chars,Today::CompressedBytes,Today::GeometryBytes,Today::Chunks,TodayBatches};

    struct FSourceVertex
    {
        float X,Y,Z,Nx,Ny,Nz,U,V;
    };

    static_assert(sizeof(FSourceVertex)==32);

    bool ReadSourceGeometry(const FSourceGeometryData& Source,TArray<uint8>& Geometry)
    {
        FAnsiString Encoded;
        Encoded.Reserve(Source.Base64Chars);
        for (const auto* Chunk:Source.Chunks) Encoded+=Chunk;
        if (Encoded.Len()!=Source.Base64Chars) return false;
        TArray<uint8> Compressed;
        Compressed.SetNumUninitialized(Source.CompressedBytes);
        if (!FBase64::Decode(*Encoded,Encoded.Len(),Compressed.GetData())) return false;
        Geometry.SetNumUninitialized(Source.GeometryBytes);
        return FCompression::UncompressMemory(NAME_Zlib,Geometry.GetData(),Geometry.Num(),
            Compressed.GetData(),Compressed.Num());
    }

    bool BuildGeometry(const FSourceGeometryData& Source,UE::Geometry::FDynamicMesh3& Render,
        UE::Geometry::FDynamicMesh3* Contact=nullptr)
    {
        TArray<uint8> Geometry;
        if (!ReadSourceGeometry(Source,Geometry)) return false;
        FMemoryReader Reader(Geometry);
        for (auto* Mesh:{&Render,Contact})
        {
            if (!Mesh) continue;
            Mesh->EnableTriangleGroups();
            Mesh->EnableAttributes();
            Mesh->Attributes()->EnableMaterialID();
        }
        for (int32 Group=0;Group<Source.Batches.Num();++Group)
        {
            int32 Vertices=0,Indices=0,Slot=INDEX_NONE;
            Reader << Vertices << Indices << Slot;
            const auto& Expected=Source.Batches[Group];
            if (Reader.IsError() || Vertices!=Expected.Vertices || Indices!=Expected.Indices ||
                Slot!=Expected.Slot || (Group==ContactGroup && !Contact)) return false;
            auto& Mesh=Group==ContactGroup?*Contact:Render;
            auto& Attributes=*Mesh.Attributes();
            const int32 StartVertex=Mesh.MaxVertexID();
            const int32 StartNormal=Attributes.PrimaryNormals()->MaxElementID();
            const int32 StartUv=Attributes.PrimaryUV()->MaxElementID();
            for (int32 Index=0;Index<Vertices;++Index)
            {
                FSourceVertex V{};
                Reader << V.X << V.Y << V.Z << V.Nx << V.Ny << V.Nz << V.U << V.V;
                Mesh.AppendVertex(FVector(V.Z,V.X,V.Y)*100.);
                Attributes.PrimaryNormals()->AppendElement(FVector3f(V.Nz,V.Nx,V.Ny));
                // The existing tile graph decodes the imported Unity V convention.
                Attributes.PrimaryUV()->AppendElement(FVector2f(V.U,1.f-V.V));
            }
            for (int32 Index=0;Index<Indices;Index+=3)
            {
                uint16 A=0,B=0,C=0;
                Reader << A << B << C;
                if (Reader.IsError() || A>=Vertices || B>=Vertices || C>=Vertices) return false;
                // Source triangles face along their supplied Unity normals. Unreal's dynamic mesh
                // renderer uses the opposite order after the Y-up to Z-up axis permutation.
                const int32 Triangle=Mesh.AppendTriangle(StartVertex+A,StartVertex+C,StartVertex+B,Group);
                if (Triangle<0) return false;
                Attributes.PrimaryNormals()->SetTriangle(Triangle,{StartNormal+A,StartNormal+C,StartNormal+B});
                Attributes.PrimaryUV()->SetTriangle(Triangle,{StartUv+A,StartUv+C,StartUv+B});
                Attributes.GetMaterialID()->SetScalarValue(Triangle,Slot);
            }
        }
        return !Reader.IsError() && Reader.Tell()==Reader.TotalSize();
    }
}

void FParts::SetAssetsToday(bool bToday)
{
    auto* TodayMesh=TodayDraw.Get();
    auto* NewMesh=Draw.Get();
    if (!TodayMesh || !NewMesh || TodayMesh->GetVisibleFlag()==bToday) return;
    TodayMesh->SetVisibility(bToday);
    NewMesh->SetVisibility(!bToday);
}

bool Build(AActor& Owner,USceneComponent& Root,FParts& Out)
{
    const auto* ExistingDraw=Out.Draw.Get();
    const auto* ExistingToday=Out.TodayDraw.Get();
    const auto* ExistingContact=Out.SlabContact.Get();
    if (ExistingDraw || ExistingToday || ExistingContact)
    {
        for (const auto* Part:{ExistingDraw,ExistingToday,ExistingContact})
            if (!Part || Part->GetOwner()!=&Owner || Part->GetAttachParent()!=&Root) return false;
        return true;
    }
    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP6 D4 vault art requires its own district root.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (const auto* Path:SurfacePaths)
    {
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
        {
            Out.Error=FString::Printf(TEXT("SP6 D4 vault requires its original opaque dome tile finish %s."),Path);
            return false;
        }
        Materials.Add(Material);
    }

    UE::Geometry::FDynamicMesh3 Geometry,TodayGeometry,ContactGeometry;
    if (!BuildGeometry(NewData,Geometry,&ContactGeometry) || !BuildGeometry(TodayData,TodayGeometry))
    {
        Out.Error=TEXT("The pinned SP6 D4 vault triangle and texture coordinate table was invalid.");
        return false;
    }

    const auto MountDraw=[&](UE::Geometry::FDynamicMesh3& Mesh,bool bToday)
    {
        auto* Draw=NewObject<UFrontRoomsShellComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Root);
        Draw->SetMobility(Root.Mobility);
        Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Draw->SetCanEverAffectNavigation(false);
        FrontRoomsLumenShell::FillWhole(*Draw,MoveTemp(Mesh),bToday?TArray<UMaterialInterface*>{Materials[0]}:Materials);
        Draw->SetVisibility(!bToday);
        Draw->RegisterComponent();
        return Draw;
    };
    Out.Draw=MountDraw(Geometry,false);
    Out.TodayDraw=MountDraw(TodayGeometry,true);

    // SlabRoundHole adds only its top to the original MeshCollider. Chaos filters the
    // zero-area triangles at the circle tangencies, leaving the authored 48-sector boundary.
    auto* Contact=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Contact);
    Contact->SetupAttachment(&Root);
    Contact->SetMobility(Root.Mobility);
    Contact->SetVisibility(false);
    Contact->SetHiddenInGame(true);
    Contact->SetCastShadow(false);
    Contact->SetGenerateOverlapEvents(false);
    Contact->SetCanEverAffectNavigation(false);
    Contact->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    Contact->SetDeferredCollisionUpdatesEnabled(true,false);
    Contact->SetComplexAsSimpleCollisionEnabled(true,false);
    Contact->GetBodySetup()->bDoubleSidedGeometry=false;
    Contact->SetMesh(MoveTemp(ContactGeometry));
    Contact->RegisterComponent();
    Contact->SetDeferredCollisionUpdatesEnabled(false,true);
    Out.SlabContact=Contact;
    return true;
}
}
