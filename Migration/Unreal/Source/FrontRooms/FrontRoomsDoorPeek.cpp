#include "FrontRoomsDoorPeek.h"

#include "Camera/CameraTypes.h"
#include "FrontRoomsStreamedDoor.h"

namespace FrontRoomsDoorPeek
{
namespace
{
    // Original inspect block of the imported Veneer_DA and SteelLouvre_DA. Coordinates
    // use the asset's UE hinge-local convention: X along the leaf, Y through the pane.
    constexpr double Reach=100., Angle=35., ReachHold=10., AngleHold=5.;
    constexpr double Yaw=35., Pitch=30., LeanCm=5., LeanFrom=.7;
    constexpr double StandOff=10., ClipDistance=25., NearPlane=2.;
    constexpr double MinEye=135., MaxEye=175., GlassMin=114.3, GlassMax=190.5, HalfShot=7.8;
    constexpr double CancelAfter=.2, ReturnPos=.4, ReturnRot=.15;
    const FVector OBBHalf(11.8,3.3,37.2);

    double Lean(double Unit)
    {
        return FMath::Sign(Unit)*FMath::Clamp((FMath::Abs(Unit)-LeanFrom)/(1.-LeanFrom),0.,1.);
    }

    float SineInOut(float T)
    {
        return .5f-.5f*FMath::Cos(UE_PI*FMath::Clamp(T,0.f,1.f));
    }

    float SineReturnPull(float Age,float Duration)
    {
        const float T=FMath::Clamp(Age/Duration,0.f,1.f);
        const float K=FMath::Min((1.f/30.f)/Duration,.5f);
        const float U=(T<K ? T*T/(2.f*K) : T-K*.5f)/(1.f-K*.5f);
        return 1.f-FMath::Cos(UE_HALF_PI*(1.f-U));
    }

    void Damp(double& Value,double Target,double& Velocity,float Seconds)
    {
        if (Seconds<=0.f) return;
        const double X=(2./.06)*Seconds;
        const double Exp=1./(1.+X+.48*X*X+.235*X*X*X);
        const double Delta=Value-Target;
        const double Temp=(Velocity+(2./.06)*Delta)*Seconds;
        Velocity=(Velocity-(2./.06)*Temp)*Exp;
        const double Next=Target+(Delta+Temp)*Exp;
        if ((Target>Value)==(Next>Target) || FMath::Abs(Next-Target)<.001)
        {
            Value=Target;
            Velocity=0.;
        }
        else Value=Next;
    }
}

FVector FFrame::Centre() const
{
    return Leaf.TransformPositionNoScale(FVector(40.,0.,152.4));
}

FVector FFrame::Normal() const
{
    return Leaf.GetUnitAxis(EAxis::Y).GetSafeNormal2D();
}

bool FFrame::Hit(FVector Eye,FVector Forward,double MaxDistance,bool bSticky,double& Distance) const
{
    const FVector Local=Leaf.InverseTransformPositionNoScale(Eye)-FVector(40.,0.,152.4);
    const FVector Dir=Leaf.InverseTransformVectorNoScale(Forward);
    const double ReachLimit=Reach+(bSticky ? ReachHold : 0.);
    double Start=0., End=ReachLimit;
    for (int32 Axis=0;Axis<3;++Axis)
    {
        if (FMath::Abs(Dir[Axis])<1.e-8)
        {
            if (FMath::Abs(Local[Axis])>OBBHalf[Axis]) return false;
            continue;
        }
        const double Lo=(-OBBHalf[Axis]-Local[Axis])/Dir[Axis];
        const double Hi=(OBBHalf[Axis]-Local[Axis])/Dir[Axis];
        Start=FMath::Max(Start,FMath::Min(Lo,Hi));
        End=FMath::Min(End,FMath::Max(Lo,Hi));
        if (End<Start) return false;
    }
    if (Start>MaxDistance) return false;
    if (FMath::Abs(FVector::DotProduct(Normal(),(Eye-Centre()).GetSafeNormal()))<
        FMath::Cos(FMath::DegreesToRadians(Angle+(bSticky ? AngleHold : 0.)))) return false;
    Distance=Start;
    return true;
}

FTransform FFrame::Solve(FVector Eye,FVector2D Look) const
{
    const FVector Face=Centre();
    const FVector Out=Normal()*(FVector::DotProduct(Eye-Face,Normal())>=0. ? 1. : -1.);
    const FQuat Facing=(-Out).Rotation().Quaternion();
    const double Floor=Leaf.GetLocation().Z;
    const double GlassLo=GlassMin+HalfShot, GlassHi=GlassMax-HalfShot;
    const double Lo=Floor+FMath::Min(FMath::Max(MinEye,GlassLo),GlassHi);
    const double Hi=Floor+FMath::Max(FMath::Min(MaxEye,GlassHi),Lo-Floor);
    FVector At=Face+Out*StandOff+Facing.GetRightVector()*Lean(Look.X/Yaw)*LeanCm;
    At.Z=FMath::Clamp(FMath::Clamp(Eye.Z,Lo,Hi)+Lean(Look.Y/Pitch)*LeanCm,Lo,Hi);
    return FTransform(Facing*FRotator(Look.Y,Look.X,0.).Quaternion(),At);
}

void FShot::Begin(AFrontRoomsStreamedDoor& Target,const FFrame& Frame,FVector Eye,FRotator Facing,float MotionTimeScale)
{
    Door=&Target;
    Glass=Frame;
    EyeAtOpen=Eye;
    Goal=Glass.Solve(Eye,FVector2D::ZeroVector);
    const double Metres=FVector::Dist(Eye,Goal.GetLocation())*.01;
    TimeScale=MotionTimeScale<=0.f ? 0.f : MotionTimeScale<1.f ? 1.5f : 1.f;
    BlendIn=static_cast<float>(FMath::Clamp(.30+.12*Metres,.40,.55))*TimeScale;
    RotBack=static_cast<float>(FMath::Min(ReturnPos,ReturnRot*FMath::Max(1.,FMath::RadiansToDegrees(
        Facing.Quaternion().AngularDistance(Goal.GetRotation()))/35.)))*TimeScale;
    SecondsOpen=ReturnAge=Cooldown=0.f;
    LookNow=LookTarget=LookVelocity=FVector2D::ZeroVector;
    bLive=true;
    bReturning=false;
}

void FShot::Tick(float Seconds,bool bTargetAvailable)
{
    Cooldown=FMath::Max(0.f,Cooldown-Seconds);
    if (!bLive) return;
    if (bReturning)
    {
        ReturnAge+=Seconds;
        if (ReturnAge>=ReturnPos*TimeScale)
        {
            const float Hold=Cooldown;
            Reset();
            Cooldown=Hold;
        }
        return;
    }
    if (!bTargetAvailable || !Door.IsValid())
    {
        Close(true);
        return;
    }
    SecondsOpen+=Seconds;
    Damp(LookNow.X,LookTarget.X,LookVelocity.X,Seconds);
    Damp(LookNow.Y,LookTarget.Y,LookVelocity.Y,Seconds);
    Goal=Glass.Solve(EyeAtOpen,LookNow);
}

bool FShot::Close(bool bForce)
{
    if (!bLive || bReturning) return false;
    if (!bForce && SecondsOpen<CancelAfter) return true;
    ReturnPull=Weight();
    bReturning=true;
    ReturnAge=0.f;
    Cooldown=.3f;
    if (TimeScale<=0.f) bLive=false;
    return true;
}

bool FShot::Look(FVector2D Degrees)
{
    if (!IsOpen()) return false;
    LookTarget.X=FMath::Clamp(LookTarget.X+Degrees.X,-Yaw,Yaw);
    LookTarget.Y=FMath::Clamp(LookTarget.Y+Degrees.Y,-Pitch,Pitch);
    return true;
}

float FShot::Weight() const
{
    if (!bLive) return 0.f;
    if (!bReturning) return BlendIn<=0.f ? 1.f : SineInOut(SecondsOpen/BlendIn);
    return TimeScale<=0.f ? 0.f : ReturnPull*SineReturnPull(ReturnAge,ReturnPos*TimeScale);
}

void FShot::Apply(FMinimalViewInfo& View) const
{
    if (!bLive) return;
    const float PosWeight=Weight();
    const float RotWeight=!bReturning ? PosWeight : (RotBack>0.f ? ReturnPull*SineReturnPull(ReturnAge,RotBack) : 0.f);
    View.Location=FMath::Lerp(View.Location,Goal.GetLocation(),PosWeight);
    View.Rotation=FQuat::Slerp(View.Rotation.Quaternion(),Goal.GetRotation(),RotWeight).Rotator();
    if (FMath::Abs(FVector::DotProduct(View.Location-Glass.Centre(),Glass.Normal()))<ClipDistance)
        View.PerspectiveNearClipPlane=NearPlane;
}

TOptional<FVector> FShot::Eye(FVector BaseEye) const
{
    if (!bLive) return {};
    return FMath::Lerp(BaseEye,Goal.GetLocation(),Weight());
}

void FShot::Reset()
{
    *this={};
}
}
