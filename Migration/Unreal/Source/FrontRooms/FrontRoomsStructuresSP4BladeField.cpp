#include "FrontRoomsStructuresSP4BladeField.h"

#include "../../../UnrealCore/FrontRoomsStructuresSP4Blades.hpp"
#include "FrontRoomsStructuresSP4BladeTodayData.inl"
#include "FrontRoomsStructuresSP4CubicleTodayData.inl"
#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresSP4
{
    namespace
    {
        namespace Source=frontrooms::structures::sp4;
        FVector Cm(Source::V V) { return FVector(V.z,V.x,V.y)*100.; }

        struct FPanelMeshData
        {
            int32 GeometryBytes;
            int32 Base64Chars;
            TConstArrayView<const char*> Chunks;
            TConstArrayView<int32> SectionTriangles;
            TConstArrayView<int32> SectionMaterials;
        };

        bool DecodeTodayMesh(FDynamicMesh3& Geometry,const FPanelMeshData& Data)
        {
            FString Encoded;
            Encoded.Reserve(Data.Base64Chars);
            for (const char* Chunk:Data.Chunks) Encoded+=ANSI_TO_TCHAR(Chunk);
            TArray<uint8> Packed;
            if (Encoded.Len()!=Data.Base64Chars || !FBase64::Decode(Encoded,Packed)) return false;
            TArray<uint8> Bytes;
            Bytes.SetNumUninitialized(Data.GeometryBytes);
            if (!FCompression::UncompressMemory(NAME_Zlib,Bytes.GetData(),Bytes.Num(),Packed.GetData(),Packed.Num())) return false;

            FMemoryReader Reader(Bytes);
            Geometry.EnableAttributes();
            auto& Attr=*Geometry.Attributes();
            Attr.EnableMaterialID();
            for (int32 Section=0;Section<Data.SectionTriangles.Num();++Section)
            {
                int32 NumVertices=0,NumIndices=0;
                Reader<<NumVertices<<NumIndices;
                if (Reader.IsError() || NumVertices<1 || NumVertices>65535 ||
                    NumIndices!=3*Data.SectionTriangles[Section] ||
                    int64(NumVertices)*32+int64(NumIndices)*2>Reader.TotalSize()-Reader.Tell()) return false;
                const int32 Start=Geometry.MaxVertexID();
                const int32 NormalStart=Attr.PrimaryNormals()->MaxElementID();
                const int32 UvStart=Attr.PrimaryUV()->MaxElementID();
                for (int32 I=0;I<NumVertices;++I)
                {
                    float X,Y,Z,Nx,Ny,Nz,U,V;
                    Reader<<X<<Y<<Z<<Nx<<Ny<<Nz<<U<<V;
                    Geometry.AppendVertex(FVector(Z,X,Y)*100.);
                    Attr.PrimaryNormals()->AppendElement(FVector3f(Nz,Nx,Ny));
                    Attr.PrimaryUV()->AppendElement(FVector2f(U,1.f-V));
                }
                for (int32 I=0;I<NumIndices;I+=3)
                {
                    uint16 A,B,C;
                    Reader<<A<<B<<C;
                    if (A>=NumVertices || B>=NumVertices || C>=NumVertices) return false;
                    const int32 Id=Geometry.AppendTriangle(Start+A,Start+C,Start+B);
                    if (Id<0) return false;
                    Attr.PrimaryNormals()->SetTriangle(Id,{NormalStart+A,NormalStart+C,NormalStart+B});
                    Attr.PrimaryUV()->SetTriangle(Id,{UvStart+A,UvStart+C,UvStart+B});
                    Attr.GetMaterialID()->SetScalarValue(Id,Data.SectionMaterials[Section]);
                }
            }
            return !Reader.IsError() && Reader.Tell()==Reader.TotalSize();
        }


        template<class T>
        T& Add(AActor& Owner,USceneComponent& Root,FBladeField& Field)
        {
            auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Root);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCanEverAffectNavigation(false);
            Field.Parts.Add(Part);
            return *Part;
        }
    }

    void FBladeField::Reset(AActor& Owner)
    {
        for (auto& Item:Parts)
            if (auto* Part=Item.Get())
            {
                Owner.RemoveInstanceComponent(Part);
                Part->DestroyComponent();
            }
        *this=FBladeField();
    }

    void FBladeField::SetAssetsToday(bool bToday)
    {
        SetPanelAssetsToday(TodayPresentation.Get(),KitPresentation,bToday);
    }

    void SetPanelAssetsToday(USceneComponent* Today,TConstArrayView<TWeakObjectPtr<USceneComponent>> Kits,bool bToday)
    {
        if (!Today || Today->GetVisibleFlag()==bToday) return;
        Today->SetVisibility(bToday);
        for (const auto& Ref:Kits)
            if (auto* Kit=Ref.Get()) Kit->SetVisibility(!bToday);
    }

    static UDynamicMeshComponent* MountToday(AActor& Owner,USceneComponent& Root,FString& Error,
        const FPanelMeshData& SourceMesh)
    {
        TArray<UMaterialInterface*> Palette;
        for (const TCHAR* Name:BladeTodayData::SurfaceSlots)
        {
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Name,Name);
            auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
            if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
            {
                Error=FString::Printf(TEXT("SP4 TODAY is missing its original %s panel surface."),Name);
                return nullptr;
            }
            Palette.Add(Material);
        }
        FDynamicMesh3 Geometry;
        if (!DecodeTodayMesh(Geometry,SourceMesh))
        {
            Error=TEXT("Could not decode the original SP4 TODAY panels.");
            return nullptr;
        }
        auto* Component=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
        auto& Draw=*Component;
        Owner.AddInstanceComponent(Component);
        Draw.SetupAttachment(&Root);
        Draw.SetMobility(EComponentMobility::Movable);
        Draw.SetCanEverAffectNavigation(false);
        Draw.SetVisibility(false);
        Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Draw.ConfigureMaterialSet(Palette);
        Draw.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Draw.SetMesh(MoveTemp(Geometry));
        Draw.RegisterComponent();
        return Component;
    }

    bool MountBladeToday(AActor& Owner,USceneComponent& Root,FBladeField& Field)
    {
        namespace Data=BladeTodayData;
        constexpr int32 MaterialSlots[]={0,1};
        auto* Draw=MountToday(Owner,Root,Field.Error,
            {Data::GeometryBytes,Data::Base64Chars,Data::Chunks,Data::SectionTriangles,MaterialSlots});
        if (!Draw) return false;
        Field.Parts.Add(Draw);
        Field.TodayPresentation=Draw;
        return true;
    }

    USceneComponent* MountCubicleToday(AActor& Owner,USceneComponent& Root,FString& Error)
    {
        namespace Data=CubicleTodayData;
        return MountToday(Owner,Root,Error,
            {Data::GeometryBytes,Data::Base64Chars,Data::Chunks,Data::SectionTriangles,Data::SectionMaterials});
    }


    bool MountBladeField(AActor& Owner,USceneComponent& Root,FBladeField& Field)
    {
        Field.Reset(Owner);
        std::array<UStaticMesh*,Source::BladeAssets.size()> Assets{};
        for (std::size_t I=0;I<Assets.size();++I)
        {
            const FString Kit(UTF8_TO_TCHAR(Source::BladeAssets[I]));
            const FString Name=Kit+TEXT("_")+Kit+TEXT("_LOD0");
            const FString Path=TEXT("/Game/FrontRooms/UnityImported/Props/")+Kit+TEXT("/")+Name+TEXT(".")+Name;
            Assets[I]=LoadObject<UStaticMesh>(nullptr,*Path);
            if (!Assets[I])
            {
                Field.Error=FString::Printf(TEXT("SP4 missing authored freestanding screen %s."),*Kit);
                return false;
            }
            // Keep the imported authored slot assignment. Prewarm any pending
            // editor map before registering the actual native mesh instances.
            for (const auto& Slot:Assets[I]->GetStaticMaterials())
            {
                if (!FrontRoomsSurfaceBinding::PrepareForDraw(Slot.MaterialInterface))
                {
                    Field.Error=FString::Printf(TEXT("SP4 freestanding screen %s has an unbound authored material slot."),*Kit);
                    return false;
                }
            }
        }
        std::array<UInstancedStaticMeshComponent*,Source::BladeAssets.size()> Batches{};
        for (std::size_t I=0;I<Batches.size();++I)
        {
            auto& Batch=Add<UInstancedStaticMeshComponent>(Owner,Root,Field);
            Batch.SetStaticMesh(Assets[I]);
            Batch.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Batch.RegisterComponent();
            Batches[I]=&Batch;
            Field.KitPresentation.Add(&Batch);
        }
        Source::BuildBlades([&](Source::Blade Placement)
        {
            Batches[Placement.asset]->AddInstance(FTransform(FRotator(0.,Placement.yaw,0.),Cm(Placement.foot)));
            ++Field.ScreenCount;
            const auto Body=Source::BladeBody(Placement);
            auto& Collider=Add<UBoxComponent>(Owner,Root,Field);
            Collider.InitBoxExtent(Cm(Body.size)*.5);
            const auto Rotation=FRotationMatrix::MakeFromXZ(Cm(Body.forward),Cm(Body.up)).ToQuat();
            Collider.SetRelativeTransform(FTransform(Rotation,Cm(Body.center)));
            Collider.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Collider.RegisterComponent();
            ++Field.ColliderCount;
        });
        return true;
    }
}
