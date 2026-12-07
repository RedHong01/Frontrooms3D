#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunGoalLight.hpp"

class AActor;
class USceneComponent;
class USpotLightComponent;

namespace FrontRoomsRunGoalLight
{
    class FSpot
    {
    public:
        ~FSpot() { Clear(); }
        void Mount(AActor& Owner, USceneComponent& MapRoot, const frontrooms::migration::run_goal_light::Emitter& Emitter);
        void Update(float Weight);
        void Clear();
        USpotLightComponent* GetLight() const;

    private:
        TWeakObjectPtr<USpotLightComponent> Light;
        float FullCandelas = 0.f;
    };
}
