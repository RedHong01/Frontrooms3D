#include "FrontRoomsStructuresSP4LaylightLighting.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresSP4LaylightArt.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresSP4LaylightLighting
{
    namespace Original=frontrooms::structures::sp4::laylight;

    namespace
    {
        constexpr float PeakCandela=Original::SourceIntensity*FrontRoomsPhotometry::CandelaPerUnityIntensity;

        FVector ToCentimetres(Original::Position P)
        {
            return FVector(P.z,P.x,P.y)*100.;
        }

        int32 FindDiffuserSlot(const UInstancedStaticMeshComponent& Batch)
        {
            for (int32 Slot=0;Slot<Batch.GetNumMaterials();++Slot)
            {
                const auto* Finish=Batch.GetMaterial(Slot);
                if (Finish && Finish->GetFName()==TEXT("M_Prop_LaylightDiffuser")) return Slot;
            }
            return INDEX_NONE;
        }

        USpotLightComponent& Mount(AActor& Owner,USceneComponent& Root,int32 Index)
        {
            auto* Lamp=NewObject<UFrontRoomsPanelLightComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Lamp);
            Lamp->SetupAttachment(&Root);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetRelativeLocation(ToCentimetres(Original::Emitter(Index)));
            Lamp->SetRelativeRotation(FVector::DownVector.Rotation());
            Lamp->SetOuterConeAngle(Original::ConeOuterDegrees*.5f);
            Lamp->SetInnerConeAngle(Original::ConeInnerDegrees*.5f);
            Lamp->SetAttenuationRadius(Original::RangeMetres*100.f);
            Lamp->SetIntensityUnits(ELightUnits::Candelas);
            Lamp->SetIntensity(PeakCandela);
            const auto Tint=Original::Tint;
            Lamp->SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(Tint.x,Tint.y,Tint.z)));
            Lamp->SetCastShadows(false);
            Lamp->SetAffectReflection(true);
            // Each lamp stands for its share of the panels: twelve cover the 15 m by 12 m of the void.
            Lamp->SetLens(375.,400.);
            Lamp->RegisterComponent();
            return *Lamp;
        }
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root,const FrontRoomsStructuresSP4LaylightArt::FParts& Art)
    {
        Error.Reset();
        if (!Lights.IsEmpty())
        {
            if (Lights.Num()==int32(Original::SeatCount) && Batches.Num()==Art.BaysByVariant.Num() &&
                Lights[0].IsValid() && Lights[0]->GetAttachParent()==&Root && Root.GetOwner()==&Owner)
            {
                for (int32 Index=0;Index<Batches.Num();++Index)
                    if (Batches[Index].Mesh!=Art.BaysByVariant[Index])
                    {
                        Error=TEXT("The mounted SP4 lights belong to a different canopy assembly.");
                        return false;
                    }
                return true;
            }
            Error=TEXT("Reset the previous SP4 laylight state before mounting a new district.");
            return false;
        }

        if (Root.GetOwner()!=&Owner || Art.BaysByVariant.Num()!=4)
        {
            Error=TEXT("The original SP4 laylight art must be mounted before its lights.");
            return false;
        }
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,LiveDiffuser,nullptr,LOAD_NoWarn));
        if (!Material)
        {
            Error=TEXT("The generated SP4 per-bay diffuser material is missing. Bake -SP4LaylightOnly.");
            return false;
        }

        TArray<FBatch> ReadyBatches;
        TArray<FDiffuser> ReadyDiffusers;
        for (const auto& Item:Art.BaysByVariant)
        {
            auto* Batch=Item.Get();
            if (!Batch || Batch->GetOwner()!=&Owner || Batch->GetAttachParent()!=&Root)
            {
                Error=TEXT("A source laylight bay group is missing or mounted on a foreign district.");
                return false;
            }
            const int32 Slot=FindDiffuserSlot(*Batch);
            if (Slot==INDEX_NONE || Batch->NumCustomDataFloats!=0)
            {
                Error=TEXT("A source laylight bay group has no original diffuser or its instance color lane is occupied.");
                return false;
            }
            const int32 BatchId=ReadyBatches.Add({Batch,Batch->GetMaterial(Slot),Slot});
            for (int32 Instance=0;Instance<Batch->GetInstanceCount();++Instance)
            {
                FTransform Pose;
                if (!Batch->GetInstanceTransform(Instance,Pose,false))
                {
                    Error=TEXT("Could not read an authored SP4 diffuser position.");
                    return false;
                }
                const auto P=Pose.GetTranslation();
                const auto Driver=Original::NearestDriver({float(P.Y*.01),float(P.Z*.01),float(P.X*.01)});
                ReadyDiffusers.Add({{},BatchId,Instance,int32(Driver)});
            }
        }
        if (ReadyDiffusers.Num()!=int32(Original::BayCount))
        {
            Error=TEXT("The complete SP4 laylight requires the 20 original diffuser seats.");
            return false;
        }

        Source={};
        Batches=MoveTemp(ReadyBatches);
        Diffusers=MoveTemp(ReadyDiffusers);
        for (auto& Binding:Batches)
        {
            auto* Batch=Binding.Mesh.Get();
            Batch->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
            Batch->SetMaterial(Binding.DiffuserSlot,Material);
        }
        for (int32 Index=0;Index<int32(Original::SeatCount);++Index)
            Lights.Add(&Mount(Owner,Root,Index));
        PublishDiffusers(true);
        return true;
    }

    void FState::PublishDiffusers(bool bCurrent)
    {
        if (!bCurrent) return;
        TBitArray<> Dirty(false,Batches.Num());
        for (auto& Binding:Diffusers)
        {
            auto* Batch=Batches[Binding.Batch].Mesh.Get();
            if (!Batch) continue;
            const auto* Driver=Light(Binding.Driver);
            const bool bOn=Driver && Driver->IsRegistered() && Driver->IsVisible() &&
                Driver->GetOwner() && !Driver->GetOwner()->IsHidden();
            if (!Binding.Source.Sample({bOn?Driver->Intensity/PeakCandela:0.f,bOn},true)) continue;
            const auto Gamma=Original::GammaDrive(Binding.Source.shown);
            const auto Value=FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(Gamma.x,Gamma.y,Gamma.z));
            const float RGB[]={Value.R,Value.G,Value.B};
            if (Batch->SetCustomData(Binding.Instance,MakeArrayView(RGB))) Dirty[Binding.Batch]=true;
        }
        for (TConstSetBitIterator<> I(Dirty);I;++I)
            if (auto* Batch=Batches[I.GetIndex()].Mesh.Get()) Batch->MarkRenderInstancesDirty();
    }

    void FState::Tick(float DeltaSeconds,bool bCurrent,bool bForceCapture,bool bReduceFlashing,bool bGameLampModes)
    {
        if (Lights.IsEmpty()) return;
        // Original district Tick reads the rig's last actual intensity, before the host's Look tick.
        PublishDiffusers(bCurrent);
        Source.Advance({DeltaSeconds,bCurrent,bForceCapture,bReduceFlashing,bGameLampModes});
        for (int32 Index=0;Index<Lights.Num();++Index)
        {
            auto* Driver=Light(Index);
            if (!Driver) continue;
            const auto& Output=Source.lamps[Index].output;
            if (Driver->GetVisibleFlag()!=Output.visible) Driver->SetVisibility(Output.visible);
            if (Output.visible && Driver->Intensity!=PeakCandela*Output.direct)
                Driver->SetIntensity(PeakCandela*Output.direct);
        }
    }

    void FState::SetScale(int32 Driver,float Scale)
    {
        if (Lights.IsValidIndex(Driver)) Source.SetScale(Driver,Scale);
    }

    USpotLightComponent* FState::Light(int32 Driver) const
    {
        return Lights.IsValidIndex(Driver)?Lights[Driver].Get():nullptr;
    }

    void FState::Reset()
    {
        for (auto& Binding:Batches)
        {
            if (auto* Batch=Binding.Mesh.Get())
            {
                Batch->SetMaterial(Binding.DiffuserSlot,Binding.BaseDiffuser.Get());
                Batch->SetNumCustomDataFloats(0);
                Batch->MarkRenderInstancesDirty();
            }
        }
        for (auto& Lamp:Lights)
            if (auto* Driver=Lamp.Get()) Driver->DestroyComponent();
        Lights.Reset();
        Batches.Reset();
        Diffusers.Reset();
        Source={};
        Error.Reset();
    }
}
