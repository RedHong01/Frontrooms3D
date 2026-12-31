#include "FrontRoomsStructuresWellSpiralArt.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsStructuresWellSpiralArtData.inl"
#include "FrontRoomsStructuresWellSpiralTodayData.inl"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresWellSpiralArt
{
namespace
{
    namespace Data=FrontRoomsStructuresWellSpiralArtData;
    namespace Today=FrontRoomsStructuresWellSpiralTodayData;
    static_assert(Today::Batches==Data::Batches);

    constexpr const TCHAR* SurfacePaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_FieldMesh.M_Prop_PoolTile_FieldMesh"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_Nosing.M_Prop_PoolTile_Nosing")
    };
    constexpr TCHAR TodayNosing[]=TEXT("/Game/FrontRooms/PoolRoute/Materials/M_RoutePoolNosing.M_RoutePoolNosing");
    constexpr int32 ExpectedVertices[]={372,928,3428,3098};
    constexpr int32 ExpectedIndices[]={558,1392,8664,8070};
    constexpr int32 TodayVertices[]={744,696,512,512};
    constexpr int32 TodayIndices[]={1116,1044,768,768};
    constexpr int32 ExpectedSlots[]={0,1,0,0};

    struct FSourceVertex
    {
        float X,Y,Z,Nx,Ny,Nz,U,V;
    };

    static_assert(sizeof(FSourceVertex)==32);

    bool ReadSourceGeometry(TArray<uint8>& Geometry, bool bToday)
    {
        const int32 Base64Chars=bToday ? Today::Base64Chars : Data::Base64Chars;
        const int32 CompressedBytes=bToday ? Today::CompressedBytes : Data::CompressedBytes;
        const int32 GeometryBytes=bToday ? Today::GeometryBytes : Data::GeometryBytes;
        const auto Chunks=bToday ? MakeArrayView(Today::Chunks) : MakeArrayView(Data::Chunks);
        FAnsiString Encoded;
        Encoded.Reserve(Base64Chars);
        for (const auto* Chunk:Chunks) Encoded+=Chunk;
        if (Encoded.Len()!=Base64Chars) return false;
        TArray<uint8> Compressed;
        Compressed.SetNumUninitialized(CompressedBytes);
        if (!FBase64::Decode(*Encoded,Encoded.Len(),Compressed.GetData())) return false;
        Geometry.SetNumUninitialized(GeometryBytes);
        return FCompression::UncompressMemory(NAME_Zlib,Geometry.GetData(),Geometry.Num(),
            Compressed.GetData(),Compressed.Num());
    }

    bool BuildGeometry(UE::Geometry::FDynamicMesh3& Render, bool bToday)
    {
        TArray<uint8> Geometry;
        if (!ReadSourceGeometry(Geometry,bToday)) return false;
        const int32* VertexCounts=bToday ? TodayVertices : ExpectedVertices;
        const int32* IndexCounts=bToday ? TodayIndices : ExpectedIndices;
        FMemoryReader Reader(Geometry);
        Render.EnableTriangleGroups();
        Render.EnableAttributes();
        auto& Attributes=*Render.Attributes();
        Attributes.EnableMaterialID();
        for (int32 Group=0;Group<Data::Batches;++Group)
        {
            int32 Vertices=0,Indices=0,Slot=INDEX_NONE;
            Reader << Vertices << Indices << Slot;
            if (Reader.IsError() || Vertices!=VertexCounts[Group] || Indices!=IndexCounts[Group] ||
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

bool Build(AActor& Owner,USceneComponent& Root,FParts& Out,bool bToday)
{
    Out.Error.Reset();
    auto* Draw=Cast<UFrontRoomsShellComponent>(Out.Draw.Get());
    if (Draw)
    {
        if (Draw->GetOwner()!=&Owner || Draw->GetAttachParent()!=&Root)
        {
            Out.Error=TEXT("The installed B4-L art belongs to a different district root.");
            return false;
        }
        if (Out.bToday==bToday) return true;
    }
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP2 dry spiral art requires its own district root.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (int32 Slot=0;Slot<UE_ARRAY_COUNT(SurfacePaths);++Slot)
    {
        const TCHAR* Path=bToday && Slot==1 ? TodayNosing : SurfacePaths[Slot];
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
        {
            Out.Error=FString::Printf(TEXT("SP2 dry spiral requires its original opaque tile material %s."),Path);
            return false;
        }
        Materials.Add(Material);
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry,bToday))
    {
        Out.Error=TEXT("The pinned SP2 dry spiral triangle and texture coordinate table was invalid.");
        return false;
    }

    if (!Draw)
    {
        Draw=NewObject<UFrontRoomsShellComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Root);
        Draw->SetMobility(EComponentMobility::Movable);
        Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Draw->SetCanEverAffectNavigation(false);
    }
    FrontRoomsLumenShell::FillWhole(*Draw,MoveTemp(Geometry),Materials);
    if (!Draw->IsRegistered()) Draw->RegisterComponent();
    Out.Draw=Draw;
    Out.bToday=bToday;
    return true;
}
}
