#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStructuresSP1WallBoxes.h"
#include "../../../UnrealCore/FrontRoomsSP1Slide.hpp"

class AActor;
class UBoxComponent;
class UPrimitiveComponent;
class UDynamicMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USpotLightComponent;
class UWorld;

namespace FrontRoomsStructuresSP1
{
    namespace Source = frontrooms::migration::sp1_slide;

    // The standalone map rebases the district to zero. Keep the original origin for authored UV phase.
    const FVector SourceSite(-76800., -115050., 0.);
    inline constexpr TCHAR SignalFolder[] = TEXT("/Game/FrontRooms/UnityImported/Structures/SP1/");
    inline constexpr TCHAR SignalEmission[] = TEXT("SP1SignalEmission");
    inline constexpr const TCHAR* MapPackage = TEXT("/Game/FrontRooms/UnityMapped/Structures_SP1_Slide");

    FVector ToWorld(Source::Vec3 Local);
    Source::Vec3 ToLocal(const FVector& World);
    FRotator View(float Yaw, float DownPitch);

    struct FDrawCluster
    {
        TStaticArray<TWeakObjectPtr<UDynamicMeshComponent>, 3> Lods;
        FBox Bounds = FBox(ForceInit);
        int32 Active = INDEX_NONE;
    };

    class FScene
    {
    public:
        bool Build(UWorld& World, const Source::Path& Path);
        void Reset();
        void SetRelayBody(bool bRelay);
        void SetUpperAssetsToday(bool bToday);
        void UpdateWallLampLine(float Now, float DeltaSeconds, bool bHome, bool bShift, bool bGameModes,
            TOptional<float> GalleryMains);
        float ReadWallLampMains(float Now) const { return WallBoxes.ReadMains(Now); }
        bool UsesTodayWallAssets() const { return WallBoxes.IsToday(); }
        void SaveDryHid(UFrontRoomsStructuresDryHidSession& Session, const UWorld& World) const
        {
            WallBoxes.SaveDryHid(Session, World);
        }
        void RestoreDryHid(const UFrontRoomsStructuresDryHidSession& Session, const UWorld& World)
        {
            WallBoxes.RestoreDryHid(Session, World);
        }
#if WITH_DEV_AUTOMATION_TESTS
        const auto& ReadWallLampCircuit() const { return WallBoxes.ReadCircuit(); }
#endif
        void ToggleNight() { SetNight(!bNight); }
        void SetSignal(bool bRed);
        bool IsNight() const { return bNight; }
        void RefreshLod(const FVector& Eye, float TanHalfVerticalFov, float Bias = 1.f);

        bool IsBuilt() const { return Site.IsValid(); }
        bool ReadSignal(FLinearColor& Red, FLinearColor& Green) const;
        TConstArrayView<FDrawCluster> Shell() const { return ShellDraws; }
        TConstArrayView<TWeakObjectPtr<UBoxComponent>> LowPrisms() const { return LowBoxes; }

    private:
        struct FHallLight
        {
            TWeakObjectPtr<USpotLightComponent> Spot;
            float DayCandela = 0.f;
        };
        void SetNight(bool bEnabled);

        TWeakObjectPtr<AActor> Site;
        TArray<FHallLight> HallLights;
        TArray<TWeakObjectPtr<UPointLightComponent>> NightLights;
        bool bNight = false;
        TArray<FDrawCluster> ShellDraws;
        TArray<TWeakObjectPtr<UBoxComponent>> LowBoxes, RelayBlockers;
        TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> RedLenses, GreenLenses;
        TOptional<bool> LastRed;
        FrontRoomsStructuresSP1WallBoxes::FState WallBoxes;
        TArray<TWeakObjectPtr<UPrimitiveComponent>> NewUpper,TodayUpper;
    };
}
