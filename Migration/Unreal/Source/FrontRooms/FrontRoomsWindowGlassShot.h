#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsWindowGlassShot.hpp"

class UCharacterMovementComponent;
struct FMinimalViewInfo;

struct FFrontRoomsWindowGlassShot
{
    void Begin(FVector Body,FVector Eye,FRotator Facing,FVector Impact,FVector Inward,
        float Progress,float Motion,bool bMayStep);
    void Tick(float Seconds,bool bThreat,bool bDirectSight,bool bMoveRequested,
        FVector Body,FVector Eye,FRotator& Facing,UCharacterMovementComponent& Movement);
    void Release();
    void Climb();
    void Reset();
    bool CaptureLook(float Degrees);
    void Apply(FMinimalViewInfo& View) const;
    void Hold(float Progress) { Shot.Hold(Progress); }
    void Shatter() { Shot.Shatter(); }
    bool IsActive() const { return Shot.IsActive(); }
    bool IsPresenting() const { return Shot.IsPresenting(); }
    bool IsShattered() const { return Shot.IsShattered(); }
    bool MoveLocked() const { return Shot.MoveLocked(Motion); }
    float Weight() const { return Shot.Weight()*Motion; }

private:
    frontrooms::migration::glass_shot::Shot Shot;
    FVector Impact=FVector::ZeroVector;
    FVector Inward=FVector::ForwardVector;
    FVector StepFrom=FVector::ZeroVector;
    FVector StepTo=FVector::ZeroVector;
    float Motion=0.f;
    float StepAge=0.f;
    float LookDegrees=0.f;
    double FirstYawCone=0.;
    double FirstPitchCone=0.;
    bool bStepping=false;
};
