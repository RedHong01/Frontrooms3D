#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsSP1WallLamps.hpp"

class AActor;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class USceneComponent;
class USpotLightComponent;
class UWorld;
class UFrontRoomsStructuresDryHidSession;

namespace FrontRoomsStructuresSP1WallBoxes
{
    namespace Source = frontrooms::migration::sp1_wall_lamps;
    inline constexpr int32 FixtureCount = static_cast<int32>(Source::Lamps.size());
    inline const FName NewBody(TEXT("SP1NewWallBoxHousing"));
    inline const FName NewLens(TEXT("SP1NewWallBoxLens"));
    inline const FName TodayBody(TEXT("SP1TodayWallBoxHousing"));
    inline const FName TodayLens(TEXT("SP1TodayWallBoxLens"));
    inline const FName SpotFamily(TEXT("SP1WallBoxSpot"));

    class FState
    {
    public:
        bool Mount(AActor& Owner, USceneComponent& Root, TArray<TWeakObjectPtr<UPrimitiveComponent>>& Today,
            TArray<TWeakObjectPtr<UPrimitiveComponent>>& New);
        void BindSpot(int32 Fixture, USpotLightComponent& Spot);
        bool IsToday() const { return Circuit.IsToday(); }
        void SelectAssets(bool bToday);
        void SetHallScale(float Scale);
        bool Home(float Now, bool bShift) { return Circuit.Home(Now, bShift); }
        float ReadMains(float Now) const { return IsToday() ? 1.f : Circuit.Mains(Now); }
        void Tick(float Now, float DeltaSeconds, bool bGameModes, TOptional<float> GalleryMains);
        void SaveDryHid(UFrontRoomsStructuresDryHidSession& Session, const UWorld& World) const;
        void RestoreDryHid(const UFrontRoomsStructuresDryHidSession& Session, const UWorld& World);

#if WITH_DEV_AUTOMATION_TESTS
        const Source::State& ReadCircuit() const { return Circuit; }
#endif

    private:
        struct FLamp
        {
            TWeakObjectPtr<USpotLightComponent> Spot;
            TWeakObjectPtr<UMaterialInstanceDynamic> Lens, Glow;
            FColor TodayColor = FColor::Black;
            float TodayIntensity = 0.f;
            bool bTodayVisible = true;
            Source::Hid::HidOutput Published{};
        };

        void Publish(int32 Fixture, bool bForce);

        TStaticArray<FLamp, FixtureCount> Lamps;
        Source::State Circuit;
        float HallScale = 1.f;
    };
}
