#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPoolWallBox.hpp"

class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace FrontRoomsPoolWallBoxScene
{
    namespace Source = frontrooms::migration::pool_wall_box;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::ModuleLamp;

    struct FDrive final
    {
        float Mains = 1.f;
        float Held = 1.f;
        float LightFade = 1.f;
        TOptional<ModuleLamp> ModeOverride;
    };

    struct FSpot final
    {
        TWeakObjectPtr<USpotLightComponent> Light;
        Source::HidState Hid{};
        Source::HidOutput Output{};
        ModuleLamp Mode = ModuleLamp::Steady;
    };

    struct FFixture final
    {
        Source::Placement Placement{};
        TWeakObjectPtr<UStaticMeshComponent> Housing;
        TWeakObjectPtr<UStaticMeshComponent> Lens;
        TWeakObjectPtr<UStaticMeshComponent> Glow;
        TWeakObjectPtr<UMaterialInstanceDynamic> LensDrive;
        TWeakObjectPtr<UMaterialInstanceDynamic> GlowDrive;
        FSpot Up;
        FSpot Bounce;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        /** RoomRoot is the plan's southwest corner at its Y=0 datum. Native +X/+Y/+Z correspond to Unity +Z/+X/+Y. */
        bool Build(USceneComponent& RoomRoot, const Source::Room& Room, std::span<const Source::StandIn> StandIns,
            int32 Seed, int32 Tier, TFunctionRef<ModuleLamp(GridCoord)> ReadCellLamp, bool bPhone = false);
        void Tick(float Seconds, TFunctionRef<FDrive(GridCoord)> ReadDrive, TOptional<FVector> Listener = {});
        void Reset();
        TConstArrayView<FFixture> GetFixtures() const { return MakeArrayView(Fixtures); }

    private:
        TArray<FFixture> Fixtures;
    };
}

