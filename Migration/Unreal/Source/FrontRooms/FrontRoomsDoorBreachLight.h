#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class USpotLightComponent;

namespace FrontRoomsDoorBreachLight
{
    constexpr float InnerHalfAngleDegrees = 20.f;
    constexpr float OuterHalfAngleDegrees = 37.5f;
    constexpr float RangeCm = 500.f;
    constexpr float FlareRiseSeconds = .05f;
    constexpr float FadeStartsSeconds = .30f;
    constexpr float FadeSeconds = 1.f;

    /** Uses the last closed damage stage. Set SecondsSinceLiveBreak only for a live throw. */
    float Evaluate(int32 LastClosedStage, float FarLampLevel, TOptional<float> SecondsSinceLiveBreak = {});
    bool IsActive(float PeakShare);
    float FullBreachCandela();

    /** Local to the fixed frame, in the same imported basis as the native door art. */
    FTransform LocalTransform(float BurstSign);
    USpotLightComponent* Create(AActor& Owner, USceneComponent& Frame, float BurstSign);
    void Apply(USpotLightComponent& Light, float PeakShare);
}