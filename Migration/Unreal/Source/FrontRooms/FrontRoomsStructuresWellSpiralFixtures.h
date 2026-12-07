#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellSpiralFixtures.hpp"

class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresWellSpiralFixtures
{
    namespace Original = frontrooms::migration::structures_well::b4_l;
    namespace Policy = frontrooms::migration::structures_sp3::lighting;

    struct FFixture
    {
        Original::Lamp Source{};
        int32 ShadowOrdinal = 0;
        float PeakCandela = 0.f;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Housing, Lens;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(AActor& Owner, USceneComponent& Root, int32 FirstShadowOrdinal=40);
        void Tick(float DeltaSeconds, FVector Eye, bool bCurrent=true, bool bForceCapture=false);
        void Reset();

        TConstArrayView<FFixture> Fixtures() const { return MakeArrayView(Lamps); }
        TConstArrayView<TWeakObjectPtr<UStaticMeshComponent>> Grid() const { return MakeArrayView(Strips); }
        UStaticMeshComponent* Diffuser() const { return Panel.Get(); }
        const FString& GetError() const { return Error; }

    private:
        TArray<FFixture> Lamps;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Strips;
        TArray<TWeakObjectPtr<USceneComponent>> Components;
        TWeakObjectPtr<UStaticMeshComponent> Panel;
        Policy::Clock BudgetClock;
        bool bTicked = false;
        bool bLastCurrent = false;
        bool bLastCapture = false;
        FString Error;
    };
}
