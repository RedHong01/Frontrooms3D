#include "FrontRoomsStructuresSP6C8.h"

#include "FrontRoomsStructuresSP6C8Data.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresSP6C8
{
namespace
{
    struct FSourcePoint { float X,Y,Z; };
    struct FSourceBox { FSourcePoint Center,Size,Forward,Up; };
    struct FSourceVertex { FSourcePoint Position,Normal; float U,V; };
    struct FSourceFitting { uint32 Kind; FSourcePoint Anchor,Right; };
    static_assert(sizeof(FSourceBox)==48 && sizeof(FSourceVertex)==32 && sizeof(FSourceFitting)==28);

    FVector Axes(FSourcePoint P) { return FVector(P.Z,P.X,P.Y); }
    FVector Cm(FSourcePoint P) { return Axes(P)*100.; }
    constexpr const TCHAR* FittingPaths[]{
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailPost_BaseFlange/Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0.Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0"),
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailBracket_PostTop/Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0.Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0")
    };

    bool Decode(TArray<uint8>& Bytes)
    {
        FAnsiString Text;
        Text.Reserve(Data::EncodedChars);
        for (const auto* Chunk:Data::Chunks) Text+=Chunk;
        if (Text.Len()!=Data::EncodedChars) return false;
        TArray<uint8> Zlib;
        Zlib.SetNumUninitialized(Data::CompressedBytes);
        if (!FBase64::Decode(*Text,Text.Len(),Zlib.GetData())) return false;
        Bytes.SetNumUninitialized(Data::RawBytes);
        return FCompression::UncompressMemory(NAME_Zlib,Bytes.GetData(),Bytes.Num(),Zlib.GetData(),Zlib.Num());
    }

    template<class T>
    bool Read(FMemoryReader& Reader,T& Item)
    {
        if (Reader.TotalSize()-Reader.Tell()<sizeof(T)) return false;
        Reader.Serialize(&Item,sizeof(T));
        return !Reader.IsError();
    }

    bool ReadGeometry(TArray<FSourceBox>& Solids,TArray<FSourceFitting>& Fittings,UE::Geometry::FDynamicMesh3& Mesh)
    {
        TArray<uint8> Bytes;
        if (!Decode(Bytes)) return false;
        FMemoryReader Reader(Bytes);
        uint32 Shapes=0,Groups=0,Props=0;
        if (!Read(Reader,Shapes) || !Read(Reader,Groups) || !Read(Reader,Props) ||
            Shapes!=Data::SolidShapes || Groups!=Data::MaterialGroups || Props!=Data::CornerFittings) return false;

        Solids.SetNumUninitialized(Shapes);
        for (auto& Shape:Solids)
            if (!Read(Reader,Shape) || Cm(Shape.Size).GetMin()<=0.) return false;

        Mesh.EnableTriangleGroups();
        Mesh.EnableAttributes();
        auto& Attributes=*Mesh.Attributes();
        Attributes.EnableMaterialID();
        for (uint32 Slot=0;Slot<Groups;++Slot)
        {
            uint32 Vertices=0,Indices=0;
            if (!Read(Reader,Vertices) || !Read(Reader,Indices) || Vertices==0 || Vertices>=65536 ||
                Indices==0 || Indices%3!=0 || uint64(Vertices)*32+uint64(Indices)*2>uint64(Reader.TotalSize()-Reader.Tell()))
                return false;
            const int32 V0=Mesh.MaxVertexID(),N0=Attributes.PrimaryNormals()->MaxElementID(),U0=Attributes.PrimaryUV()->MaxElementID();
            for (uint32 I=0;I<Vertices;++I)
            {
                FSourceVertex V{};
                if (!Read(Reader,V)) return false;
                Mesh.AppendVertex(Cm(V.Position));
                Attributes.PrimaryNormals()->AppendElement(FVector3f(Axes(V.Normal)));
                Attributes.PrimaryUV()->AppendElement(FVector2f(V.U,1.f-V.V));
            }
            for (uint32 I=0;I<Indices;I+=3)
            {
                uint16 A=0,B=0,C=0;
                if (!Read(Reader,A) || !Read(Reader,B) || !Read(Reader,C) || A>=Vertices || B>=Vertices || C>=Vertices)
                    return false;
                const int32 Id=Mesh.AppendTriangle(V0+A,V0+C,V0+B,Slot);
                if (Id<0) return false;
                Attributes.PrimaryNormals()->SetTriangle(Id,{N0+A,N0+C,N0+B});
                Attributes.PrimaryUV()->SetTriangle(Id,{U0+A,U0+C,U0+B});
                Attributes.GetMaterialID()->SetScalarValue(Id,Slot);
            }
        }
        Fittings.SetNumUninitialized(Props);
        for (auto& Prop:Fittings)
            if (!Read(Reader,Prop) || Prop.Kind>=UE_ARRAY_COUNT(FittingPaths)) return false;
        return Reader.Tell()==Reader.TotalSize();
    }

    template<class T>
    T* Attach(AActor& Owner,USceneComponent& Root,FName Tag,FTransform Pose=FTransform::Identity)
    {
        auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Static);
        Part->SetupAttachment(&Root);
        Part->SetRelativeTransform(Pose);
        Part->SetCanEverAffectNavigation(false);
        Part->ComponentTags.AddUnique(Tag);
        Owner.AddInstanceComponent(Part);
        return Part;
    }
}

bool Mount(AActor& Owner,USceneComponent& Root,FParts& Out)
{
    if (auto* Draw=Out.Draw.Get()) return Draw->GetOwner()==&Owner && Draw->GetAttachParent()==&Root;
    Out={};
    if (Root.GetOwner()!=&Owner || !Root.IsRegistered() || Root.Mobility!=EComponentMobility::Static)
    {
        Out.Error=TEXT("C8 needs the registered static SP6 root used by Corridor.");
        return false;
    }
    TArray<UMaterialInterface*> Materials;
    for (const auto* Name:Data::Materials)
    {
        const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Name,Name);
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn));
        if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
        {
            Out.Error=FString::Printf(TEXT("C8 requires its original opaque surface %s."),*Path);
            return false;
        }
        Materials.Add(Material);
    }
    UStaticMesh* Kits[UE_ARRAY_COUNT(FittingPaths)]{};
    for (int32 I=0;I<UE_ARRAY_COUNT(FittingPaths);++I)
    {
        Kits[I]=LoadObject<UStaticMesh>(nullptr,FittingPaths[I],nullptr,LOAD_NoWarn);
        if (!Kits[I] || Kits[I]->GetStaticMaterials().Num()!=1)
        {
            Out.Error=TEXT("C8 needs the original pool-family stainless base flange and saddle packages.");
            return false;
        }
    }

    TArray<FSourceBox> SolidShapes;
    TArray<FSourceFitting> Fittings;
    UE::Geometry::FDynamicMesh3 Surface;
    if (!ReadGeometry(SolidShapes,Fittings,Surface))
    {
        Out.Error=TEXT("The pinned C8 dry construction data could not be decoded.");
        return false;
    }
    Out.Draw=Attach<UDynamicMeshComponent>(Owner,Root,DrawTag);
    Out.Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Out.Draw->ConfigureMaterialSet(Materials);
    Out.Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Out.Draw->SetMesh(MoveTemp(Surface));
    Out.Draw->RegisterComponent();
    for (const auto& Shape:SolidShapes)
    {
        const auto Rotation=FRotationMatrix::MakeFromXZ(Axes(Shape.Forward),Axes(Shape.Up)).ToQuat();
        auto* Part=Attach<UBoxComponent>(Owner,Root,SolidTag,FTransform(Rotation,Cm(Shape.Center)));
        Part->InitBoxExtent(Cm(Shape.Size)*.5);
        Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Part->SetGenerateOverlapEvents(false);
        Part->RegisterComponent();
        Out.Solids.Add(Part);
    }
    for (const auto& Prop:Fittings)
    {
        const FVector Front=FVector::CrossProduct(Axes(Prop.Right),FVector::UpVector);
        const auto Rotation=FRotationMatrix::MakeFromXZ(Front,FVector::UpVector).ToQuat();
        auto* Part=Attach<UStaticMeshComponent>(Owner,Root,FittingTag,FTransform(Rotation,Cm(Prop.Anchor)));
        Part->SetStaticMesh(Kits[Prop.Kind]);
        Part->SetMaterial(0,Materials.Last());
        Part->SetCastShadow(false);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->RegisterComponent();
        Out.Fittings.Add(Part);
    }
    return true;
}
}
