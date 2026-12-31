#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsRollingChairs.h"

#include "../../../UnrealCore/FrontRoomsDoorBody.hpp"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"

namespace
{
namespace Body = frontrooms::migration::door_body;
using frontrooms::migration::PlayerGait;

constexpr float LatchDegrees = .5f;
constexpr double ContactGap = .10001;
constexpr double ShutHoldSeconds = 1.5;
constexpr double HoldReleaseSeconds = .10;

Body::PlanPoint BodyPoint(FVector2D Centimetres)
{
    return {static_cast<float>(Centimetres.X * .01), static_cast<float>(Centimetres.Y * .01)};
}

FVector BodyStep(const FFrontRoomsBodyDoorInput& Input)
{
    const FVector Move = Input.PredictedFeet - Input.Feet;
    return FVector(Move.X, Move.Y, 0.);
}
}

TOptional<FFrontRoomsBodyDoorContact> AFrontRoomsStreamedDoor::ProbeBodyContact(
    const FFrontRoomsBodyDoorInput& Input) const
{
    const FVector Move = BodyStep(Input);
    if (bWalkableStairFarDoor || bBroken || Input.Gait == PlayerGait::Still || Input.Feet.ContainsNaN() ||
        Move.ContainsNaN() || !FMath::IsFinite(Input.ClockSeconds) || !FMath::IsFinite(Input.RawTilt) ||
        !FMath::IsFinite(Input.DeltaSeconds) || Input.DeltaSeconds <= 0.f || Input.RawTilt < .2f ||
        Move.SizeSquared() < FMath::Square(100. * Input.DeltaSeconds)) return {};

    if (bOpeningLocked)
    {
        if (Angle > LatchDegrees || Motion != EFrontRoomsDoorMotion::Rest) return {};
        const auto Distance = BodyShutLeafContact(Input.Feet, Move, Input.DeltaSeconds, false, Input.RawTilt);
        if (!Distance) return {};
        return FFrontRoomsBodyDoorContact{Distance.GetValue(), EFrontRoomsBodyDoorAction::Locked};
    }

    const bool bSlow = Input.Gait == PlayerGait::Slow;
    const bool bFollowing = IsFollowingBody();
    if (!bSlow && !bFollowing && !bBodyRest)
    {
        const TOptional<float> Distance = BodyOpenContact(Input.Feet, Move, Input.DeltaSeconds, Input.bBarge, Input.RawTilt);
        if (!Distance.IsSet()) return {};
        return FFrontRoomsBodyDoorContact{Distance.GetValue(), EFrontRoomsBodyDoorAction::OrdinaryOpen};
    }
    if (!bFollowing && !IsRestingOnStop()) return {};

    const bool bOpenAtRest = IsPassable() && IsRestingOnStop();
    const bool bShuttable = Input.bAllowShut && (!bFollowing || bBodyFollowShut);
    const auto Contact = Body::FindSqueezeContact(Angle, BodyPoint(DoorPlan(Input.Feet)),
        BodyPoint(DoorPlan(Input.Feet + Move)), bFollowing, bBodyFollowShut, bOpenAtRest, bShuttable);
    if (!Contact) return {};
    EFrontRoomsBodyDoorAction Action = EFrontRoomsBodyDoorAction::SqueezeOpen;
    if (Contact->closing) Action = EFrontRoomsBodyDoorAction::SqueezeShut;
    else if (!bSlow || Contact->through) Action = EFrontRoomsBodyDoorAction::OrdinaryOpen;
    return FFrontRoomsBodyDoorContact{Contact->distance * 100.f, Action};
}

void AFrontRoomsStreamedDoor::RefreshLockedBodyApproach(const FFrontRoomsBodyDoorInput& Input, bool bNearActor)
{
    if (!bOpeningLocked || !LockedBodyApproach.HasBumped()) return;
    bool bNearLeaf = false;
    if (bNearActor)
    {
        const auto Point = BodyPoint(DoorPlan(Input.Feet));
        const float Radians = FMath::DegreesToRadians(Angle);
        const Body::PlanPoint Leaf{FMath::Cos(Radians), FMath::Sin(Radians)};
        const float Along = FMath::Clamp(Point.x * Leaf.x + Point.y * Leaf.y, 0.f, Body::Leaf);
        bNearLeaf = FMath::Square(Point.x - Leaf.x * Along) + FMath::Square(Point.y - Leaf.y * Along) <= .25f;
    }
    LockedBodyApproach.Refresh(Input.ClockSeconds, bNearLeaf);
}

float AFrontRoomsStreamedDoor::ApplyBodyContact(
    const FFrontRoomsBodyDoorInput& Input, const FFrontRoomsBodyDoorContact& Contact, bool bMayRattle)
{
    const TOptional<FFrontRoomsBodyDoorContact> Current = ProbeBodyContact(Input);
    if (!Current.IsSet() || Current->Action != Contact.Action) return 1.f;
    if (Contact.Action == EFrontRoomsBodyDoorAction::Locked)
    {
        if (LockedBodyApproach.Bump(Input.ClockSeconds, bMayRattle && Input.Gait != PlayerGait::Slow))
            ReportLockedAttempt(Input.Feet, true);
        return 0.f;
    }

    const FVector Move = BodyStep(Input);
    const double SincePress = Input.ClockSeconds - LastOpenPress;
    const bool bLatched = Angle <= LatchDegrees;
    UpdateBodyShutHold(Input);
    if (bLatched && Input.ClockSeconds - BodyShutPressed <= HoldReleaseSeconds) return 1.f;

    const bool bFollowing = IsFollowingBody();
    const bool bClosing = Contact.Action == EFrontRoomsBodyDoorAction::SqueezeShut;
    const bool bSlow = Input.Gait == PlayerGait::Slow;
    const bool bSameAct = bFollowing || (bBodyRest && bBodyFollowShut == bClosing && SincePress <= .5);
    if (!bSlow || Contact.Action == EFrontRoomsBodyDoorAction::OrdinaryOpen)
    {
        if (bClosing)
        {
            if (!bSameAct) BodyShutStarted = BodyShutPressed = Input.ClockSeconds;
            BeginShut(Input.bBarge, true, !bSameAct);
        }
        else if (bFollowing || bBodyRest || bSlow)
        {
            BeginOpen(Input.Feet, Input.bBarge, true, bSameAct, false, true);
            if (bSameAct) bPendingOpenCue = bPendingUnlatchCue = false;
        }
        else PressBodyOpen(Input.Feet, Move, Input.ViewForward, Input.DeltaSeconds, Input.bBarge, Input.RawTilt, Input.ClockSeconds);
        return 1.f;
    }

    if (SincePress > ContactGap)
    {
        OpenLeanSeconds = 0.f;
        bLeanHandleCue = false;
    }
    LastOpenPress = Input.ClockSeconds;
    const float PreviousAngle = Angle;
    if (bLatched && !Input.bBarge)
    {
        const double Rad = FMath::DegreesToRadians(Angle);
        const FVector2D Normal(-FMath::Sin(Rad), FMath::Cos(Rad));
        const FVector Face = GetActorTransform().TransformVectorNoScale(FVector(Normal.X, SwingDirection * Normal.Y, 0.));
        const FVector Toward = FVector2D::DotProduct(DoorPlan(Input.Feet), Normal) >= 0. ? -Face : Face;
        const float Lean = FVector::DotProduct(Input.ViewForward.GetSafeNormal(), Toward) < .5 ? .40f : .30f;
        OpenLeanSeconds += Input.DeltaSeconds;
        if (!bLeanHandleCue && OpenLeanSeconds >= Lean - .10f)
        {
            if (DoorPlan(Input.Feet).Y > 0.) SwingDirection = -SwingDirection;
            bLeanHandleCue = true;
            EmitDoorCue(EFrontRoomsDoorCue::Handle, DoorHandleWorld(Input.Feet));
        }
        if (OpenLeanSeconds + 1.e-5f < Lean) return 0.f;
    }
    if (bLatched)
    {
        if (DoorPlan(Input.Feet).Y > 0.) SwingDirection = -SwingDirection;
        Angle = Body::FirstFollowAngle;
    }
    if (!bFollowing)
    {
        bBodyRest = true;
        bBodyFollowShut = bClosing;
        bMoved = bSwingLocked = bPlayerDoorAction = true;
        bRelayAjar = bTargetOpen = bFastSwing = false;
        bPendingOpenCue = bPendingUnlatchCue = false;
        Motion = EFrontRoomsDoorMotion::BodyFollow;
        if (!bSameAct)
        {
            if (bClosing)
            {
                BodyShutStarted = BodyShutPressed = Input.ClockSeconds;
                EmitDoorCue(EFrontRoomsDoorCue::ShutStarted, DoorCenterWorld());
            }
            else
            {
                BodyShutStarted = BodyShutPressed = -TNumericLimits<double>::Max();
                if (!bLeanHandleCue) EmitDoorCue(EFrontRoomsDoorCue::Handle, DoorHandleWorld(Input.Feet));
                EmitDoorCue(EFrontRoomsDoorCue::OpenStarted, DoorCenterWorld());
            }
        }
        OpenLeanSeconds = 0.f;
        bLeanHandleCue = false;
        SetActorTickEnabled(true);
    }

    std::optional<Body::PlanPoint> Relay;
    if (Input.RelayFeet.IsSet() && !Input.RelayFeet.GetValue().ContainsNaN())
        Relay = BodyPoint(DoorPlan(Input.RelayFeet.GetValue()));
    auto Leaf = Body::AdvanceSqueeze(bClosing, Angle, BodyPoint(DoorPlan(Input.Feet + Body::MoveScale * Move)),
        Body::MaxStepDegrees, Relay);
    bool bRestsOnChair = false;
    const float Clear = UFrontRoomsRollingChairs::LimitLeaf(*this, Angle, Leaf.angle, bClosing, Input.DeltaSeconds, bRestsOnChair);
    Leaf.latched &= FMath::IsNearlyEqual(Clear, static_cast<float>(Leaf.angle), .001f);
    Leaf.angle = Clear;
    Angle = Leaf.angle;
    if (Angle != PreviousAngle) PoseLeaf();
    SampleDoorMotion(EFrontRoomsDoorMotion::BodyFollow, PreviousAngle, Input.DeltaSeconds);
    if (Leaf.latched)
    {
        bBodyRest = false;
        ReleaseBodyContact();
        EmitDoorCue(EFrontRoomsDoorCue::Latched, DoorCenterWorld(), (PreviousAngle - Angle) / Input.DeltaSeconds);
    }
    return Body::RelayHoldsSqueeze(bClosing, Leaf, BodyPoint(DoorPlan(Input.Feet + Move)), Relay) ? 0.f : Body::MoveScale;
}

void AFrontRoomsStreamedDoor::ReleaseBodyContact(bool bResetEpisode)
{
    if (IsFollowingBody())
    {
        // The leaf stays exactly where the last body frame left it.
        Motion = EFrontRoomsDoorMotion::Rest;
        bSwingLocked = false;
        SetActorTickEnabled(DoorAudio.IsMoving() || HasRelayVisualMotion());
    }
    if (!bResetEpisode) return;
    OpenLeanSeconds = 0.f;
    bLeanHandleCue = false;
    LastOpenPress = BodyShutStarted = BodyShutPressed = -TNumericLimits<double>::Max();
}

void AFrontRoomsStreamedDoor::UpdateBodyShutHold(const FFrontRoomsBodyDoorInput& Input)
{
    const double Elapsed = Input.ClockSeconds - BodyShutStarted;
    if (Elapsed < 0. || Elapsed > ShutHoldSeconds)
    {
        BodyShutPressed = -TNumericLimits<double>::Max();
        return;
    }
    const FVector Move = BodyStep(Input);
    const FVector Toward = DoorCenterWorld() - Input.Feet;
    if (Input.DeltaSeconds > 0.f && Input.RawTilt >= .2f &&
        Move.SizeSquared() >= FMath::Square(100. * Input.DeltaSeconds) &&
        Toward.SizeSquared2D() < FMath::Square(150.) &&
        FVector::DotProduct(Move.GetSafeNormal2D(), Toward.GetSafeNormal2D()) > .5)
        BodyShutPressed = Input.ClockSeconds;
    if (Input.ClockSeconds - BodyShutPressed > HoldReleaseSeconds)
        BodyShutStarted = BodyShutPressed = -TNumericLimits<double>::Max();
}
