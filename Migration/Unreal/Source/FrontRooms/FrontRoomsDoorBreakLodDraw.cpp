#include "FrontRoomsDoorBreakLodDraw.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsDoorBreakLod
{
    UStaticMesh* FindPart(const FString& Family, const FString& Part, int32 Tier)
    {
        if (Tier < 0 || Tier >= Rules::Tiers) return nullptr;
        const FString Mesh = FString::Printf(TEXT("%s_%s_L%d"), *Family, *Part, Tier);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),
            *Family, *Mesh, *Mesh);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    bool FLeafDrawPair::Attach(UStaticMeshComponent& Source, TArray<FTier> NewTiers)
    {
        if (!Source.IsRegistered() || !Source.GetOwner() || NewTiers.Num() != Rules::Tiers ||
            Source.GetCollisionEnabled() != ECollisionEnabled::NoCollision) return false;

        for (const auto& Tier : NewTiers)
        {
            if (!Tier.Mesh.IsValid()) continue;
            if (Tier.Materials.Num() != Tier.Mesh->GetStaticMaterials().Num()) return false;
            for (const auto& Slot : Tier.Materials)
                if (!Slot.Stock.IsValid()) return false;
        }

        Reset();
        Original = &Source;
        bOriginalVisible = Source.IsVisible();
        Tiers = MoveTemp(NewTiers);
        auto* Owner = Source.GetOwner();
        for (FSlot& Slot : Slots)
        {
            auto* Component = NewObject<UStaticMeshComponent>(Owner,
                MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), TEXT("DoorLeafLod")), RF_Transient);
            Owner->AddInstanceComponent(Component);
            Component->SetupAttachment(&Source);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(Source.CastShadow);
            Component->LightingChannels = Source.LightingChannels;
            Component->SetVisibility(false, false);
            Component->RegisterComponent();
            Slot.Mesh = Component;
        }
        return true;
    }

    bool FLeafDrawPair::WasRecentlyRendered() const
    {
        for (const auto& Slot : Slots)
            if (auto* Draw = Slot.Mesh.Get(); Draw && Draw->IsVisible() && Draw->WasRecentlyRendered())
                return true;
        return false;
    }

    unsigned FLeafDrawPair::TierMask() const
    {
        unsigned Mask = 0;
        for (int32 Tier = 0; Tier < Tiers.Num(); ++Tier)
            if (Tiers[Tier].Mesh.IsValid()) Mask |= 1u << Tier;
        return Mask;
    }

    bool FLeafDrawPair::Apply(FSlot& Slot, const Rules::LodDraw& Draw,
        TFunctionRef<void(UMaterialInterface&, UMaterialInstanceDynamic&)> DriveFade)
    {
        auto* DrawMesh = Slot.Mesh.Get();
        if (!DrawMesh || !Tiers.IsValidIndex(Draw.tier)) return false;
        const auto& Tier = Tiers[Draw.tier];
        if (!Tier.Mesh.IsValid()) return false;
        const bool bFading = Draw.mode != Rules::LodDrawMode::Opaque;
        if (Draw.tier != Slot.Tier || bFading != Slot.bFading)
        {
            DrawMesh->EmptyOverrideMaterials();
            DrawMesh->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Tier.Mesh.Get()));
            Slot.Fades.Reset();
            Slot.Tier = INDEX_NONE;
            for (int32 Index = 0; Index < Tier.Materials.Num(); ++Index)
            {
                const auto& Material = Tier.Materials[Index];
                if (!bFading)
                {
                    DrawMesh->SetMaterial(Index, FrontRoomsSurfaceBinding::PrepareForDraw(Material.Stock.Get()));
                    continue;
                }
                auto* Parent = FrontRoomsSurfaceBinding::PrepareForDraw(Material.Fade.Get());
                if (!Parent) return false;
                auto* MID = DrawMesh->CreateDynamicMaterialInstance(Index, Parent);
                if (!MID) return false;
                if (auto* SourceInstance = Cast<UMaterialInstance>(Material.Stock.Get()))
                    MID->CopyMaterialUniformParameters(SourceInstance);
                Slot.Fades.Add(MID);
            }
            Slot.Tier = Draw.tier;
            Slot.bFading = bFading;
        }

        for (int32 Index = 0; Index < Slot.Fades.Num(); ++Index)
        {
            auto* MID = Slot.Fades[Index].Get();
            if (!MID) return false;
            MID->SetScalarParameterValue(FrontRoomsOfficeKitLod::FadeProgress, Draw.split);
            MID->SetScalarParameterValue(FrontRoomsOfficeKitLod::FadeIncoming,
                Draw.mode == Rules::LodDrawMode::KeepBelow ? 1.f : 0.f);
            DriveFade(*Tier.Materials[Index].Stock.Get(), *MID);
        }
        DrawMesh->SetVisibility(true, false);
        return true;
    }

    void FLeafDrawPair::Present(const Rules::LodDraws& Draws,
        TFunctionRef<void(UMaterialInterface&, UMaterialInstanceDynamic&)> DriveFade)
    {
        auto* Source = Original.Get();
        if (!Source) return;
        bool bReady = true;
        for (int32 I = 0; I < UE_ARRAY_COUNT(Slots); ++I)
        {
            auto& Slot = Slots[I];
            if (I < Draws.count) bReady &= Apply(Slot, Draws.items[I], DriveFade);
            else if (auto* DrawMesh = Slot.Mesh.Get()) DrawMesh->SetVisibility(false, false);
        }
        if (!bReady)
            for (const auto& Slot : Slots)
                if (auto* DrawMesh = Slot.Mesh.Get()) DrawMesh->SetVisibility(false, false);
        Source->SetVisibility(!bReady && bOriginalVisible, false);
    }

    void FLeafDrawPair::Reset()
    {
        for (auto& Slot : Slots)
        {
            if (auto* DrawMesh = Slot.Mesh.Get()) DrawMesh->DestroyComponent();
            Slot = {};
        }
        if (auto* Source = Original.Get()) Source->SetVisibility(bOriginalVisible, false);
        Original.Reset();
        Tiers.Reset();
    }
}
