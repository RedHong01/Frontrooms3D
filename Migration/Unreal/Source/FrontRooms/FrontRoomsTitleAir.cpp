#include "FrontRoomsTitleAir.h"

#include "Components/PrimitiveComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "FrontRoomsFixtureDust.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsSquareLamps.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace FrontRoomsTitleAir
{
    namespace
    {
        constexpr int32 MaxShafts = 96;
        constexpr float DustLevelIntensity = 5.f;
        constexpr double DustKeepSeconds = 2.;
    }

    void FState::SetAmbientTone(UPostProcessComponent& Presentation, UMaterialInstanceDynamic* Material)
    {
        if (!Air) Air = MakeShared<FrontRoomsAirAnalytic::FTitleFrame>();
        Air->Ambient = Material;
        Air->Presentation = &Presentation;
    }

    void FState::BeginFrame(const frontrooms::migration::TitleLightGate& Gate)
    {
        if (!Air) Air = MakeShared<FrontRoomsAirAnalytic::FTitleFrame>();
        Air->Gate = Gate;
        Air->Lamps.Reset();
        LitShafts = 0;
    }

    void FState::AddLamp(AActor& Owner, ULocalLightComponent* Light, UPrimitiveComponent* Lens, bool bTroffer,
        float UnityIntensity, UPrimitiveComponent* NorthLens)
    {
        using namespace FrontRoomsSquareLamps;
        auto* Spot = Cast<USpotLightComponent>(Light);
        if (!Air->Gate.gate || !Spot || !Spot->IsRegistered() || !Spot->IsVisible() || UnityIntensity <= 0.f) return;
        const FVector Extent = Lens ? Lens->Bounds.BoxExtent : FVector::ZeroVector;
        if (NorthLens) Air->Lamps.Add({Spot, PairHalfCm, UnityIntensity, LensAreaM2});
        else Air->Lamps.Add({Spot, FVector2D(Extent.Y, Extent.X), UnityIntensity});
        if (!bTroffer || !Lens || !Owner.GetWorld() || !FApp::CanEverRender()) return;

        auto* Parent = Spot->GetAttachParent();
        if (!Parent) return;
        const TWeakObjectPtr<USpotLightComponent> Key(Spot);
        FShaft* Existing = Shafts.Find(Key);
        if (!Existing && Shafts.Num() >= MaxShafts) return;
        FShaft& Shaft = Existing ? *Existing : Shafts.Add(Key);
        Shaft.Seen = Owner.GetWorld()->GetRealTimeSeconds();
        const FVector LightPosition = Spot->GetComponentLocation();
        const UPrimitiveComponent* const Lit[] = {Lens, NorthLens};
        const FVector2D LensHalf = NorthLens ? DustHalfMetres : FrontRoomsFixtureDust::LongLensHalfMetres;
        for (int32 Side = 0; Side < UE_ARRAY_COUNT(Lit); ++Side)
        {
            if (!Lit[Side]) continue;
            const FVector LensCentre(Lit[Side]->Bounds.Origin.X, Lit[Side]->Bounds.Origin.Y, LightPosition.Z + 3.);
            const FVector Local = Parent->GetComponentTransform().InverseTransformPosition(LensCentre);
            auto& Volume = Shaft.Volumes[Side];
            if (!Volume.IsValid())
                Volume = FrontRoomsFixtureDust::Create(Owner, *Parent, Local, Spot->GetLightColor(),
                    FVector2D(LightPosition.Y * .01, LightPosition.X * .01), LensHalf, Side * FrontRoomsFixtureDust::SecondLensSeed);
            if (!Volume.IsValid()) continue;
            FrontRoomsFixtureDust::Drive(*Volume, UnityIntensity / DustLevelIntensity);
            Shaft.bLit = true;
            ++LitShafts;
        }
    }

    void FState::Remove(AActor& Owner, const FShaft& Shaft)
    {
        for (const auto& Volume : Shaft.Volumes)
            if (auto* Part = Volume.Get())
            {
                Owner.RemoveInstanceComponent(Part);
                Part->DestroyComponent();
            }
    }

    void FState::FinishFrame(USceneComponent& Root, FVector Eye, bool bUseMapView)
    {
        const auto* World = Root.GetWorld();
        if (!World || !Root.GetOwner()) return;
        const double Now = World->GetRealTimeSeconds();
        for (auto It = Shafts.CreateIterator(); It; ++It)
        {
            auto& Shaft = It.Value();
            if (!Shaft.Volumes[0].IsValid() || !It.Key().IsValid() || Now - Shaft.Seen >= DustKeepSeconds)
            {
                Remove(*Root.GetOwner(), Shaft);
                It.RemoveCurrent();
            }
            else if ((!Air->Gate.gate || Now > Shaft.Seen) && Shaft.bLit)
            {
                for (const auto& Volume : Shaft.Volumes)
                    if (Volume.IsValid()) FrontRoomsFixtureDust::Drive(*Volume, 0.f);
                Shaft.bLit = false;
            }
        }

        if (bUseMapView || !Air->Gate.gate || !FApp::CanEverRender())
        {
            if (View) View->Deactivate();
            return;
        }
        if (!View) View = MakeShared<FrontRoomsAirAnalytic::FView>();
        const auto Quality = FrontRoomsProceduralAir::GetQuality();
        if (Quality == FrontRoomsProceduralAir::EQuality::High && View->UpdateTitle(Root, Eye, *Air, true, false)) return;
        if (!View->UpdateTitle(Root, Eye, *Air, false, Quality == FrontRoomsProceduralAir::EQuality::Off))
            View->Deactivate();
    }

    void FState::Reset(AActor& Owner)
    {
        if (View) View->Reset();
        for (const auto& Entry : Shafts) Remove(Owner, Entry.Value);
        Shafts.Reset();
        Air.Reset();
        View.Reset();
        LitShafts = 0;
    }
}
