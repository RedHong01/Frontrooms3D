#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPoolWallBox.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP6PoolFixtures.hpp"

class UFrontRoomsStructuresDryHidSession;
class UWorld;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresSP6PoolFixtures
{
    namespace Source = frontrooms::migration::sp6_pool_fixtures;
    namespace Hid = frontrooms::migration::pool_wall_box;
    namespace Policy = frontrooms::migration::structures_sp3::lighting;

    struct FDrive
    {
        bool bCurrent=true;
        bool bForceCapture=false;
        bool bGameModes=true;
        float PoolMains=1.f;
    };

    struct FFixture
    {
        int32 SourceOrdinal=INDEX_NONE, ShadowOrdinal=INDEX_NONE, Leader=INDEX_NONE;
        bool bWallBox=false, bView=false, bNoShadow=false;
        Source::FittedWall Wall;
        Source::FittedFill Fill;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Housing,Lens,Glow;
        TWeakObjectPtr<UMaterialInstanceDynamic> LensDrive,GlowDrive;
        frontrooms::migration::ModuleLamp Mode=frontrooms::migration::ModuleLamp::Steady;
        Hid::HidState Arc{};
        Hid::HidOutput Output{};
        float Peak=0.f, Budget=0.f;
        FLinearColor Tint=FLinearColor::White;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        // Run after the dry shell has registered district-owned dry collision.
        bool Build(AActor& Owner,USceneComponent& Root,bool bWithApproach,int32 FirstShadowOrdinal=40,bool bWithCasbah=false);
        void Tick(float DeltaSeconds,FVector Eye,const FDrive& Drive={});
        void Reset();
        void RestartWallArcs();
        void SaveWallArcs(UFrontRoomsStructuresDryHidSession& Session,const UWorld& World) const;
        void RestoreWallArcs(UFrontRoomsStructuresDryHidSession& Session,const UWorld& World);
        bool HasDomeAChannels() const;
        void SetDomeAEnabled(bool bOn);

        TConstArrayView<FFixture> Fixtures() const { return MakeArrayView(Lamps); }
        const FString& GetError() const { return Error; }

    private:
        TArray<FFixture> Lamps;
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        Policy::Clock Clock;
        bool bDomeAEnabled=true;
        bool bTicked=false,bLastCurrent=false,bLastForce=false;
        FString Error;
    };
}
