#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsAirAnalytic.h"
#include "FrontRoomsWallRows.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "EngineUtils.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "../../../UnrealCore/FrontRoomsMapData.hpp"

namespace FrontRoomsProceduralAir
{
    namespace
    {
        constexpr TCHAR ConfigSection[] = TEXT("FrontRooms.Video");
        constexpr TCHAR ConfigKey[] = TEXT("VolumetricAir");
        constexpr float ScatteringPerMetre = .003f;
        constexpr float Albedo = .9f;
        constexpr float ForwardPhase = .6f;
        // Mean of the six axis samples from the main Unity scene's ambient probe.
        const FLinearColor SceneAmbient(.06431001f, .05407836f, .02743848f);
        const FLinearColor LowFallback(.055f, .053f, .047f);
        constexpr float TraceDistanceCm = 4000.f;
        constexpr double Tile = frontrooms::migration::MapConstants::CellSizeMeters * 100.0;
        constexpr double BoundaryMargin = 4.0; // keep a local volume inside its real wall, floor, and ceiling
        constexpr int32 HighCells = 32;
        constexpr int32 LowCells = 14;
        constexpr double HighRadiusCm = 1650.0;
        constexpr double LowRadiusCm = 1000.0;

        EQuality& QualityPreference()
        {
            static EQuality Quality = []
            {
                int32 Value = static_cast<int32>(EQuality::High);
                GConfig->GetInt(ConfigSection, ConfigKey, Value, GGameUserSettingsIni);
                FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAirQuality="), Value);
                return static_cast<EQuality>(FMath::Clamp(Value, 0, 2));
            }();
            return Quality;
        }

        bool IsEnabled(const TCHAR* Name)
        {
            const IConsoleVariable* Fog = IConsoleManager::Get().FindConsoleVariable(Name);
            return Fog && Fog->GetInt() != 0;
        }

        bool LocalVolumesAvailable()
        {
            return IsEnabled(TEXT("r.LocalFogVolume")) && IsEnabled(TEXT("r.SupportLocalFogVolumes"));
        }

        FVector CellCenter(FIntPoint Cell)
        {
            // Shared with CellPoint: the portable map stores East in X, Unreal stores East in Y.
            return FVector((Cell.Y + .5) * Tile, (Cell.X + .5) * Tile, 0.0);
        }

        template<class T>
        void RemoveComponent(AActor& Owner, TWeakObjectPtr<T> Component)
        {
            if (T* Valid = Component.Get())
            {
                Owner.RemoveInstanceComponent(Valid);
                Valid->DestroyComponent();
            }
        }

        ULocalFogVolumeComponent* CreateCellVolume(AActor& Owner, USceneComponent& Root,
            const FVector& Center, double Radius, EQuality Effective)
        {
            auto* Fog = NewObject<ULocalFogVolumeComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Fog);
            Fog->SetupAttachment(&Root);
            Fog->SetMobility(EComponentMobility::Movable);
            Fog->SetRelativeLocation(Center);
            Fog->SetRelativeScale3D(FVector(Radius / ULocalFogVolumeComponent::GetBaseVolumeSize()));
            Fog->SetHeightFogExtinction(0.f);
            Fog->SetRadialFogExtinction(ScatteringPerMetre / Albedo);
            Fog->SetFogAlbedo(FLinearColor(Albedo, Albedo, Albedo));
            Fog->SetFogPhaseG(ForwardPhase);
            // The cheaper analytic path has no local-light integration in UE. This low ambient lets air
            // remain discernible without adding unshadowed spot beams. High gets light from the fixture itself.
            if (Effective == EQuality::Low) Fog->SetFogEmissive(LowFallback);
            Fog->RegisterComponent();
            return Fog;
        }
    }

    EQuality GetQuality() { return QualityPreference(); }

    void SetQuality(EQuality Quality, bool bSave)
    {
        QualityPreference() = Quality;
        if (bSave)
        {
            GConfig->SetInt(ConfigSection, ConfigKey, static_cast<int32>(Quality), GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
    }

    bool FState::NeedsRefresh() const
    {
        const EQuality Requested = GetQuality();
        return !bHasRefreshed || Report.Requested != Requested ||
            (Requested != EQuality::Off && bLocalAvailable != LocalVolumesAvailable()) ||
            (Requested == EQuality::High && bVolumetricAvailable != IsEnabled(TEXT("r.VolumetricFog")));
    }

    bool FState::EnableVolumetricFog(AActor& Owner, USceneComponent& Root)
    {
        if (VolumetricFog.IsValid()) return true;
        UWorld* World = Owner.GetWorld();
        if (!World || !World->Scene) return false;
        // A UE scene has one primary height fog. Respect a separate authored setup when present.
        for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
        {
            const auto* Existing = It->GetComponent();
            if (Existing && Existing->IsVisible() &&
                (Existing->FogDensity > 0.f || Existing->SecondFogData.FogDensity > 0.f))
                return Existing->bEnableVolumetricFog && Existing->VolumetricFogDistance > 0.f;
        }

        auto* Fog = NewObject<UExponentialHeightFogComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Fog);
        Fog->SetupAttachment(&Root);
        Fog->SetMobility(EComponentMobility::Movable);
        // The renderer requires a positive density to register the pass. The near-zero legacy layer
        // and zero global froxel extinction leave all map Air density to the registered cell volumes.
        Fog->SetFogDensity(.000001f);
        Fog->SetFogInscatteringColor(FLinearColor::Black);
        Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogExtinctionScale(0.f);
        Fog->SetVolumetricFogScatteringDistribution(ForwardPhase);
        Fog->SetVolumetricFogDistance(TraceDistanceCm);
        Fog->RegisterComponent();
        VolumetricFog = Fog;
        return true;
    }

    void FState::RemoveVolumetricFog(AActor& Owner)
    {
        RemoveComponent(Owner, VolumetricFog);
        VolumetricFog.Reset();
    }

    void FState::ClearVolumes(AActor& Owner)
    {
        for (const auto& Entry : Active)
            for (const auto& Volume : Entry.Value.Volumes) RemoveComponent(Owner, Volume);
        Active.Reset();
    }

    EQuality FState::Refresh(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld, TConstArrayView<FCell> Cells)
    {
        AnalyticRoot = &Root;
        AnalyticFocus = FocusWorld;
        LensHalfExtents.Reset();
        const bool bRequestChanged = Report.Requested != GetQuality();
        Report.Requested = GetQuality();
        bHasRefreshed = true;
        const bool bLocalChanged = bLocalAvailable != LocalVolumesAvailable();
        bLocalAvailable = LocalVolumesAvailable();
        bVolumetricAvailable = IsEnabled(TEXT("r.VolumetricFog"));

        const auto* World = Owner.GetWorld();
        const bool bReadyScene = !Cells.IsEmpty() && World && World->Scene;
        const bool bWantsHigh = Report.Requested == EQuality::High;
        bMarchCandidate = bReadyScene && bWantsHigh && FApp::CanEverRender() &&
            World->GetFeatureLevel() >= ERHIFeatureLevel::SM6;
        const bool bKeepMarch = bMarchCandidate && Report.bMarchTransport && !bLocalChanged;
        const bool bStockHigh = bReadyScene && bWantsHigh && bLocalAvailable && bVolumetricAvailable &&
            (bKeepMarch ? FallbackQuality == EQuality::High : EnableVolumetricFog(Owner, Root));
        FallbackQuality = bReadyScene && bLocalAvailable ? Report.Requested : EQuality::Off;
        if (FallbackQuality == EQuality::High && !bStockHigh) FallbackQuality = EQuality::Low;
        const EQuality Effective = bKeepMarch ? EQuality::High : FallbackQuality;
        if (Effective != EQuality::High) RemoveVolumetricFog(Owner);
        if (bRequestChanged || bLocalChanged || (Report.bMarchTransport && !bKeepMarch))
        {
            ReleaseViewTransport();
            ClearVolumes(Owner);
        }

        Report.Effective = Effective;
        Report.MapCells = 0;
        Report.LocalVolumes = 0;
        Report.ShadowedFixtures = 0;
        Report.ScatteringPerMetre = 0.f;
        Report.bOwnVolumetricFog = VolumetricFog.IsValid();
        if (Effective == EQuality::Off && !bMarchCandidate) return Effective;

        struct FCandidate
        {
            FCell Cell;
            double DistanceSquared;
        };
        TArray<FCandidate, TInlineAllocator<96>> Near;
        const FVector LocalFocus = Root.GetComponentTransform().InverseTransformPosition(FocusWorld);
        const bool bHigh = bMarchCandidate || Effective == EQuality::High;
        const double RadiusSquared = FMath::Square(bHigh ? HighRadiusCm : LowRadiusCm);
        for (const FCell& Cell : Cells)
        {
            const double Distance = FVector::DistSquaredXY(LocalFocus, CellCenter(Cell.Cell));
            if (Distance <= RadiusSquared && FMath::IsFinite(Cell.CeilingCm) && Cell.CeilingCm > 2 * BoundaryMargin)
                Near.Add({Cell, Distance});
        }
        Near.Sort([](const FCandidate& A, const FCandidate& B)
        {
            if (A.DistanceSquared != B.DistanceSquared) return A.DistanceSquared < B.DistanceSquared;
            if (A.Cell.Cell.Y != B.Cell.Cell.Y) return A.Cell.Cell.Y < B.Cell.Cell.Y;
            return A.Cell.Cell.X < B.Cell.Cell.X;
        });
        Near.SetNum(FMath::Min(Near.Num(), bHigh ? HighCells : LowCells), EAllowShrinking::No);

        TMap<FIntPoint, float> Desired;
        for (const auto& Candidate : Near) Desired.Add(Candidate.Cell.Cell, Candidate.Cell.CeilingCm);
        for (auto It = Active.CreateIterator(); It; ++It)
        {
            const float* Height = Desired.Find(It.Key());
            if (Height && FMath::IsNearlyEqual(*Height, It.Value().CeilingCm)) continue;
            for (const auto& Volume : It.Value().Volumes) RemoveComponent(Owner, Volume);
            It.RemoveCurrent();
        }

        for (const auto& Entry : Desired)
        {
            if (Active.Contains(Entry.Key)) continue;
            FActiveCell& ActiveCell = Active.Add(Entry.Key);
            ActiveCell.CeilingCm = Entry.Value;
            const double MaxRadius = Tile * .5 - BoundaryMargin;
            const double Height = Entry.Value - 2 * BoundaryMargin;
            const int32 Bands = FMath::CeilToInt32(Height / (2 * MaxRadius));
            const double BandHeight = Height / Bands;
            FVector Center = CellCenter(Entry.Key);
            for (int32 Band = 0; bLocalAvailable && Band < Bands; ++Band)
            {
                Center.Z = BoundaryMargin + (Band + .5) * BandHeight;
                const EQuality Fallback = bStockHigh ? EQuality::High : EQuality::Low;
                auto* Volume = CreateCellVolume(Owner, Root, Center, BandHeight * .5, Fallback);
                if (Report.bAnalyticTransport || Report.bMarchTransport) Volume->SetVisibility(false);
                ActiveCell.Volumes.Add(Volume);
            }
        }
        Report.MapCells = Active.Num();
        if (!Report.bAnalyticTransport && !Report.bMarchTransport)
            for (const auto& Entry : Active) Report.LocalVolumes += Entry.Value.Volumes.Num();
        if (Report.LocalVolumes > 0) Report.ScatteringPerMetre = ScatteringPerMetre;
        return Effective;
    }

    void FState::UseViewTransport(bool bLow, bool bMarch)
    {
        if (Report.bAnalyticTransport == bLow && Report.bMarchTransport == bMarch) return;
        Report.bAnalyticTransport = bLow;
        Report.bMarchTransport = bMarch;
        Report.LocalVolumes = 0;
        const bool bLocalVisible = !bLow && !bMarch;
        for (const auto& Entry : Active)
            for (const auto& Weak : Entry.Value.Volumes)
                if (auto* Volume = Weak.Get())
                {
                    Volume->SetVisibility(bLocalVisible);
                    if (bLocalVisible) ++Report.LocalVolumes;
                }
    }

    void FState::ReleaseViewTransport()
    {
        if (ViewTransport) ViewTransport->Reset();
        ViewTransport.Reset();
        Report.AnalyticLamps = 0;
        Report.MarchLamps = 0;
        Report.MarchLampsBeyondPrimary = 0;
        UseViewTransport(false, false);
    }

    void FState::ApplyRoomTone(const FrontRoomsWallRows::FState& WallRows)
    {
        auto* Root = AnalyticRoot.Get();
        const auto TryView = [&](bool bMarch, bool bMotesOnly = false)
        {
            if (!Root || !FApp::CanEverRender()) return false;
            if (!ViewTransport) ViewTransport = MakeShared<FrontRoomsAirAnalytic::FView>();
            return ViewTransport->Update(*Root, AnalyticFocus, WallRows, LensHalfExtents, bMarch, bMotesOnly, TitleAir.Get());
        };
        Report.WorldMotes = 0;
        if (Report.Requested == EQuality::Off)
        {
            if (TryView(false, true)) Report.WorldMotes = ViewTransport->WorldMoteCount();
            else if (ViewTransport) ViewTransport->Deactivate();
            return;
        }
        if (bMarchCandidate && TryView(true))
        {
            UseViewTransport(false, true);
            Report.Effective = EQuality::High;
            Report.MarchLamps = ViewTransport->LampCount();
            Report.WorldMotes = ViewTransport->WorldMoteCount();
            Report.MarchLampsBeyondPrimary = ViewTransport->LampsBeyondPrimary();
            Report.AnalyticLamps = 0;
            Report.ScatteringPerMetre = ScatteringPerMetre;
            RemoveVolumetricFog(*Root->GetOwner());
            Report.bOwnVolumetricFog = false;
            return;
        }
        if (Report.bMarchTransport)
        {
            ViewTransport->Deactivate();
            if (Root && FallbackQuality == EQuality::High && !EnableVolumetricFog(*Root->GetOwner(), *Root))
                FallbackQuality = EQuality::Low;
            Report.bOwnVolumetricFog = VolumetricFog.IsValid();
        }
        Report.Effective = FallbackQuality;
        Report.MarchLamps = 0;
        Report.MarchLampsBeyondPrimary = 0;
        if (FallbackQuality == EQuality::Low && TryView(false))
        {
            UseViewTransport(true, false);
            Report.AnalyticLamps = ViewTransport->LampCount();
            Report.WorldMotes = ViewTransport->WorldMoteCount();
            Report.ScatteringPerMetre = ScatteringPerMetre;
            return;
        }
        if (ViewTransport) ViewTransport->Deactivate();
        Report.AnalyticLamps = 0;
        UseViewTransport(false, false);
        for (auto& Entry : Active)
        {
            auto& Cell = Entry.Value;
            const auto Tone = WallRows.GetRoomTone(Entry.Key);
            if (Tone == Cell.LastTone) continue;
            Cell.LastTone = Tone;
            // Emissive supplies the ambient portion of native fog. Fixture scattering is driven separately.
            const FLinearColor Ambient = Tone ? SceneAmbient * *Tone :
                (Report.Effective == EQuality::Low ? LowFallback : FLinearColor::Black);
            for (const auto& Volume : Cell.Volumes)
                if (auto* Fog = Volume.Get()) Fog->SetFogEmissive(Ambient);
        }
    }

    void FState::Reset(AActor& Owner)
    {
        ReleaseViewTransport();
        AnalyticRoot.Reset();
        LensHalfExtents.Reset();
        ClearVolumes(Owner);
        RemoveVolumetricFog(Owner);
        Report = {};
        bHasRefreshed = false;
        bMarchCandidate = false;
        FallbackQuality = EQuality::Off;
    }
}
