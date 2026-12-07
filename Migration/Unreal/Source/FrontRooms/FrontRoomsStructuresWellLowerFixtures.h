#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellLamps.hpp"
#include "../../../UnrealCore/FrontRoomsPoolWallBox.hpp"

class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UWorld;
class UFrontRoomsStructuresDryHidSession;

namespace FrontRoomsStructuresWellLowerFixtures
{
    namespace Well = frontrooms::migration::structures_well;
    namespace Policy = frontrooms::migration::structures_sp3::lighting;
    namespace Hid = frontrooms::migration::pool_wall_box;

    struct FDrive
    {
        bool bCurrent = true;
        bool bForceCapture = false;
        bool bReduceFlashing = false;
        bool bGameModes = true;
        float PoolMains = 1.f;
    };

    enum class EFit : uint8 { WallBox, Follow, Flush, Bare, Strip, Core };

    struct FFixture
    {
        Well::LampMount Source{};
        EFit Fit = EFit::Bare;
        int32 Leader = INDEX_NONE;
        int32 ShadowOrdinal = 0;
        FVector LocalMount = FVector::ZeroVector;
        bool bWallFaceFound = false;
        bool bFlatLid = false;
        double ThrowCm = 0.;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Housing, Lens, Glow, RedTube;
        TWeakObjectPtr<UMaterialInstanceDynamic> LensDrive, GlowDrive, RedDrive;
        Policy::Fixture PolicyState;
        Hid::HidState Arc{};
        Hid::HidOutput ArcSample{};
        frontrooms::migration::ModuleLamp ArcMode = frontrooms::migration::ModuleLamp::Steady;
        float Peak = 0.f;
        FLinearColor Tint = FLinearColor::White;
        FLinearColor AuthoredLens = FLinearColor::Black;
    };

    class FState final
    {
    public:
        ~FState();
        FState() = default;
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        // Build after all dry district shell collision is registered. The root uses Unity Z/X/Y in UE X/Y/Z.
        bool Build(AActor& Owner, USceneComponent& DistrictRoot, int32 FirstShadowOrdinal = 40);
        void Tick(float DeltaSeconds, FVector Eye, const FDrive& Drive = {});
        void RestartPoolArcs();
        void SaveDryHid(UFrontRoomsStructuresDryHidSession& Session, const UWorld& World) const;
        void RestoreDryHid(const UFrontRoomsStructuresDryHidSession& Session, const UWorld& World);
        void Reset();

        TConstArrayView<FFixture> GetFixtures() const { return MakeArrayView(Fixtures); }
        const FString& GetError() const { return Error; }

    private:
        TArray<FFixture> Fixtures;
        TArray<TWeakObjectPtr<USceneComponent>> Components;
        Policy::Clock BudgetClock;
        bool bHasTicked = false;
        bool bLastCurrent = false;
        bool bLastForce = false;
        FString Error;
    };
}
