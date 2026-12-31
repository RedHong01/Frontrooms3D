#include "FrontRoomsStructuresSP3Lighting.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsTracedLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"

namespace FrontRoomsStructuresSP3
{
    namespace Policy = frontrooms::migration::structures_sp3::lighting;

    namespace
    {
        // FrontRoomsTrofferKit.LensDrive for the default Level 0 fixture.
        const FLinearColor DefaultLensDrive(1.8f, 2.1f * (1.8f / 2.2f), 1.8f * (1.8f / 2.2f));

        void WriteLens(UInstancedStaticMeshComponent& Component, int32 Index, FLinearColor Authored, float Level)
        {
            const auto Color = FrontRoomsLampLens::LinearPropertyBlockEmission(Authored * Level);
            const float Channels[FrontRoomsLampLens::ColorChannels] = {Color.R, Color.G, Color.B};
            Component.SetCustomData(Index, MakeArrayView(Channels));
        }
    }

    FLighting::FLighting(int32 FirstShadowOrdinal,Policy::Position InSourceSite,int32 InSourceDistrict)
        : NextShadowOrdinal(FirstShadowOrdinal), SourceSite(InSourceSite), SourceDistrict(InSourceDistrict) {}

    void FLighting::Add(USpotLightComponent& Light, FVector SourceLocal, FSpec Spec,
        UInstancedStaticMeshComponent* Lens, int32 LensIndex, const FLinearColor* LensDrive)
    {
        // Original source site is part of each lamp's deterministic mode seed.
        const Policy::Position SourceWorld{float(SourceLocal.Y / 100.)+SourceSite.x,
            float(SourceLocal.Z / 100.)+SourceSite.y,float(SourceLocal.X / 100.)+SourceSite.z};
        auto& Entry = Lamps.AddDefaulted_GetRef();
        Entry.State.spec = Spec;
        Entry.State.mode = Policy::Roll(SourceWorld,!Spec.hasLens,SourceDistrict);
        Entry.State.ordinal = NextShadowOrdinal;
        if (!Spec.outside) ++NextShadowOrdinal;
        Entry.Light = &Light;
        Entry.Lens = Lens;
        Entry.LensIndex = LensIndex;
        Entry.PeakIntensity = Light.Intensity;
        Entry.LensDrive = LensDrive ? *LensDrive : DefaultLensDrive;
        if (Lens) WriteLens(*Lens, LensIndex, Entry.LensDrive, Spec.scale);
    }

    void FLighting::Tick(float Seconds, FVector Eye, bool bCurrent, bool bForceCapture, bool bReduceFlashing,
        bool bGameModes, TFunctionRef<bool(FVector)> IsLensVisible)
    {
        const bool bRefresh = !bHasTicked || bPreviousForced != bForceCapture || bPreviousCurrent != bCurrent;
        const bool bBudget = Clock.BudgetDue(Seconds, bRefresh);
        bHasTicked = true;
        bPreviousForced = bForceCapture;
        bPreviousCurrent = bCurrent;
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (auto& Entry : Lamps)
        {
            auto* Light = Entry.Light.Get();
            if (!Light) continue;
            const FVector Position = Light->GetComponentLocation();
            auto& State = Entry.State;
            if (bBudget)
                State.RefreshBudget(FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye, Position) * .01), bTraced), bCurrent, bForceCapture);
            auto* Lens = Entry.Lens.Get();
            State.TickMode(Seconds, bCurrent, !Lens || IsLensVisible(Position), bReduceFlashing, bGameModes);
            const auto& Desired = State.output;
            if (Light->IsVisible() != Desired.visible) Light->SetVisibility(Desired.visible);
            if (Desired.visible)
            {
                const float Intensity = Entry.PeakIntensity * Desired.direct;
                if (Light->Intensity != Intensity) Light->SetIntensity(Intensity);
            }
            const bool bShadow = Desired.shadow || (bTraced && Desired.visible && !State.spec.noShadow);
            if (bBudget && Light->CastShadows != bShadow) Light->SetCastShadows(bShadow);
            if (Lens && Desired.writeLens) WriteLens(*Lens, Entry.LensIndex, Entry.LensDrive, Desired.lens);
        }
    }
}
