#pragma once

#include "CoreMinimal.h"

class AFrontRoomsStreamedDoor;
struct FMinimalViewInfo;

namespace FrontRoomsDoorPeek
{
    struct FFrame
    {
        FTransform Leaf;

        FVector Centre() const;
        FVector Normal() const;
        bool Hit(FVector Eye,FVector Forward,double MaxDistance,bool bSticky,double& Distance) const;
        FTransform Solve(FVector Eye,FVector2D Look) const;
    };

    struct FShot
    {
        bool IsOpen() const { return Door.IsValid() && !bReturning; }
        bool IsPresenting() const { return bLive; }
        bool CanStart() const { return !bLive && Cooldown<=0.f; }
        const AFrontRoomsStreamedDoor* Target() const { return Door.Get(); }
        float Weight() const;
        void Begin(AFrontRoomsStreamedDoor& Target,const FFrame& Frame,FVector Eye,FRotator Facing,float MotionTimeScale);
        void Tick(float Seconds,bool bTargetAvailable);
        bool Close(bool bForce=false);
        bool Look(FVector2D Degrees);
        void Apply(FMinimalViewInfo& View) const;
        TOptional<FVector> Eye(FVector BaseEye) const;
        void Reset();

    private:
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        FFrame Glass;
        FVector EyeAtOpen=FVector::ZeroVector;
        FTransform Goal;
        FVector2D LookNow=FVector2D::ZeroVector;
        FVector2D LookTarget=FVector2D::ZeroVector;
        FVector2D LookVelocity=FVector2D::ZeroVector;
        float SecondsOpen=0.f;
        float ReturnAge=0.f;
        float ReturnPull=0.f;
        float BlendIn=.4f;
        float RotBack=.15f;
        float TimeScale=1.f;
        float Cooldown=0.f;
        bool bLive=false;
        bool bReturning=false;
    };
}
