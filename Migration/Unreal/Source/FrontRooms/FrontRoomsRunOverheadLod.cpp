#include "FrontRoomsRunOverheadLod.h"

#include "FrontRoomsRunOverheadLodMaterial.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Algo/Find.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Scalability.h"
#include "SceneView.h"

namespace FrontRoomsRunOverheadLod
{
    namespace Source = frontrooms::migration::run_overhead;
    namespace Lod = frontrooms::migration::office_lod;

    namespace
    {
        struct FTier
        {
            UStaticMesh* Mesh = nullptr;
            TArray<UMaterialInterface*, TInlineAllocator<4>> Stock;
            TArray<UMaterialInterface*, TInlineAllocator<4>> Fade;
        };

        void AssignMaterials(UInstancedStaticMeshComponent& Batch,
            TConstArrayView<UMaterialInterface*> Materials)
        {
            for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
                if (Batch.GetMaterial(Slot) != Materials[Slot]) Batch.SetMaterial(Slot,Materials[Slot]);
        }

        UInstancedStaticMeshComponent* MakeBatch(UInstancedStaticMeshComponent& Near, UStaticMesh& Mesh,
            TConstArrayView<UMaterialInterface*> Materials, bool bFade, const TCHAR* Kit, int32 Tier,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto* Owner = Near.GetOwner();
            auto* Batch = NewObject<UInstancedStaticMeshComponent>(Owner,NAME_None,RF_Transient);
            Owner->AddInstanceComponent(Batch);
            Batch->SetupAttachment(Near.GetAttachParent());
            Batch->SetRelativeTransform(Near.GetRelativeTransform());
            Batch->SetMobility(Near.Mobility);
            Batch->SetStaticMesh(&Mesh);
            Batch->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetCastShadow(false);
            Batch->SetAffectDistanceFieldLighting(false);
            if (bFade) Batch->SetNumCustomDataFloats(2);
            AssignMaterials(*Batch,Materials);
            FrontRoomsRunD9::Mark(*Batch,frontrooms::migration::run_d9::Receiver::High);
            Batch->ComponentTags.Add(FName(*FString::Printf(TEXT("%s.LOD%d.%s"),Kit,Tier,bFade ? TEXT("Fade") : TEXT("Opaque"))));
            Batch->RegisterComponent();
            Owned.Add(Batch);
            return Batch;
        }

        FVector EngineAxis(const Source::AlarmPoint& Point)
        {
            return FVector(Point.z,Point.x,Point.y);
        }
    }

    bool FState::Track(UInstancedStaticMeshComponent& Near, const TCHAR* Kit, PartKind Kind,
        TConstArrayView<FTransform> Instances, UMaterialInterface* JunctionIvory,
        TArray<TWeakObjectPtr<USceneComponent>>& Owned)
    {
        const Source::LodProfile* Profile = Algo::FindBy(Source::LodProfiles,Kind,&Source::LodProfile::kind);
        if (!Profile || Near.GetInstanceCount() != 0 || !Near.GetOwner() || !Near.GetAttachParent()) return false;
        const int32 Levels = static_cast<int32>(Profile->count);
        FTier Tiers[3];
        for (int32 Tier = 0; Tier < Levels; ++Tier)
        {
            FTier& Out = Tiers[Tier];
            Out.Mesh = Tier == 0 ? Near.GetStaticMesh().Get() : LoadTier(Kit,Tier);
            if (!Out.Mesh) return false;
            const auto& Slots = Out.Mesh->GetStaticMaterials();
            for (const auto& Slot : Slots)
            {
                auto* Stock = ResolveStock(Slot,JunctionIvory);
                auto* Fade = Stock ? LoadFade(*Stock) : nullptr;
                if (!Stock || !Fade) return false;
                Out.Stock.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Stock));
                Out.Fade.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Fade));
            }
            if (Slots.IsEmpty()) return false;
        }

        auto& Group = Groups.AddDefaulted_GetRef();
        Group.Profile = Profile;
        Group.Opaque[0] = &Near;
        Near.ComponentTags.Add(FName(*FString::Printf(TEXT("%s.LOD0.Opaque"),Kit)));
        for (int32 Tier = 0; Tier < Levels; ++Tier)
        {
            const FTier& Assets = Tiers[Tier];
            if (Tier > 0) Group.Opaque[Tier] = MakeBatch(Near,*Assets.Mesh,Assets.Stock,false,Kit,Tier,Owned);
            Group.Fade[Tier] = MakeBatch(Near,*Assets.Mesh,Assets.Fade,true,Kit,Tier,Owned);
        }
        Group.Placements.Reserve(Instances.Num());
        for (const FTransform& Pose : Instances)
        {
            auto& Placement = Group.Placements.AddDefaulted_GetRef();
            Placement.Pose = Pose;
            FLease& First = Placement.Leases[0];
            First.Tier = 0;
            First.Id = Near.AddInstanceById(Pose);
        }
        return true;
    }

    void FState::Present(FGroup& Group,FPlacement& Placement,const Source::LodDraws& Draws)
    {
        FLease Old[] = {Placement.Leases[0],Placement.Leases[1]};
        for (FLease& Lease : Placement.Leases) Lease = {};
        const auto BatchOf = [&](int32 Tier,bool bFade)
        {
            return bFade ? Group.Fade[Tier].Get() : Group.Opaque[Tier].Get();
        };
        for (int32 I = 0; I < Draws.count; ++I)
        {
            const Source::LodDraw Draw = Draws.items[I];
            const bool bFade = Draw.mode != Source::LodDrawMode::Opaque;
            auto* Batch = BatchOf(Draw.tier,bFade);
            if (!Batch) continue;
            FLease& Next = Placement.Leases[I];
            for (FLease& Lease : Old)
            {
                if (!Lease.Id.IsValid() || Lease.Tier != Draw.tier || Lease.bFade != bFade) continue;
                Next = Lease;
                Lease.Id = {};
                break;
            }
            if (!Next.Id.IsValid())
            {
                Next.Tier = Draw.tier;
                Next.bFade = bFade;
                Next.Id = Batch->AddInstanceById(Placement.Pose);
            }
            if (bFade && Next.Id.IsValid() && (Next.Split != Draw.split || Next.Mode != Draw.mode))
            {
                const float Data[]{Draw.split,Draw.mode == Source::LodDrawMode::KeepBelow ? 1.f : 0.f};
                Batch->SetCustomDataById(Next.Id,Data);
                Next.Split = Draw.split;
                Next.Mode = Draw.mode;
            }
        }
        for (const FLease& Lease : Old)
            if (Lease.Id.IsValid())
                if (auto* Batch = BatchOf(Lease.Tier,Lease.bFade); Batch && Batch->IsRegistered())
                    Batch->RemoveInstancesById(MakeArrayView(&Lease.Id,1),false);
    }

    void FState::UpdateForView(const FVector& Eye,float VerticalTan,float LodBias,float Seconds)
    {
        if (!FMath::IsFinite(VerticalTan) || VerticalTan <= 0.f || !FMath::IsFinite(LodBias) || LodBias <= 0.f) return;
        for (FGroup& Group : Groups)
        {
            const auto* Near = Group.Opaque[0].Get();
            if (!Near || !Near->IsRegistered()) continue;
            const auto& Profile = *Group.Profile;
            const FVector Anchor = EngineAxis(Profile.anchor)*100.;
            const FTransform Root = Near->GetComponentTransform();
            for (FPlacement& Placement : Group.Placements)
            {
                const FTransform WorldPose = Placement.Pose*Root;
                const float Range = static_cast<float>(FVector::Distance(WorldPose.TransformPosition(Anchor),Eye)*.01);
                const float Scale = static_cast<float>(WorldPose.GetScale3D().GetAbsMax());
                const int32 Tier = static_cast<int32>(Lod::Select({Profile.heights.data(),Profile.count},Profile.size,Range,
                    VerticalTan,LodBias,Scale));
                Present(Group,Placement,Placement.State.Advance(Tier,static_cast<int32>(Profile.count),Seconds,true));
            }
        }
    }

    void FState::Reset()
    {
        for (FGroup& Group : Groups)
            for (FPlacement& Placement : Group.Placements)
                Present(Group,Placement,{});
        Groups.Reset();
        LastViewTime.Reset();
    }

    void FState::Tick()
    {
        if (Groups.IsEmpty()) return;
        const auto* Component = Groups[0].Opaque[0].Get();
        const auto* World = Component ? Component->GetWorld() : nullptr;
        const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
        const auto* Camera = Player && Player->IsLocalController() ? Player->PlayerCameraManager.Get() : nullptr;
        if (!Camera) return;
        const auto& View = Camera->GetCameraCacheView();
        if (View.ProjectionMode != ECameraProjectionMode::Perspective || View.AspectRatio <= 0.f) return;
        float Tan = FMath::Tan(FMath::DegreesToRadians(View.FOV)*.5f)/View.AspectRatio;
        FVector Eye = Camera->GetCameraLocation();
        FSceneViewProjectionData Projection;
        if (const auto* Local = Player->GetLocalPlayer();
            Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
            Local->GetProjectionData(Local->ViewportClient->Viewport,Projection))
        {
            if (!Projection.IsPerspectiveProjection()) return;
            Tan = static_cast<float>(1./Projection.ProjectionMatrix.M[1][1]);
            Eye = Projection.ViewOrigin;
        }
        constexpr float QualityBias[] = {.4f,.7f,1.f,2.f};
        const int32 Quality = FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality,0,3);
        const double Now = World->GetTimeSeconds();
        const float Seconds = LastViewTime ? static_cast<float>(FMath::Max(0.,Now-*LastViewTime)) : 0.f;
        LastViewTime = Now;
        UpdateForView(Eye,Tan,QualityBias[Quality],Seconds);
    }
}
