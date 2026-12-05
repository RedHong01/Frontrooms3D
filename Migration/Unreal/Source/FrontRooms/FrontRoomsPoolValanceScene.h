#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsLampTiming.hpp"

class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace FrontRoomsPoolRoute { struct FPlan; }

namespace FrontRoomsPoolValanceScene
{
    struct FPlacement
    {
        int32 RoomIndex = INDEX_NONE;
        int32 Wall = 0;
        bool bAlongX = true;
        bool bHung = false;
        float Intended = 0.f;
        float Fitted = 0.f;
        float Length = 0.f;
        FIntPoint LampCell;
        frontrooms::migration::ModuleLamp Lamp = frontrooms::migration::ModuleLamp::Auto;
        FVector Center = FVector::ZeroVector;
        FVector Size = FVector::ZeroVector;
    };

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Source);

    struct FFixture
    {
        FPlacement Placement;
        TWeakObjectPtr<UStaticMeshComponent> Housing;
        TWeakObjectPtr<UStaticMeshComponent> Strip;
        TWeakObjectPtr<USpotLightComponent> Up;
        TWeakObjectPtr<USpotLightComponent> Bounce;
        frontrooms::migration::lamps::State UpDrive;
        frontrooms::migration::lamps::State BounceDrive;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(USceneComponent& RouteRoot, const FrontRoomsPoolRoute::FPlan& Source, int32 Tier = 1);
        void Tick(float DeltaSeconds, TOptional<FVector> Listener = {});
        void Reset();
        TConstArrayView<FFixture> GetFixtures() const { return MakeArrayView(Fixtures); }

    private:
        TArray<FFixture> Fixtures;
    };

#if WITH_EDITOR
    bool GenerateMaterials();
#endif
}
