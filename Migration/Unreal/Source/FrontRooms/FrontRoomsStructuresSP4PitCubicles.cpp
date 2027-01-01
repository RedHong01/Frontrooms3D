#include "FrontRoomsStructuresSP4PitCubicles.h"
#include "FrontRoomsPropUse.h"

#include "../../../UnrealCore/FrontRoomsStructuresSP4PitCubicles.hpp"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresSP4PitCubicles
{
    namespace Pit=frontrooms::structures::sp4::pit_cubicles;
    namespace Office=frontrooms::structures::sp4;

    namespace
    {
        constexpr const TCHAR* FinishNames[]={TEXT("Prop_SteelPutty"),TEXT("Prop_PlasticBlack"),TEXT("Prop_FabricCubicle")};

        FVector Centimetres(Office::V V)
        {
            return FVector(V.z,V.x,V.y)*100.;
        }

        template<class T>
        T* Part(AActor& Owner,USceneComponent& Root)
        {
            auto* Item=NewObject<T>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Item);
            Item->SetupAttachment(&Root);
            Item->SetMobility(Root.Mobility);
            Item->SetCanEverAffectNavigation(false);
            return Item;
        }

        struct FNativeKit
        {
            UStaticMesh* Mesh=nullptr;
            bool bNewOnly=false;
            TArray<UMaterialInterface*,TInlineAllocator<3>> Finishes;
        };

        int32 FinishIndex(const FStaticMaterial& Slot)
        {
            for (int32 Index=0;Index<UE_ARRAY_COUNT(FinishNames);++Index)
            {
                // The models know how to wear (FrontRoomsPropUse); the finishes of the pit are its own.
                const FName SourceName(FinishNames[Index]),UsedName(FString(FinishNames[Index])+FrontRoomsPropUse::Suffix);
                const FName BoundName(*FString::Printf(TEXT("M_%s"),FinishNames[Index])),BoundUsed(FString::Printf(TEXT("M_%s%s"),FinishNames[Index],FrontRoomsPropUse::Suffix));
                if (Slot.MaterialSlotName==SourceName || Slot.MaterialSlotName==UsedName || (Slot.MaterialInterface &&
                    (Slot.MaterialInterface->GetFName()==BoundName || Slot.MaterialInterface->GetFName()==BoundUsed))) return Index;
            }
            return INDEX_NONE;
        }

        bool Resolve(
            const Pit::Asset& Asset,TConstArrayView<UMaterialInterface*> Materials,FNativeKit& Out)
        {
            const FString Kit(UTF8_TO_TCHAR(Asset.kit));
            const FString Object=Asset.lod0?Kit+TEXT("_")+Kit+TEXT("_LOD0"):Kit;
            const FString Path=TEXT("/Game/FrontRooms/UnityImported/Props/")+Kit+TEXT("/")+Object+TEXT(".")+Object;
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn);
            if (!Mesh) return false;
            const auto& Authored=Mesh->GetStaticMaterials();
            const bool bPost=Kit.StartsWith(TEXT("Kit_PanelPost"));
            if (Authored.Num()!=(bPost?1:3)) return false;
            TBitArray<> Used(false,Materials.Num());
            for (const auto& Slot:Authored)
            {
                const int32 Finish=FinishIndex(Slot);
                if (!Materials.IsValidIndex(Finish) || Used[Finish] || (bPost && Finish!=0)) return false;
                Out.Finishes.Add(Materials[Finish]);
                Used[Finish]=true;
            }
            Out.Mesh=FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh);
            return Out.Mesh!=nullptr;
        }
    }

    void FParts::Reset(AActor& Owner)
    {
        const auto Destroy=[&Owner](USceneComponent* Item)
        {
            if (!Item || Item->GetOwner()!=&Owner) return;
            Owner.RemoveInstanceComponent(Item);
            Item->DestroyComponent();
        };
        for (const auto& Draw:Batches) Destroy(Draw.Get());
        for (const auto& Body:Bodies) Destroy(Body.Get());
        *this={};
    }

    template<class Emit>
    static bool Mount(AActor& Owner,USceneComponent& Root,FParts& Parts,TConstArrayView<Pit::Kit> Kits,
        int32 ExpectedBodies,Emit&& BuildLayout)
    {
        const int32 ExpectedMeshes=Kits.IsEmpty()?int32(Pit::Assets.size()):Kits.Num();
        if (Root.GetOwner()!=&Owner)
        {
            Parts.Error=TEXT("The original SP4 cubicle fixtures require their own district root.");
            return false;
        }
        if (!Parts.Batches.IsEmpty() || !Parts.Bodies.IsEmpty())
        {
            if (Parts.Batches.Num()==ExpectedMeshes && Parts.Bodies.Num()==ExpectedBodies)
            {
                for (const auto& Draw:Parts.Batches)
                    if (!Draw.IsValid() || Draw->GetAttachParent()!=&Root) return false;
                for (const auto& Body:Parts.Bodies)
                    if (!Body.IsValid() || Body->GetAttachParent()!=&Root) return false;
                return true;
            }
            Parts.Error=TEXT("Reset the existing SP4 cubicle fixtures before remounting.");
            return false;
        }
        Parts.Error.Reset();
        UMaterialInterface* Materials[UE_ARRAY_COUNT(FinishNames)]{};
        for (int32 Index=0;Index<UE_ARRAY_COUNT(FinishNames);++Index)
        {
            const auto* Name=FinishNames[Index];
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
            auto* Finish=FrontRoomsSurfaceBinding::PrepareForDraw(
                LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn));
            if (!Finish)
            {
                Parts.Error=FString::Printf(TEXT("SP4 original cubicle fixtures are missing material %s."),Name);
                return false;
            }
            Materials[Index]=Finish;
        }

        TArray<FNativeKit,TInlineAllocator<Pit::Assets.size()>> Native;
        std::array<int32,Pit::Assets.size()> BatchOf;
        BatchOf.fill(INDEX_NONE);
        for (int32 I=0;I<ExpectedMeshes;++I)
        {
            const int32 Kit=Kits.IsEmpty()?I:static_cast<int32>(Kits[I]);
            auto& Mesh=Native.AddDefaulted_GetRef();
            if (!Resolve(Pit::Assets[Kit],MakeArrayView(Materials),Mesh))
            {
                Parts.Error=FString::Printf(TEXT("SP4 office furniture needs its original %s mesh and slots."),
                    UTF8_TO_TCHAR(Pit::Assets[Kit].kit));
                return false;
            }
            switch (static_cast<Pit::Kit>(Kit))
            {
                case Pit::Kit::Panel135: case Pit::Kit::Short135: case Pit::Kit::Post135:
                case Pit::Kit::Panel216: case Pit::Kit::Short216: case Pit::Kit::Post216:
                    Mesh.bNewOnly=true;
                    break;
                default:
                    break;
            }
            BatchOf[Kit]=I;
        }

        for (const auto& Mesh:Native)
        {
            auto* Draw=Part<UInstancedStaticMeshComponent>(Owner,Root);
            Draw->SetStaticMesh(Mesh.Mesh);
            Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw->SetCastShadow(true);
            for (int32 Slot=0;Slot<Mesh.Finishes.Num();++Slot) Draw->SetMaterial(Slot,Mesh.Finishes[Slot]);
            Parts.Batches.Add(Draw);
            if (Mesh.bNewOnly) Parts.NewOnlyBatches.Add(Draw);
        }

        const auto Emit=[&](const Pit::Placement& Item)
        {
            auto* Draw=Parts.Batches[BatchOf[static_cast<int32>(Item.kit)]].Get();
            // Source +Z becomes native +X. Positive Unity heading rotates it to native +Y.
            Draw->AddInstance(FTransform(FRotator(0.,Item.yaw,0.),Centimetres(Item.foot)));
            if (Item.bodyKind==Pit::BodyKind::None) return;
            auto* Body=Part<UBoxComponent>(Owner,Root);
            Body->InitBoxExtent(Centimetres(Item.bodySize)*.5);
            const auto Rotation=FRotationMatrix::MakeFromXZ(Centimetres(Item.bodyForward),FVector::UpVector).ToQuat();
            Body->SetRelativeTransform(FTransform(Rotation,Centimetres(Item.bodyCentre)));
            Body->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Body->RegisterComponent();
            Parts.Bodies.Add(Body);
        };
        BuildLayout(Emit);
        for (const auto& Draw:Parts.Batches) Draw->RegisterComponent();
        return true;
    }

    bool Build(AActor& Owner,USceneComponent& Root,FParts& Parts)
    {
        return Mount(Owner,Root,Parts,{},Pit::PanelCount,[](auto&& Emit){ Pit::Build(Emit); });
    }

    bool BuildRaised(AActor& Owner,USceneComponent& Root,FParts& Parts)
    {
        return Mount(Owner,Root,Parts,MakeArrayView(Pit::RaisedKits.data(),int32(Pit::RaisedKits.size())),
            Pit::RaisedPanelCount,[](auto&& Emit){ Pit::BuildRaised(Emit); });
    }

    bool BuildPanelRows(AActor& Owner,USceneComponent& Root,FParts& Parts)
    {
        return Mount(Owner,Root,Parts,MakeArrayView(Pit::PanelRowKits.data(),int32(Pit::PanelRowKits.size())),
            Pit::WestGalleryPanelCount+Pit::SouthRampPanelCount,[](auto&& Emit){ Pit::BuildPanelRows(Emit); });
    }
}
