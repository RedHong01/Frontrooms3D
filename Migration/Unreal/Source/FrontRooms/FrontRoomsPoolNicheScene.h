#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsLampTiming.hpp"

class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace FrontRoomsPoolRoute { struct FPlan; }

namespace FrontRoomsPoolNicheScene
{
    struct FPlacement
    {
        FIntPoint Cell = FIntPoint::ZeroValue;
        int32 Room = INDEX_NONE;
        int32 Salt = 0;
        bool bStep = false;
        FVector Ring = FVector::ZeroVector;
        FVector Inward = FVector::ZeroVector;
        FVector Source = FVector::ZeroVector;
        FVector Aim = FVector::ZeroVector;
        float WaterHeight = 0.f;
        float Power = 0.f;
        float Range = 0.f;
        FLinearColor Tint = FLinearColor::Black;
        FLinearColor Thrown = FLinearColor::Black; // Linear source radiance after the round trip through water.
    };

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Pool);

    struct FFixture
    {
        FPlacement Placement;
        TWeakObjectPtr<UStaticMeshComponent> Housing;
        TWeakObjectPtr<UStaticMeshComponent> Lens;
        TWeakObjectPtr<UMaterialInstanceDynamic> LensDrive;
        TWeakObjectPtr<USpotLightComponent> Light;
        frontrooms::migration::lamps::State Lamp{};
        FLinearColor ThrownRadiance = FLinearColor::Black;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(USceneComponent& PoolPlanRoot, const FrontRoomsPoolRoute::FPlan& Pool, int32 Tier);
        void Tick(float DeltaSeconds, TOptional<FVector> Listener = {});
        void Reset();
        TConstArrayView<FFixture> GetFixtures() const { return MakeArrayView(Fixtures); }

    private:
        TArray<FFixture> Fixtures;
    };
}
