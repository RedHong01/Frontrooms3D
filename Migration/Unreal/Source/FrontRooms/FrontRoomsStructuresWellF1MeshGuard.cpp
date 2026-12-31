#include "FrontRoomsStructuresWellF1MeshGuard.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsStructuresWellF1MeshGuardData.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresWellF1MeshGuard
{
namespace
{
    namespace Data=FrontRoomsStructuresWellF1MeshGuardData;

    constexpr const TCHAR* SurfacePaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_WireMesh.M_Prop_WireMesh")
    };
    constexpr EBlendMode SurfaceBlendModes[]={BLEND_Opaque,BLEND_Masked};
    static_assert(UE_ARRAY_COUNT(SurfacePaths)==UE_ARRAY_COUNT(SurfaceBlendModes));
    constexpr int32 ExpectedVertices[]={168,144,960,48};
    constexpr int32 ExpectedIndices[]={252,276,1440,72};
    constexpr int32 ExpectedSlots[]={0,0,0,1};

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
                // Use the same metered V convention as the native imported surface assets.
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
    if (const auto* Installed=Out.Draw.Get())
        return Installed->GetOwner()==&Owner && Installed->GetAttachParent()==&Root;
    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP2 F1 mesh guard art requires its own district root.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(SurfacePaths);++Slot)
    {
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,SurfacePaths[Slot],nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=SurfaceBlendModes[Slot])
        {
            Out.Error=FString::Printf(TEXT("SP2 F1 weathered guard requires the original steel or masked wire finish %s."),SurfacePaths[Slot]);
            return false;
        }
        Materials.Add(Material);
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry))
    {
        Out.Error=TEXT("The pinned SP2 B3 dry stair triangle and texture coordinate table was invalid.");
        return false;
    }

    auto* Draw=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Draw);
    Draw->SetupAttachment(&Root);
    Draw->SetMobility(EComponentMobility::Movable);
    Draw->ConfigureMaterialSet(Materials);
    Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Draw->SetCanEverAffectNavigation(false);
    // Rays would take its wire panels for solid boards (see FrontRoomsLumenShell::IsWire).
    Draw->SetVisibleInRayTracing(false);
    Draw->SetMesh(MoveTemp(Geometry));
    Draw->RegisterComponent();
    Out.Draw=Draw;
    return true;
}
}
