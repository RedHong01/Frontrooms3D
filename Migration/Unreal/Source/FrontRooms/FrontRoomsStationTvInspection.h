#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsStationTvInspection
{
    struct FFace
    {
        FVector Centre;
        FQuat Basis; // X is the outward normal, Y is screen right and Z is up.
        FVector2D SizeCm;
    };

    struct FView
    {
        FVector Location;
        FQuat Rotation;
        float HorizontalFov;
        float EnterSeconds;
        float ReturnRotationSeconds;
    };

    inline TOptional<double> AimDistance(const FFace& Face, FVector Eye, FVector Direction, bool bSticky)
    {
        const FVector FromFace = Face.Basis.UnrotateVector(Eye - Face.Centre);
        const double Approach = bSticky ? 65. : 60.;
        if (FromFace.GetSafeNormal().X < FMath::Cos(FMath::DegreesToRadians(Approach))) return {};

        const FVector Origin = FromFace + FVector(1., 0., 0.);
        const FVector Ray = Face.Basis.UnrotateVector(Direction.GetSafeNormal());
        if (Ray.IsNearlyZero()) return {};
        const FVector Half(4., FMath::Max(4., Face.SizeCm.X * .5 + 2.), FMath::Max(4., Face.SizeCm.Y * .5 + 2.));
        double Near = 0.;
        double Far = bSticky ? 170. : 160.;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            if (FMath::Abs(Ray[Axis]) < 1.e-8)
            {
                if (FMath::Abs(Origin[Axis]) > Half[Axis]) return {};
                continue;
            }
            double Enter = (-Half[Axis] - Origin[Axis]) / Ray[Axis];
            double Leave = (Half[Axis] - Origin[Axis]) / Ray[Axis];
            if (Enter > Leave) Swap(Enter, Leave);
            Near = FMath::Max(Near, Enter);
            Far = FMath::Min(Far, Leave);
            if (Near > Far) return {};
        }
        return Near;
    }

    inline TOptional<FView> Solve(const FFace& Face, const FTransform& Eye, double FloorZ, float BaseHorizontalFov,
        double Aspect, double FovAspect, double NearCm, TFunctionRef<bool(FVector, FVector, double)> BlockedPath,
        TFunctionRef<bool(FVector, double)> Overlaps)
    {
        if (Aspect <= 0. || FovAspect <= 0. || BaseHorizontalFov <= 15.f || NearCm <= 0. || Face.SizeCm.X <= 0. || Face.SizeCm.Y <= 0.)
            return {};

        const double BaseHalfV = FMath::Atan(FMath::Tan(FMath::DegreesToRadians(.5 * BaseHorizontalFov)) / FovAspect);
        const double HalfV = BaseHalfV - FMath::DegreesToRadians(7.5);
        if (HalfV <= 0.) return {};
        const double TanV = FMath::Tan(HalfV);
        const double TanH = TanV * Aspect;
        const double NearHalfHeight = NearCm * FMath::Tan(BaseHalfV);
        const double PathRadius = FVector(NearCm, NearHalfHeight * Aspect, NearHalfHeight).Size() + 1.;

        const FVector Normal = Face.Basis.GetForwardVector();
        const FVector Up = Face.Basis.GetUpVector();
        const FVector Right = Face.Basis.GetRightVector();
        const FVector EyeAt = Eye.GetLocation();
        const FVector TowardEye = EyeAt - Face.Centre;
        const double Pitch0 = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Normal.Z, -1., 1.)));
        const double MaxTilt = Face.Centre.Z > 190. ? 40. : 25.;
        const double Rise = Face.Centre.Z - (FloorZ + 162. + 10.);
        const double Down = FMath::Clamp(MaxTilt - Pitch0, 5., 85.);
        const double BaseDistance = Rise > 2. ?
            FMath::Clamp(Rise / FMath::Sin(FMath::DegreesToRadians(Down)) + 5., 18., 100.) : 0.;
        const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(
            FVector::CrossProduct(Normal.GetSafeNormal2D(), TowardEye.GetSafeNormal2D()).Z,
            FVector::DotProduct(Normal.GetSafeNormal2D(), TowardEye.GetSafeNormal2D())));
        const double MaxZ = EyeAt.Z + 10.;
        const double MinZ = EyeAt.Z - 55.;
        const FVector HalfWidth = Right * (Face.SizeCm.X * .58);
        const FVector HalfHeight = Up * (Face.SizeCm.Y * .58);

        for (const double ExtraYaw : {0., 20., -20.})
        {
            FVector Outward = Normal.RotateAngleAxis(FMath::Clamp(Yaw, -25., 25.) + ExtraYaw, FVector::UpVector);
            double Distance = 0.;
            for (int32 Pass = 0; Pass < 3; ++Pass)
            {
                const FQuat ViewBasis = FRotationMatrix::MakeFromXZ(-Outward, FVector::UpVector).ToQuat();
                double Fit = 2.;
                for (const double Depth : {0., -2.})
                for (const double Side : {-1., 1.})
                for (const double Vertical : {-1., 1.})
                {
                    const FVector Corner = ViewBasis.UnrotateVector(
                        Normal * Depth + HalfWidth * Side + HalfHeight * Vertical);
                    Fit = FMath::Max(Fit, FMath::Max(FMath::Abs(Corner.Y) / TanH, FMath::Abs(Corner.Z) / TanV) - Corner.X);
                }

                Distance = FMath::Max3(18., Fit, BaseDistance);
                const double PositionZ = Face.Centre.Z + Outward.Z * Distance;
                if (PositionZ >= MinZ - .01 && PositionZ <= MaxZ + .01) break;
                const double TargetZ = FMath::Clamp(PositionZ, MinZ, MaxZ);
                const double Pitch = FMath::RadiansToDegrees(FMath::Asin(
                    FMath::Clamp((TargetZ - Face.Centre.Z) / Distance, -1., 1.)));
                const double CurrentPitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Outward.Z, -1., 1.)));
                const double ClampedPitch = FMath::DegreesToRadians(FMath::Clamp(Pitch, CurrentPitch - MaxTilt, CurrentPitch + MaxTilt));
                const FVector Flat = Outward.GetSafeNormal2D();
                if (Flat.IsNearlyZero()) break;
                const FVector Tilted = Flat * FMath::Cos(ClampedPitch) + FVector::UpVector * FMath::Sin(ClampedPitch);
                if (FVector::DistSquared(Tilted, Outward) < 1.e-10) break;
                Outward = Tilted;
            }
            const FVector Location = Face.Centre + Outward * Distance;
            if (Distance > 100.01 || Location.Z < MinZ - .5 || Location.Z > MaxZ + .5 ||
                BlockedPath(EyeAt, Location, PathRadius) || Overlaps(Location, 15.)) continue;

            const FQuat Rotation = FRotationMatrix::MakeFromXZ(-Outward, FVector::UpVector).ToQuat();
            const float Angle = static_cast<float>(FMath::RadiansToDegrees(Eye.GetRotation().AngularDistance(Rotation)));
            return FView{
                Location,
                Rotation,
                static_cast<float>(FMath::RadiansToDegrees(2. * FMath::Atan(TanV * FovAspect))),
                FMath::Clamp(.30f + .0012f * static_cast<float>(FVector::Dist(EyeAt, Location)), .40f, .55f),
                FMath::Min(.40f, .15f * FMath::Max(1.f, Angle / 35.f))
            };
        }
        return {};
    }
}

class UCameraComponent;
class APlayerController;

/** Live Inspect shot. Its lifetime changes camera/input only; the room, FMOD and decoder keep ticking. */
class FFrontRoomsStationTvWatch final
{
public:
    FFrontRoomsStationTvWatch() = default;
    FFrontRoomsStationTvWatch(const FFrontRoomsStationTvWatch&) = delete;
    FFrontRoomsStationTvWatch& operator=(const FFrontRoomsStationTvWatch&) = delete;
    ~FFrontRoomsStationTvWatch();

    bool Open(UCameraComponent& View, APlayerController& Controller, const FrontRoomsStationTvInspection::FView& Pose,
        float CameraMotion = 1.f);
    bool TryClose(bool bThreatOrTargetLost = false);
    void Tick(float Seconds);
    void Reset();
    bool IsWatching() const { return Camera.IsValid() && !bReturning; }
    bool IsFraming() const { return Camera.IsValid(); }
    bool MayClose() const { return IsWatching() && Age >= .20f; }

private:
    TWeakObjectPtr<UCameraComponent> Camera;
    TWeakObjectPtr<APlayerController> Player;
    FTransform HomeCameraRelative;
    FrontRoomsStationTvInspection::FView Target;
    float HomeFov = 0.f;
    float Age = 0.f;
    float ReturnAge = 0.f;
    float ReturnPull = 0.f;
    float MotionScale = 1.f;
    bool bHomePawnRotation = false;
    bool bReturning = false;
    bool bMoveLocked = false;
    bool bLookLocked = false;

    void ReleaseInput();
    void Draw(float PositionPull, float RotationPull);
};
