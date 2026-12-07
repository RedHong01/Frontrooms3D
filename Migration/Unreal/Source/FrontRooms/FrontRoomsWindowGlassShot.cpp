#include "FrontRoomsWindowGlassShot.h"

#include "Camera/CameraTypes.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace Glass=frontrooms::migration::glass_shot;

void FFrontRoomsWindowGlassShot::Begin(FVector Body,FVector Eye,FRotator Facing,FVector InImpact,FVector InInward,
    float Progress,float InMotion,bool bMayStep)
{
    Impact=InImpact;
    Inward=InInward.GetSafeNormal2D();
    Motion=FMath::Clamp(InMotion,0.f,1.f);
    Shot.Begin(Progress);
    const FRotator Toward=(Impact-Eye).Rotation();
    FirstYawCone=FMath::Max<double>(Glass::LookCone,FMath::Abs(FMath::FindDeltaAngleDegrees(Toward.Yaw,Facing.Yaw)));
    FirstPitchCone=FMath::Max<double>(Glass::LookCone,FMath::Abs(Facing.Pitch-Toward.Pitch));
    LookDegrees=0.f;
    bStepping=false;
    if (Motion<=0.f || !bMayStep || Inward.IsNearlyZero()) return;

    const FVector Across=FVector::CrossProduct(FVector::UpVector,Inward);
    const FVector To=Impact-Body;
    const auto Travel=Glass::Stand(static_cast<float>(FVector::DotProduct(To,Inward)),
        static_cast<float>(FVector::DotProduct(To,Across)));
    StepFrom=Body;
    StepTo=Body+Inward*Travel.forward+Across*Travel.across;
    StepAge=0.f;
    bStepping=FVector::DistSquared2D(StepFrom,StepTo)>=1.;
}

void FFrontRoomsWindowGlassShot::Tick(float Seconds,bool bThreat,bool bDirectSight,bool bMoveRequested,
    FVector Body,FVector Eye,FRotator& Facing,UCharacterMovementComponent& Movement)
{
    Shot.Tick(Seconds,bThreat,bMoveRequested,LookDegrees);
    LookDegrees=0.f;
    if (bStepping)
    {
        StepAge+=Seconds;
        if (!Shot.IsActive() || Shot.IsShattered() || bDirectSight || StepAge>Glass::MaxStepTime)
            bStepping=false;
        else
        {
            const FVector At=FMath::Lerp(StepFrom,StepTo,Glass::Smooth(StepAge/Glass::StepTime));
            FVector Delta=At-Body;
            Delta.Z=0.;
            FHitResult Hit;
            Movement.MoveUpdatedComponent(Delta.GetClampedToMaxSize(Glass::StepSpeedCm*Seconds),
                Movement.UpdatedComponent->GetComponentQuat(),true,&Hit);
            const FVector Reached=Movement.UpdatedComponent->GetComponentLocation();
            if (StepAge>=Glass::StepTime && FVector::DistSquared2D(Reached,StepTo)<.01) bStepping=false;
            Eye+=Reached-Body;
        }
    }
    if (!Shot.IsActive() || Shot.IsShattered() || Motion<=0.f) return;
    const FRotator Toward=(Impact-Eye).Rotation();
    const double Weight=Glass::Smooth(Shot.Age()/Glass::PoseIn);
    const double YawCone=FMath::Lerp(FirstYawCone,static_cast<double>(Glass::LookCone),Weight);
    const double PitchCone=FMath::Lerp(FirstPitchCone,static_cast<double>(Glass::LookCone),Weight);
    Facing.Yaw=Toward.Yaw+FMath::Clamp(FMath::FindDeltaAngleDegrees(Toward.Yaw,Facing.Yaw),-YawCone,YawCone);
    Facing.Pitch=FMath::Clamp(Facing.Pitch,Toward.Pitch-PitchCone,Toward.Pitch+PitchCone);
}

void FFrontRoomsWindowGlassShot::Release()
{
    if (Shot.IsActive() && !Shot.IsShattered()) bStepping=false;
    Shot.Release();
}

void FFrontRoomsWindowGlassShot::Climb()
{
    bStepping=false;
    Shot.Climb();
}

void FFrontRoomsWindowGlassShot::Reset()
{
    *this={};
}

bool FFrontRoomsWindowGlassShot::CaptureLook(float Degrees)
{
    if (Shot.LookLocked(Motion)) return true;
    if (Shot.IsShattered()) LookDegrees+=FMath::Abs(Degrees);
    return false;
}

void FFrontRoomsWindowGlassShot::Apply(FMinimalViewInfo& View) const
{
    const float Visible=Weight();
    if (Visible<=0.f) return;
    const auto Pose=Shot.Sample();
    const FRotator Toward=(Impact-View.Location).Rotation();
    const double Focus=Glass::LookAtWeight(Shot.Clock())*(1.f-Shot.Demote());
    const double Yaw=FMath::Clamp(FMath::FindDeltaAngleDegrees(View.Rotation.Yaw,Toward.Yaw),-6.,6.)*Focus-Pose.yaw;
    const double Pitch=FMath::Clamp(Toward.Pitch-View.Rotation.Pitch,-8.,8.)*Focus-Pose.pitch;
    View.Location+=(Inward*(Pose.forward*100.)-FVector::UpVector*(Pose.drop*100.))*Visible;
    View.Rotation=FQuat::Slerp(View.Rotation.Quaternion(),
        FRotator(View.Rotation.Pitch+Pitch,View.Rotation.Yaw+Yaw,Pose.roll).Quaternion(),Visible).Rotator();

    const double Aspect=FMath::Max(.01,static_cast<double>(View.AspectRatio));
    const double BaseVertical=2.*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(View.FOV*.5))/Aspect);
    const double Accounted=BaseVertical+FMath::DegreesToRadians(Shot.Fov()*Visible);
    View.FOV=FMath::RadiansToDegrees(2.*FMath::Atan(FMath::Tan(Accounted*.5)*Aspect));
}
