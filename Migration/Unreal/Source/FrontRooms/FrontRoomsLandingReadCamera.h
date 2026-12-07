#pragma once
#include "CoreMinimal.h"

namespace FrontRoomsLandingReadCamera
{
    // Kit_EvacPlacard.json inspect box/anchors and original Flat camera.
    constexpr double SettleGate = .25;
    constexpr double Cooldown = .30;
    constexpr double ReturnSeconds = .40;
    constexpr double ReturnOnset = 1. / 30.;
    constexpr double FovReferenceAspect = 16. / 9.;

    struct FView
    {
        FVector Position = FVector::ZeroVector;
        FQuat Rotation = FQuat::Identity;
        float Fov = 108.5f;
    };

    inline FView Blend(const FView& A, const FView& B, double Weight)
    {
        return {FMath::Lerp(A.Position, B.Position, Weight), FQuat::Slerp(A.Rotation, B.Rotation, Weight),
            FMath::Lerp(A.Fov, B.Fov, static_cast<float>(Weight))};
    }

    struct FLeg
    {
        FView From, To;
        double Age = 0.;
        double Duration = 0.;

        FView At(const FView& Start) const
        {
            const double T = Duration > 0. ? FMath::Clamp(Age / Duration, 0., 1.) : 1.;
            return Blend(Start, To, .5 - .5 * FMath::Cos(UE_PI * T));
        }

        bool Running() const { return Age < Duration; }
    };

    struct FShot
    {
        FLeg Leg, Previous;
        bool bCarry = false;

        explicit FShot(const FView& Eye) : Leg{Eye, Eye} {}
        FView At() const { return Leg.At(bCarry ? Previous.At(Previous.From) : Leg.From); }

        void Reframe(const FView& Goal, double Motion)
        {
            const FView Start = bCarry ? Previous.At(Previous.From) : Leg.From;
            const FView Here = Leg.At(Start);
            bCarry = Leg.Running() && Motion > 0.;
            if (bCarry) Previous = {Start, Leg.To, Leg.Age, Leg.Duration};
            const double Seconds = Motion <= 0. ? 0. : (Motion < 1. ? 1.5 : 1.) *
                FMath::Clamp(.30 + .0012 * FVector::Distance(Here.Position, Goal.Position), .40, .55);
            Leg = {Here, Goal, 0., Seconds};
        }

        void Tick(double Seconds)
        {
            Leg.Age += Seconds;
            Previous.Age += Seconds;
            if (!Leg.Running()) bCarry = false;
        }

    };

    inline double ScaleDuration(double Duration, double Motion)
    {
        return Motion <= 0. ? 0. : Duration * (Motion < 1. ? 1.5 : 1.);
    }

    inline double RotationReturnSeconds(const FView& Eye, const FView& FirstFrame)
    {
        const double Angle = FMath::RadiansToDegrees(Eye.Rotation.AngularDistance(FirstFrame.Rotation));
        return FMath::Min(ReturnSeconds, .15 * FMath::Max(1., Angle / 35.));
    }

    // FrontRoomsCameraRig.SineOutOnset: quadratic speed onset at the beginning of the return.
    inline double ReturnWeight(double Elapsed, double Duration)
    {
        if (Duration <= 0. || Elapsed >= Duration) return 0.;
        const double Fraction = FMath::Clamp(Elapsed / Duration, 0., 1.);
        const double Onset = FMath::Min(.5, ReturnOnset / Duration);
        const double Warped = (Fraction < Onset ? Fraction * Fraction / (2. * Onset) : Fraction - Onset * .5) /
            (1. - Onset * .5);
        return 1. - FMath::Sin(UE_HALF_PI * Warped);
    }

    struct FReturn
    {
        FView From;
        double Elapsed = 0.;
        double PositionSeconds;
        double RotationSeconds;

        FReturn(const FView& Current, double AuthoredRotationSeconds, double Motion)
            : From(Current), PositionSeconds(ScaleDuration(ReturnSeconds, Motion)),
              RotationSeconds(ScaleDuration(AuthoredRotationSeconds, Motion)) {}

        bool Active() const { return Elapsed < PositionSeconds; }

        FView At(const FView& LiveEye) const
        {
            const double PositionWeight = ReturnWeight(Elapsed, PositionSeconds);
            const double RotationWeight = ReturnWeight(Elapsed, RotationSeconds);
            const auto Vertical = [](double Horizontal)
            {
                return FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Horizontal * .5)) / FovReferenceAspect);
            };
            const double VerticalFov = FMath::Lerp(Vertical(LiveEye.Fov), Vertical(From.Fov), PositionWeight);
            return {FMath::Lerp(LiveEye.Position, From.Position, PositionWeight),
                FQuat::Slerp(LiveEye.Rotation, From.Rotation, RotationWeight),
                static_cast<float>(FMath::RadiansToDegrees(2. * FMath::Atan(FMath::Tan(VerticalFov) * FovReferenceAspect)))};
        }
    };

    inline TOptional<FView> Solve(const FTransform& Mount, const FView& Eye, double Aspect, bool bFull,
        TFunctionRef<bool(FVector, FVector, double)> Blocks, TFunctionRef<bool(FVector, double)> Overlaps,
        FVector2D FreeMin = FVector2D::ZeroVector, FVector2D FreeMax = FVector2D(1., 1.), bool bHandheld = false)
    {
        // Unity local +Z is outward. In the imported kit that is UE local +X.
        const FVector Centre = Mount.TransformPosition(FVector(.455, 0., 0.));
        const FVector Normal = Mount.GetRotation().GetForwardVector();
        const FVector Right = Mount.GetRotation().GetRightVector();
        const FVector Up = Mount.GetRotation().GetUpVector();
        if (Aspect <= 0.) return {};
        const double Widen = bHandheld ? FMath::Max(1., FovReferenceAspect / Aspect) : 1.;
        const double MaxTangent = FMath::Tan(FMath::DegreesToRadians(50.));
        const auto Slope = [Widen, MaxTangent](double HalfDegrees)
        {
            return FMath::Min(MaxTangent, Widen * FMath::Tan(FMath::DegreesToRadians(HalfDegrees)));
        };
        const double TanV = Slope(30.5); // 76 degrees minus the Flat 15 degree delta.
        const double TanH = TanV * Aspect;
        const float Horizontal = static_cast<float>(FMath::RadiansToDegrees(2. * FMath::Atan(TanV * FovReferenceAspect)));
        const double NearHalf = 6. * Slope(38.);
        const double Radius = FVector(6., NearHalf * Aspect, NearHalf).Size() + 1.;

        for (int32 Composition = bFull ? 1 : 0; Composition < 2; ++Composition)
        {
            const bool bOffset = Composition == 0;
            const FVector2D ScreenMin = bFull ? FVector2D::ZeroVector :
                FVector2D(FMath::Max(FreeMin.X, bOffset ? .01 : 0.), FreeMin.Y);
            const FVector2D ScreenMax = bFull ? FVector2D(1., 1.) :
                FVector2D(FMath::Min(FreeMax.X, bOffset ? .64 : 1.), FreeMax.Y);
            if (ScreenMax.X <= ScreenMin.X || ScreenMax.Y <= ScreenMin.Y) continue;
            const FVector2D Mid = (ScreenMin + ScreenMax) * .5;
            const FVector2D Size = bFull ? FVector2D(41.6, 26.3) * (1. + 2. * .0263) :
                FVector2D(46.68, 31.38) * (bOffset ? 1. : 1.16);
            const double Front = bFull ? 0. : .895;
            const double Back = bFull ? 0. : -.455;
            const double MinZ = Eye.Position.Z - 55.;
            const double MaxZ = Eye.Position.Z + (bFull ? 85. : 10.);
            for (double Yaw : {0., 20., -20.})
            {
                FVector Out = Normal.RotateAngleAxis(Yaw, FVector::UpVector);
                const auto PoseFor = [&](double Distance)
                {
                    const FQuat Rotation = FRotationMatrix::MakeFromXZ(-Out, FVector::UpVector).ToQuat();
                    return FView{Centre + Out * Distance - Rotation.RotateVector(FVector(0.,
                        (Mid.X - .5) * 2. * Distance * TanH, (Mid.Y - .5) * 2. * Distance * TanV)), Rotation, Horizontal};
                };
                const auto Fits = [&](double Distance)
                {
                    const FView View = PoseFor(Distance);
                    for (double Depth : {Front, Back})
                    for (double X : {-1., 1.})
                    for (double Y : {-1., 1.})
                    {
                        const FVector P = View.Rotation.UnrotateVector(Centre + Normal * Depth +
                            Right * (X * Size.X * .5) + Up * (Y * Size.Y * .5) - View.Position);
                        if (P.X <= .001) return false;
                        const double U = .5 + .5 * P.Y / (P.X * TanH);
                        const double V = .5 + .5 * P.Z / (P.X * TanV);
                        if (U < ScreenMin.X - 1.e-5 || U > ScreenMax.X + 1.e-5 ||
                            V < ScreenMin.Y - 1.e-5 || V > ScreenMax.Y + 1.e-5) return false;
                    }
                    return true;
                };
                double Distance = 0.;
                for (int32 Pass = 0; Pass < 3; ++Pass)
                {
                    if (!Fits(800.)) { Distance = 800.; break; }
                    double Lo = 2., Hi = 800.;
                    for (int32 Step = 0; Step < 40; ++Step)
                    {
                        const double Middle = (Lo + Hi) * .5;
                        if (Fits(Middle)) Hi = Middle;
                        else Lo = Middle;
                    }
                    Distance = FMath::Max(Hi, bOffset ? 36. : (bFull ? 10. : 18.));
                    const double Z = PoseFor(Distance).Position.Z;
                    if (Z >= MinZ - .01 && Z <= MaxZ + .01) break;
                    const double ShiftZ = Z - (Centre.Z + Out.Z * Distance);
                    const double Pitch = FMath::Asin(FMath::Clamp(Out.Z, -1., 1.));
                    const double Tilt = FMath::Asin(FMath::Clamp(
                        (FMath::Clamp(Z, MinZ, MaxZ) - ShiftZ - Centre.Z) / Distance, -1., 1.));
                    const double Limit = FMath::DegreesToRadians(25.);
                    const double Wanted = FMath::Clamp(Tilt, Pitch - Limit, Pitch + Limit);
                    const FVector Tilted = Out.GetSafeNormal2D() * FMath::Cos(Wanted) +
                        FVector::UpVector * FMath::Sin(Wanted);
                    if (FVector::DistSquared(Tilted, Out) < 1.e-10) break;
                    Out = Tilted;
                }
                if (bOffset && Distance > 44.01) break;
                if (Distance > 100.01) continue;
                const FView Result = PoseFor(Distance);
                if (Result.Position.Z < MinZ - .5 || Result.Position.Z > MaxZ + .5 ||
                    Blocks(Eye.Position, Result.Position, Radius) || Overlaps(Result.Position, 15.)) continue;
                return Result;
            }
        }
        return {};
    }
}
