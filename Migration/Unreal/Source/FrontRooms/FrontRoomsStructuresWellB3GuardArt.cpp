#include "FrontRoomsStructuresWellB3GuardArt.h"

#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsStructuresWellB3GuardArtData.inl"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresWellB3GuardArt
{
namespace
{
    namespace Data=FrontRoomsStructuresWellB3GuardArtData;

    constexpr const TCHAR* SurfacePaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_FieldMesh.M_Prop_PoolTile_FieldMesh"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockUpper.M_RunB_BlockUpper"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Wall.M_Office_Wall"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin")
    };
    constexpr const TCHAR* FittingPaths[]={
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailPost_BaseFlange/Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0.Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0"),
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailBracket_PostTop/Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0.Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0"),
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailEnd_Cap/Kit_RailEnd_Cap_Kit_RailEnd_Cap_LOD0.Kit_RailEnd_Cap_Kit_RailEnd_Cap_LOD0")
    };
    constexpr int32 StainlessSlot = 3;
    constexpr int32 ExpectedVertices[]={180,24,24,288,144,160,300,192};
    constexpr int32 ExpectedIndices[]={396,36,36,432,276,240,1152,288};
    constexpr int32 ExpectedSlots[]={0,1,2,3,3,3,3,3};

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
    if (const auto* Installed=Out.Draw.Get())
    {
        return Installed->GetOwner()==&Owner && Installed->GetAttachParent()==&Root &&
            Out.Fittings.Num()==UE_ARRAY_COUNT(Data::Fittings) &&
            Algo::AllOf(Out.Fittings,[&](const TWeakObjectPtr<UStaticMeshComponent>& Item)
            {
                const auto* Component=Item.Get();
                return Component && Component->GetOwner()==&Owner && Component->GetAttachParent()==&Root;
            });
    }
    if (Algo::AnyOf(Out.Fittings,[](const TWeakObjectPtr<UStaticMeshComponent>& Item){return Item.IsValid();}))
    {
        Out.Error=TEXT("The SP2 B3 stairwell still owns mounted fittings.");
        return false;
    }
    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP2 B3 dry stairwell art requires its own district root.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (const auto* Path:SurfacePaths)
    {
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
        {
            Out.Error=FString::Printf(TEXT("SP2 B3 dry stairwell requires its original opaque stairwell finish %s."),Path);
            return false;
        }
        Materials.Add(Material);
    }

    TArray<UStaticMesh*,TInlineAllocator<UE_ARRAY_COUNT(FittingPaths)>> FittingMeshes;
    for (const auto* Path:FittingPaths)
    {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path,nullptr,LOAD_NoWarn);
        if (!Mesh || Mesh->GetStaticMaterials().Num()!=1)
        {
            Out.Error=FString::Printf(TEXT("SP2 B3 requires the original single-slot stainless fitting %s."),Path);
            return false;
        }
        FittingMeshes.Add(Mesh);
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry))
    {
        Out.Error=TEXT("The pinned SP2 B3 dry stairwell triangle and texture coordinate table was invalid.");
        return false;
    }

    auto* Draw=NewObject<UFrontRoomsShellComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Draw);
    Draw->SetupAttachment(&Root);
    Draw->SetMobility(EComponentMobility::Movable);
    Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Draw->SetCanEverAffectNavigation(false);
    FrontRoomsLumenShell::FillWhole(*Draw,MoveTemp(Geometry),Materials);
    Draw->RegisterComponent();
    Out.Draw=Draw;

    Out.Fittings.Reserve(UE_ARRAY_COUNT(Data::Fittings));
    for (const auto& Fitting:Data::Fittings)
    {
        auto* Hardware=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Hardware);
        Hardware->SetupAttachment(&Root);
        Hardware->SetMobility(EComponentMobility::Movable);
        Hardware->SetStaticMesh(FittingMeshes[Fitting.Mesh]);
        Hardware->SetMaterial(0,Materials[StainlessSlot]);
        Hardware->SetRelativeLocation(FVector(Fitting.North,Fitting.East,Fitting.Up)*100.);
        // Unity model +X maps to UE +Y. Its source Fitting call points that axis down the rail.
        Hardware->SetRelativeRotation(FRotator(0.,Fitting.Direction < 0?180.:0.,0.));
        Hardware->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Hardware->SetCanEverAffectNavigation(false);
        // Just like the source kit's sub-30-cm parts, these small fittings receive shadows only.
        Hardware->SetCastShadow(false);
        Hardware->RegisterComponent();
        Out.Fittings.Add(Hardware);
    }
    return true;
}
}
