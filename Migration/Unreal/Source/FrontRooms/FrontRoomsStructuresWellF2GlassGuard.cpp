#include "FrontRoomsStructuresWellF2GlassGuard.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsStructuresWellF2GlassGuardData.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresWellF2GlassGuard
{
namespace
{
    namespace Data=FrontRoomsStructuresWellF2GlassGuardData;

    constexpr const TCHAR* SurfacePaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StructTrim.M_Prop_StructTrim"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Rubber.M_Prop_Rubber")
    };
    constexpr const TCHAR* FittingPath=
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_GlassShoe_EndCap_Stainless/")
        TEXT("Kit_GlassShoe_EndCap_Stainless_Kit_GlassShoe_EndCap_LOD0.Kit_GlassShoe_EndCap_Stainless_Kit_GlassShoe_EndCap_LOD0");
    constexpr const TCHAR* StainlessPath=
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin");
    constexpr int32 ExpectedVertices[]={432,288,684};
    constexpr int32 ExpectedIndices[]={792,432,1296};
    constexpr int32 ExpectedSlots[]={0,1,0};

    static_assert(UE_ARRAY_COUNT(ExpectedVertices)==Data::Batches);
    static_assert(UE_ARRAY_COUNT(ExpectedIndices)==Data::Batches);
    static_assert(UE_ARRAY_COUNT(ExpectedSlots)==Data::Batches);

    struct FSourceVertex
    {
        float X,Y,Z,Nx,Ny,Nz,U,V;
    };

    static_assert(sizeof(FSourceVertex)==32);

    bool ReadSourceGeometry(TArray<uint8>& Geometry)
    {
        FAnsiString Encoded;
        Encoded.Reserve(Data::Base64Chars);
        for (const auto* Chunk:Data::Chunks) Encoded+=Chunk;
        if (Encoded.Len()!=Data::Base64Chars) return false;
        TArray<uint8> Compressed;
        Compressed.SetNumUninitialized(Data::CompressedBytes);
        if (!FBase64::Decode(*Encoded,Encoded.Len(),Compressed.GetData())) return false;
        Geometry.SetNumUninitialized(Data::GeometryBytes);
        return FCompression::UncompressMemory(NAME_Zlib,Geometry.GetData(),Geometry.Num(),
            Compressed.GetData(),Compressed.Num());
    }

    bool BuildGeometry(UE::Geometry::FDynamicMesh3& Render)
    {
        TArray<uint8> Geometry;
        if (!ReadSourceGeometry(Geometry)) return false;
        FMemoryReader Reader(Geometry);
        Render.EnableTriangleGroups();
        Render.EnableAttributes();
        auto& Attributes=*Render.Attributes();
        Attributes.EnableMaterialID();
        for (int32 Group=0;Group<Data::Batches;++Group)
        {
            int32 Vertices=0,Indices=0,Slot=INDEX_NONE;
            Reader << Vertices << Indices << Slot;
            if (Reader.IsError() || Vertices!=ExpectedVertices[Group] || Indices!=ExpectedIndices[Group] ||
                Slot!=ExpectedSlots[Group]) return false;
            const int32 StartVertex=Render.MaxVertexID();
            const int32 StartNormal=Attributes.PrimaryNormals()->MaxElementID();
            const int32 StartUv=Attributes.PrimaryUV()->MaxElementID();
            for (int32 Index=0;Index<Vertices;++Index)
            {
                FSourceVertex V{};
                Reader << V.X << V.Y << V.Z << V.Nx << V.Ny << V.Nz << V.U << V.V;
                Render.AppendVertex(FVector(V.Z,V.X,V.Y)*100.);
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
                const int32 Triangle=Render.AppendTriangle(StartVertex+A,StartVertex+C,StartVertex+B,Group);
                if (Triangle<0) return false;
                Attributes.PrimaryNormals()->SetTriangle(Triangle,{StartNormal+A,StartNormal+C,StartNormal+B});
                Attributes.PrimaryUV()->SetTriangle(Triangle,{StartUv+A,StartUv+C,StartUv+B});
                Attributes.GetMaterialID()->SetScalarValue(Triangle,Slot);
            }
        }
        return !Reader.IsError() && Reader.Tell()==Reader.TotalSize();
    }
}

bool Build(AActor& Owner,USceneComponent& Root,FParts& Out)
{
    const auto* Installed=Out.Draw.Get();
    const auto* InstalledEnds=Out.ShoeEnds.Get();
    if (Installed || InstalledEnds)
    {
        return Installed && InstalledEnds &&
            Installed->GetOwner()==&Owner && Installed->GetAttachParent()==&Root &&
            InstalledEnds->GetOwner()==&Owner && InstalledEnds->GetAttachParent()==&Root;
    }
    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP2 F2 guard hardware art requires its own district root.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (const auto* Path:SurfacePaths)
    {
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
        {
            Out.Error=FString::Printf(TEXT("SP2 F2 guard hardware requires its original opaque guard finish %s."),Path);
            return false;
        }
        Materials.Add(Material);
    }

    auto* EndMesh=LoadObject<UStaticMesh>(nullptr,FittingPath,nullptr,LOAD_NoWarn);
    auto* EndFinish=FrontRoomsSurfaceBinding::PrepareForDraw(
        LoadObject<UMaterialInterface>(nullptr,StainlessPath,nullptr,LOAD_NoWarn));
    if (!EndMesh || EndMesh->GetStaticMaterials().Num()!=1 || !EndFinish || EndFinish->GetBlendMode()!=BLEND_Opaque)
    {
        Out.Error=TEXT("SP2 F2 requires its original single-slot stainless glass shoe end cap.");
        return false;
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry))
    {
        Out.Error=TEXT("The pinned SP2 F2 guard hardware triangle and texture coordinate table was invalid.");
        return false;
    }

    auto* Draw=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Draw);
    Draw->SetupAttachment(&Root);
    Draw->SetMobility(Root.Mobility);
    Draw->ConfigureMaterialSet(Materials);
    Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Draw->SetCanEverAffectNavigation(false);
    Draw->SetMesh(MoveTemp(Geometry));
    Draw->RegisterComponent();
    Out.Draw=Draw;

    auto* Ends=NewObject<UInstancedStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Ends);
    Ends->SetupAttachment(&Root);
    Ends->SetMobility(Root.Mobility);
    Ends->SetStaticMesh(EndMesh);
    Ends->SetMaterial(0,EndFinish);
    Ends->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Ends->SetCanEverAffectNavigation(false);
    Ends->SetCastShadow(false);
    for (const auto& Fitting:Data::Fittings)
    {
        const FVector Location=FVector(Fitting.North,Fitting.East,Fitting.Up)*100.;
        // The imported model's UE +Y is the original local +X that points along the guard.
        const FVector Axis(Fitting.AxisNorth,Fitting.AxisEast,0.);
        const FVector Forward=FVector::CrossProduct(Axis,FVector::UpVector);
        Ends->AddInstance(FTransform(Forward.Rotation().Quaternion(),Location));
    }
    Ends->RegisterComponent();
    Out.ShoeEnds=Ends;
    return true;
}
}
