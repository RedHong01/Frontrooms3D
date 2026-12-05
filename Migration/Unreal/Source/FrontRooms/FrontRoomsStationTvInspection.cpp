#include "FrontRoomsStationTvInspection.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
    float EnterPull(float Seconds, float Duration)
    {
        if (Duration <= 0.f) return 1.f;
        const float Progress = FMath::Clamp(Seconds / Duration, 0.f, 1.f);
        return .5f - .5f * FMath::Cos(PI * Progress);
    }

    float ReturnPullAt(float Seconds, float Duration)
    {
        if (Duration <= 0.f) return 0.f;
        const float Progress = FMath::Clamp(Seconds / Duration, 0.f, 1.f);
        const float Onset = FMath::Min(.5f, (1.f / 30.f) / Duration);
        const float Travel = (Progress < Onset ? Progress * Progress / (2.f * Onset) : Progress - .5f * Onset)
            / (1.f - .5f * Onset);
        return 1.f - FMath::Cos(.5f * PI * (1.f - Travel));
    }
}

FFrontRoomsStationTvWatch::~FFrontRoomsStationTvWatch()
{
    Reset();
}

bool FFrontRoomsStationTvWatch::Open(UCameraComponent& View, APlayerController& Controller,
    const FrontRoomsStationTvInspection::FView& Pose, float CameraMotion)
{
    if (IsFraming() || bMoveLocked || bLookLocked || !Controller.IsLocalController()) return false;
    Camera = &View;
    Player = &Controller;
    HomeCameraRelative = View.GetRelativeTransform();
    bHomePawnRotation = View.bUsePawnControlRotation;
    HomeFov = View.FieldOfView;
    Target = Pose;
    MotionScale = CameraMotion <= 0.f ? 0.f : CameraMotion < 1.f ? 1.5f : 1.f;
    Age = ReturnAge = 0.f;
    ReturnPull = 0.f;
    bReturning = false;
    Controller.SetIgnoreMoveInput(true);
    bMoveLocked = true;
    if (CameraMotion > 0.f)
    {
        Controller.SetIgnoreLookInput(true);
        bLookLocked = true;
    }
    View.bUsePawnControlRotation = false;
    const float Pull = EnterPull(Age, Target.EnterSeconds * MotionScale);
    Draw(Pull, Pull);
    return true;
}

void FFrontRoomsStationTvWatch::ReleaseInput()
{
    if (APlayerController* Controller = Player.Get())
    {
        if (bMoveLocked) Controller->SetIgnoreMoveInput(false);
        if (bLookLocked) Controller->SetIgnoreLookInput(false);
    }
    bMoveLocked = bLookLocked = false;
}

bool FFrontRoomsStationTvWatch::TryClose(bool bThreatOrTargetLost)
{
    if (!IsFraming()) return false;
    if (bReturning || (!bThreatOrTargetLost && !MayClose())) return true;
    bReturning = true;
    ReturnAge = 0.f;
    ReturnPull = EnterPull(Age, Target.EnterSeconds * MotionScale);
    ReleaseInput();
    if (MotionScale <= 0.f) Reset();
    return true;
}

void FFrontRoomsStationTvWatch::Tick(float Seconds)
{
    const UCameraComponent* View = Camera.Get();
    if (!View || !Player.IsValid())
    {
        Reset();
        return;
    }
    if (View->GetWorld() && View->GetWorld()->IsPaused()) return;
    const float Dt = FMath::Clamp(Seconds, 0.f, .25f);
    if (bReturning)
    {
        ReturnAge += Dt;
        if (ReturnAge >= .40f * MotionScale)
        {
            Reset();
            return;
        }
        Draw(ReturnPull * ReturnPullAt(ReturnAge, .40f * MotionScale),
            ReturnPull * ReturnPullAt(ReturnAge, Target.ReturnRotationSeconds * MotionScale));
        return;
    }
    Age += Dt;
    const float Pull = EnterPull(Age, Target.EnterSeconds * MotionScale);
    Draw(Pull, Pull);
}

void FFrontRoomsStationTvWatch::Draw(float PositionPull, float RotationPull)
{
    UCameraComponent* View = Camera.Get();
    const APlayerController* Controller = Player.Get();
    if (!View || !Controller) return;
    FTransform HomeWorld = HomeCameraRelative;
    if (const USceneComponent* Mount = View->GetAttachParent())
        HomeWorld *= Mount->GetSocketTransform(View->GetAttachSocketName());
    const FQuat HomeRotation = bHomePawnRotation ? Controller->GetControlRotation().Quaternion() : HomeWorld.GetRotation();
    View->SetWorldLocationAndRotation(FMath::Lerp(HomeWorld.GetLocation(), Target.Location, PositionPull),
        FQuat::Slerp(HomeRotation, Target.Rotation, RotationPull), false, nullptr, ETeleportType::TeleportPhysics);
    View->SetFieldOfView(FMath::Lerp(HomeFov, Target.HorizontalFov, PositionPull));
}

void FFrontRoomsStationTvWatch::Reset()
{
    ReleaseInput();
    if (UCameraComponent* View = Camera.Get())
    {
        View->SetRelativeTransform(HomeCameraRelative, false, nullptr, ETeleportType::TeleportPhysics);
        View->SetFieldOfView(HomeFov);
        View->bUsePawnControlRotation = bHomePawnRotation;
    }
    Camera.Reset();
    Player.Reset();
    bReturning = false;
}
