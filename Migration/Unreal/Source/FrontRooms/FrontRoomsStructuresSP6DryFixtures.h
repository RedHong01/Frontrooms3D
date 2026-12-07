#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP6DryFixtures.hpp"

class ULocalLightComponent;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresSP6DryFixtures
{
    namespace Original = frontrooms::migration::sp6_dry_fixtures;
    namespace Policy = frontrooms::migration::structures_sp3::lighting;

    struct FFixture
    {
        Original::Fixture Source{};
        int32 ShadowOrdinal = 0;
        float PeakCandela = 0.f, Budget = 0.f;
        TWeakObjectPtr<ULocalLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Housing, Lens;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        // District-local Unity X/Y/Z correspond to UE +Y/+Z/+X. Keep the same owner and site as the shell.
        bool Build(AActor& Owner,USceneComponent& Root,bool bWithApproach,int32 FirstShadowOrdinal=40);
        void Tick(float DeltaSeconds,FVector Eye,bool bCurrent=true,bool bForceCapture=false);
        void Reset();
        bool HasDomeAChannels() const;
        void SetDomeAEnabled(bool bOn);

        TConstArrayView<FFixture> Fixtures() const { return MakeArrayView(Lamps); }
        const FString& GetError() const { return Error; }

    private:
        TArray<FFixture> Lamps;
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        Policy::Clock BudgetClock;
        bool bDomeAEnabled=true;
        bool bTicked = false;
        bool bLastCurrent = false;
        bool bLastCapture = false;
        FString Error;
    };

#if WITH_EDITOR
    bool GenerateGlobeGlass();
#endif
}
