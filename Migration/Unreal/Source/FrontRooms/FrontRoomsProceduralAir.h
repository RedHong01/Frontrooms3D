#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UExponentialHeightFogComponent;
class ULocalFogVolumeComponent;
namespace FrontRoomsWallRows { class FState; }
namespace FrontRoomsAirAnalytic { class FView; struct FTitleFrame; }

namespace FrontRoomsProceduralAir
{
    enum class EQuality : uint8 { Off, Low, High };

    struct FCell
    {
        FIntPoint Cell = FIntPoint::ZeroValue;
        float CeilingCm = 0.f;
    };

    struct FReport
    {
        EQuality Requested = EQuality::Off;
        EQuality Effective = EQuality::Off;
        int32 MapCells = 0;
        int32 LocalVolumes = 0;
        int32 ShadowedFixtures = 0;
        float ScatteringPerMetre = 0.f;
        bool bOwnVolumetricFog = false;
        bool bAnalyticTransport = false;
        int32 AnalyticLamps = 0;
        bool bMarchTransport = false;
        int32 MarchLamps = 0;
        int32 MarchLampsBeyondPrimary = 0;
        int32 WorldMotes = 0;
    };

    EQuality GetQuality();
    void SetQuality(EQuality Quality, bool bSave = true);

    /** Holds fog only inside authored map cells. The actor owns all created components. */
    class FState final
    {
    public:
        bool NeedsRefresh() const;
        bool Contains(FIntPoint Cell) const { return Active.Contains(Cell); }
        EQuality Refresh(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld, TConstArrayView<FCell> Cells);
        void Reset(AActor& Owner);
        void ApplyRoomTone(const FrontRoomsWallRows::FState& WallRows);
        void RecordLens(FIntPoint Cell, FVector2D HalfExtentCm) { LensHalfExtents.Add(Cell, HalfExtentCm); }
        void SetTitleAirFrame(TSharedPtr<const FrontRoomsAirAnalytic::FTitleFrame> Frame) { TitleAir = MoveTemp(Frame); }
        void SetShadowedFixtures(int32 Count) { Report.ShadowedFixtures = Count; }
        const FReport& GetReport() const { return Report; }

    private:
        struct FActiveCell
        {
            float CeilingCm = 0.f;
            TOptional<FLinearColor> LastTone;
            TArray<TWeakObjectPtr<ULocalFogVolumeComponent>, TInlineAllocator<2>> Volumes;
        };

        void ClearVolumes(AActor& Owner);
        bool EnableVolumetricFog(AActor& Owner, USceneComponent& Root);
        void RemoveVolumetricFog(AActor& Owner);
        void UseViewTransport(bool bLow, bool bMarch);
        void ReleaseViewTransport();

        TMap<FIntPoint, FActiveCell> Active;
        TMap<FIntPoint, FVector2D> LensHalfExtents;
        TSharedPtr<FrontRoomsAirAnalytic::FView> ViewTransport;
        TSharedPtr<const FrontRoomsAirAnalytic::FTitleFrame> TitleAir;
        TWeakObjectPtr<USceneComponent> AnalyticRoot;
        FVector AnalyticFocus = FVector::ZeroVector;
        TWeakObjectPtr<UExponentialHeightFogComponent> VolumetricFog;
        FReport Report;
        EQuality FallbackQuality = EQuality::Off;
        bool bMarchCandidate = false;
        bool bHasRefreshed = false;
        bool bLocalAvailable = false;
        bool bVolumetricAvailable = false;
    };
}
