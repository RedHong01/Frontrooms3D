#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRelayRuntime.h"
#include "GameFramework/Actor.h"
#include "FrontRoomsRelayActor.generated.h"

class UCapsuleComponent;
struct FFrontRoomsRelayBodyInput;
struct FFrontRoomsRelayLensInput;
class UFrontRoomsRelayBodyComponent;

UCLASS(NotBlueprintable)
class AFrontRoomsRelayActor : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsRelayActor();
    bool PrepareBody(float CeilingCm);
    void StageAt(FVector Feet, FVector Facing, float CeilingCm);
    void ShowStepIn(float CeilingCm, bool bReducedFlashing);
    FFrontRoomsRelayRigFrame RigFrame() const;
    void SetState(EFrontRoomsRelayRigState Next) { State = Next; }
    EFrontRoomsRelayRigState GetState() const { return State; }
    void ApplyPose(const FFrontRoomsRelayBodyInput& Pose, const FFrontRoomsRelayLensInput& Lens);
    const UFrontRoomsRelayBodyComponent& GetBody() const { return *Body; }

    static constexpr float ProbeRadiusCm = 30.f;
    static constexpr float ProbeBottomCm = 40.f;
    static constexpr float ProbeTopCm = 195.f;
    static constexpr float ProbeCenterCm = (ProbeTopCm + ProbeBottomCm) * .5f;
    static constexpr float ProbeHalfCm = (ProbeTopCm - ProbeBottomCm) * .5f;

private:
    UPROPERTY()
    TObjectPtr<UCapsuleComponent> BodyCollision;

    UPROPERTY()
    TObjectPtr<UFrontRoomsRelayBodyComponent> Body;

    EFrontRoomsRelayRigState State = EFrontRoomsRelayRigState::Arrive;
};
