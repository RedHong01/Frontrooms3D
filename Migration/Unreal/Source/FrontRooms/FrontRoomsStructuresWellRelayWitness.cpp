#include "FrontRoomsStructuresWellRelayWitness.h"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SphereComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsStructuresWellRelayWitnessData.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStructuresSP3Materials.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresWellRelayWitness
{
namespace
{
    namespace Data=FrontRoomsStructuresWellRelayWitnessData;

    constexpr int32 ExpectedVertices[]={550,515};
    constexpr int32 ExpectedIndices[]={2496,2304};
    constexpr int32 ExpectedSlots[]={0,0};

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
                // Retain the captured stock primitive UVs in the Unreal convention.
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

static bool BuildDraw(AActor& Owner,USceneComponent& Root,const FTransform& Pose,FParts& Out)
{
    if (const auto* Installed=Out.Draw.Get())
        return Installed->GetOwner()==&Owner && Installed->GetAttachParent()==&Root;
    Out={};
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("The SP2 F1 Relay sightline witness art requires its own district root.");
        return false;
    }

    // Both structures scenes call the same original Unity RelayStandIn material factory.
    auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(
        nullptr,FrontRoomsStructuresSP3Materials::WitnessMaterial,nullptr,LOAD_NoWarn));
    if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
    {
        Out.Error=TEXT("SP2 F1 Relay witness requires the existing opaque Scene 4 sightline material.");
        return false;
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry))
    {
        Out.Error=TEXT("The pinned SP2 F1 Relay sightline witness triangle and texture coordinate table was invalid.");
        return false;
    }

    auto* Draw=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
    Owner.AddInstanceComponent(Draw);
    Draw->SetupAttachment(&Root);
    Draw->SetMobility(EComponentMobility::Movable);
    Draw->SetRelativeTransform(Pose);
    Draw->ConfigureMaterialSet({Material});
    Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
    Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Draw->SetCanEverAffectNavigation(false);
    Draw->SetMesh(MoveTemp(Geometry));
    Draw->RegisterComponent();
    Out.Draw=Draw;
    return true;
}

static void MountCollider(AActor& Owner,USceneComponent& Root,UShapeComponent& Shape,FVector Centre)
{
    Owner.AddInstanceComponent(&Shape);
    Shape.SetupAttachment(&Root);
    Shape.SetMobility(EComponentMobility::Movable);
    Shape.SetRelativeLocation(Centre);
    Shape.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    Shape.SetGenerateOverlapEvents(false);
    Shape.SetCanEverAffectNavigation(false);
    Shape.RegisterComponent();
}

bool Build(AActor& Owner,USceneComponent& Root,FParts& Out)
{
    return BuildDraw(Owner,Root,FTransform::Identity,Out);
}

bool BuildStandIn(AActor& Owner,USceneComponent& Root,FVector Feet,FVector FacingPoint,FParts& Out)
{
    // SP2 was captured in district space. Subtract its actual exported anchor and
    // undo its facing before applying the new Unity RelayStandIn root pose.
    const FVector CapturedFeet(1050.,1629.998779296875,900.);
    const FVector CapturedForward(-1.1920929e-7,-1.00000012,0.);
    const FVector Facing=FacingPoint-Feet;
    const double Yaw=Facing.SizeSquared2D()>1. ? FMath::Atan2(Facing.Y,Facing.X) : 0.;
    const double CapturedYaw=FMath::Atan2(CapturedForward.Y,CapturedForward.X);
    const FQuat Turn(FVector::UpVector,Yaw-CapturedYaw);
    const FTransform Pose(Turn,Feet-Turn.RotateVector(CapturedFeet));
    if (const auto* Draw=Out.Draw.Get(); Draw && !Draw->GetRelativeTransform().Equals(Pose))
    {
        Out.Error=TEXT("The Relay stand-in already uses a different district pose.");
        return false;
    }
    if (!BuildDraw(Owner,Root,Pose,Out)) return false;
    if (!Out.Body.IsValid())
    {
        auto* Body=NewObject<UCapsuleComponent>(&Owner,NAME_None,RF_Transient);
        Body->InitCapsuleSize(30.f,87.5f); // Unity radius .5, height 2, X/Z scale .6, Y scale .875.
        MountCollider(Owner,Root,*Body,Feet+FVector(0.,0.,87.5));
        Out.Body=Body;
    }
    if (!Out.Head.IsValid())
    {
        auto* Head=NewObject<USphereComponent>(&Owner,NAME_None,RF_Transient);
        Head->InitSphereRadius(15.f); // Unity radius .5 at .30 scale.
        MountCollider(Owner,Root,*Head,Feet+FVector(0.,0.,190.));
        Out.Head=Head;
    }
    return true;
}
}
