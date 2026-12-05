#include "FrontRoomsRelayBody.h"

namespace
{
    constexpr float HeadLimit = 70.f;
    constexpr float HeadTopSpeed = 260.f;
    constexpr float WalkTrackSeconds = .12f;
    constexpr float HoldTrackSeconds = .07f;
    constexpr float SquareInSeconds = .2f;
    constexpr float SquareOutSeconds = .22f;
    constexpr float AlmostShare = .35f;
    constexpr float BeatLength = 1.7f;

    float MoveTowards(float Current, float Target, float Step)
    {
        return FMath::Abs(Target - Current) <= Step ? Target : Current + FMath::Sign(Target - Current) * Step;
    }

    float Ease(float T) { return T * T * (3.f - 2.f * T); }

    float Smooth(float A, float B, float Value) { return Ease(FMath::Clamp((Value - A) / (B - A), 0.f, 1.f)); }

    float Hash01(uint32 Value)
    {
        Value = Value * 747796405u + 2891336453u;
        Value = ((Value >> ((Value >> 28) + 4)) ^ Value) * 277803737u;
        Value = (Value >> 22) ^ Value;
        return static_cast<float>(Value & 0xFFFFFFu) / 16777216.f;
    }

    // Unity Mathf.SmoothDamp, including the maximum speed and overshoot guard.
    float TrackAngle(float Current, float Target, float& Velocity, float SmoothSeconds, float Dt)
    {
        const float Omega = 2.f / SmoothSeconds;
        const float X = Omega * Dt;
        const float Decay = 1.f / (1.f + X + .48f * X * X + .235f * X * X * X);
        const float MaxChange = HeadTopSpeed * SmoothSeconds;
        const float Change = FMath::Clamp(Current - Target, -MaxChange, MaxChange);
        const float Temp = (Velocity + Omega * Change) * Dt;
        Velocity = (Velocity - Omega * Temp) * Decay;
        const float Result = Current - Change + (Change + Temp) * Decay;
        if ((Target - Current > 0.f) == (Result > Target))
        {
            Velocity = 0.f;
            return Target;
        }
        return Result;
    }
}

void UFrontRoomsRelayBodyComponent::ResetHead()
{
    HeadYaw = HeadYawTarget = HeadVelocity = LatchSeconds = SnapStart = SquareWeight = BeatSeconds = CatchWeight = 0.f;
    SnapBlend = 1.f;
    CameraClearanceCm = 0.f;
    LatchCount = 0;
}

void UFrontRoomsRelayBodyComponent::RotateSubtree(const TArray<int32>& Subtree, const FQuat& Rotation)
{
    for (const int32 Bone : Subtree) Deltas[Bone] = Rotation * Deltas[Bone];
}

void UFrontRoomsRelayBodyComponent::ApplyHead(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold,
    float DeltaSeconds, float DoorWeight)
{
    const bool bHeld = Hold != EFrontRoomsRelayBodyHold::None;
    const bool bLocked = Hold == EFrontRoomsRelayBodyHold::LockOn;
    const bool bListening = Input.State == EFrontRoomsRelayRigState::Listen || Input.State == EFrontRoomsRelayRigState::Search;
    const bool bWalking = Input.bMoving && !Input.bRunning;
    const float SquareGoal = bLocked ? 1.f : bHeld ? AlmostShare : 0.f;
    const float SquareTime = SquareGoal > SquareWeight ? SquareInSeconds : SquareOutSeconds;
    SquareWeight = MoveTowards(SquareWeight, SquareGoal, DeltaSeconds / SquareTime);
    if (bLocked) BeatSeconds += DeltaSeconds;
    else if (SquareWeight <= 0.f) BeatSeconds = 0.f;
    const float Share = Ease(SquareWeight) * (1.f - DoorWeight) * (1.f - CatchWeight);
    const float Beat = Smooth(SquareInSeconds, BeatLength, BeatSeconds);

    const FVector Left = BindReport.ModelLeft;
    const FVector Forward = BindReport.ModelForward;
    const FVector Up = BindReport.ModelUp;
    const FTransform Model = GetComponentTransform();
    if (Share > 0.f)
    {
        RotateSubtree(SpineSubtree, FQuat(Left, FMath::DegreesToRadians(Share * (4.f + 1.5f * Beat))));
        RotateSubtree(ArmSubtree[0], FQuat(Forward, FMath::DegreesToRadians(-8.f * Share)));
        RotateSubtree(ArmSubtree[1], FQuat(Forward, FMath::DegreesToRadians(8.f * Share)));
    }

    const auto Heading = [&](FVector World)
    {
        const FVector Aim = Model.InverseTransformPosition(World);
        return FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Aim.Dot(Left), Aim.Dot(Forward)))),
            -HeadLimit, HeadLimit);
    };

    const bool bTrack = Input.LookWorld && (bHeld || bWalking);
    if (bTrack)
    {
        LatchSeconds = 0.f;
        SnapBlend = 1.f;
        const float Goal = Heading(*Input.LookWorld) * (1.f - DoorWeight);
        if (DeltaSeconds > 0.f)
            HeadYaw = TrackAngle(HeadYaw, Goal, HeadVelocity, bHeld ? HoldTrackSeconds : WalkTrackSeconds, DeltaSeconds);
        HeadYaw = FMath::Clamp(HeadYaw, -HeadLimit, HeadLimit);
        HeadYawTarget = HeadYaw;
    }
    else if (bListening)
    {
        LatchSeconds -= DeltaSeconds;
        if (LatchSeconds <= 0.f)
        {
            ++LatchCount;
            LatchSeconds = .4f + .5f * Hash01(LatchCount);
            const float HeadingGoal = Input.LookWorld ? Heading(*Input.LookWorld) : (Hash01(LatchCount * 7u + 3u) - .5f) * 50.f;
            const float SnapGoal = FMath::RoundHalfToEven(HeadingGoal / 15.f) * 15.f;
            if (!FMath::IsNearlyEqual(SnapGoal, HeadYawTarget))
            {
                SnapStart = HeadYaw;
                HeadYawTarget = SnapGoal;
                SnapBlend = 0.f;
                Lens.SearchSnap(Input.bReducedFlashing);
            }
        }
        if (SnapBlend < 1.f)
        {
            SnapBlend = FMath::Min(1.f, SnapBlend + DeltaSeconds / .08f);
            HeadYaw = FMath::Lerp(SnapStart, HeadYawTarget, SnapBlend);
        }
    }
    else
    {
        LatchSeconds = 0.f;
        const float Aim = Input.bRunning && Input.ViewerWorld ? Heading(*Input.ViewerWorld) : 0.f;
        HeadYaw = MoveTowards(HeadYaw, Aim, DeltaSeconds * (Input.bRunning ? 240.f : 120.f));
        HeadYawTarget = HeadYaw;
    }
    if (!bTrack) HeadVelocity = 0.f;

    if (Share > 0.f && Input.LookWorld)
    {
        const auto Pitch = [&](FVector V)
        {
            const double Height = V.Dot(Up);
            return FMath::RadiansToDegrees(FMath::Atan2(Height, FMath::Sqrt(FMath::Max(0., V.SizeSquared() - Height * Height))));
        };
        const FLocator& Locator = Locators[LensLocator];
        const FVector From = Deltas[Locator.Bone].RotateVector(Locator.Direction);
        const FVector To = Model.InverseTransformPosition(*Input.LookWorld) - LocatorPosition(Locator);
        const double Lift = Share * (.8 + .2 * Beat) * FMath::Clamp(Pitch(To) - Pitch(From), 0., 24.);
        RotateSubtree(Neck2Subtree, FQuat(Left, FMath::DegreesToRadians(Lift * .3)));
        RotateSubtree(Neck3Subtree, FQuat(Left, FMath::DegreesToRadians(Lift * .3)));
        RotateSubtree(HeadSubtree, FQuat(Left, FMath::DegreesToRadians(Lift * .4)));
    }

    if (FMath::Abs(HeadYaw) > .01f)
    {
        RotateSubtree(Neck3Subtree, FQuat(Up, FMath::DegreesToRadians(HeadYaw * .35f)));
        RotateSubtree(HeadSubtree, FQuat(Up, FMath::DegreesToRadians(HeadYaw * .65f)));
    }
}

void UFrontRoomsRelayBodyComponent::ApplyCatch(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold)
{
    CameraClearanceCm = CatchWeight = 0.f;
    if (!Input.ViewerWorld || (!Input.bRunning && Input.State != EFrontRoomsRelayRigState::Listen)) return;
    const FVector Viewer = GetComponentTransform().InverseTransformPosition(*Input.ViewerWorld);
    const FVector Head = Positions[HeadSubtree[0]];
    CatchWeight = 1.f - Smooth(100.f, 150.f, static_cast<float>((Viewer - Head).Length()));
    if (CatchWeight <= 0.f) return;

    const FLocator& Locator = Locators[LensLocator];
    FVector LensPosition = LocatorPosition(Locator);
    const FVector ToViewer = Viewer - LensPosition;
    const auto RotateAtJoint = [&](const TArray<int32>& Subtree, const FQuat& Turn)
    {
        if (Subtree.IsEmpty()) return;
        RotateSubtree(Subtree, Turn);
        const FVector Joint = Positions[Subtree[0]];
        for (const int32 Bone : Subtree) Positions[Bone] = Joint + Turn.RotateVector(Positions[Bone] - Joint);
    };
    if (ToViewer.SizeSquared() > 1. && (Input.bRunning || Hold != EFrontRoomsRelayBodyHold::None))
    {
        const FVector LensDirection = Deltas[Locator.Bone].RotateVector(Locator.Direction);
        const FQuat Aim = FQuat::FindBetweenVectors(LensDirection, ToViewer);
        FVector Axis;
        double Angle;
        Aim.ToAxisAndAngle(Axis, Angle);
        const double Signed = FMath::UnwindRadians(Angle);
        const double TurnAngle = FMath::Clamp(Signed, -UE_PI / 6., UE_PI / 6.) * CatchWeight;
        if (FMath::Abs(TurnAngle) > FMath::DegreesToRadians(.01) && Axis.SizeSquared() > .5)
        {
            RotateAtJoint(HeadSubtree, FQuat(Axis, TurnAngle));
            LensPosition = LocatorPosition(Locator);
        }
    }

    const FVector Back = -BindReport.ModelForward;
    const FVector Top = LocatorPosition(Locators[HoodTop]);
    const FVector LowerRim = LocatorPosition(Locators[HoodLow]);
    for (int32 Iteration = 0; Iteration < 3; ++Iteration)
    {
        const FVector Shift = Back * CameraClearanceCm;
        const double ApertureGap = (Viewer - LensPosition - Shift).Length() - 30.;
        const double RimGap = FMath::Min((Viewer - Top - Shift).Length(), (Viewer - LowerRim - Shift).Length()) - 15.;
        const double Gap = FMath::Min(ApertureGap, RimGap);
        if (Gap >= 0.) break;
        CameraClearanceCm += static_cast<float>(-Gap + 2.);
    }
    CameraClearanceCm = FMath::Min(CameraClearanceCm, 70.f);
    if (CameraClearanceCm > 0.f)
    {
        const FVector Shift = Back * (CameraClearanceCm / 3.f);
        for (const int32 Bone : Neck2Subtree) Positions[Bone] += Shift;
        for (const int32 Bone : Neck3Subtree) Positions[Bone] += Shift;
        for (const int32 Bone : HeadSubtree) Positions[Bone] += Shift;
    }

    if (Input.bRunning)
    {
        const FQuat Raise(BindReport.ModelLeft, FMath::DegreesToRadians(48.f * CatchWeight));
        RotateAtJoint(ArmSubtree[0], Raise * FQuat(BindReport.ModelForward, FMath::DegreesToRadians(-12.f * CatchWeight)));
        RotateAtJoint(ArmSubtree[1], Raise * FQuat(BindReport.ModelForward, FMath::DegreesToRadians(12.f * CatchWeight)));
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayMotionTest, "FrontRooms.Relay.Motion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayMotionTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay motion test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Relay motion test actor"), Owner)) return false;
    auto* Feet = NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Feet);
    Owner->SetRootComponent(Feet);
    Feet->RegisterComponent();
    auto* Body = NewObject<UFrontRoomsRelayBodyComponent>(Owner);
    Owner->AddInstanceComponent(Body);
    Body->SetupAttachment(Feet);
    Body->RegisterComponent();

    FString Error;
    if (!Body->InitializeBody(Error))
    {
        AddError(Error);
        return false;
    }

    FFrontRoomsRelayBodyInput Input;
    Input.State = EFrontRoomsRelayRigState::Hunt;
    Input.DeltaSeconds = 1.f / 60.f;
    for (int32 Frame = 0; Frame < 60; ++Frame) Body->UpdateBody(Input);

    Input.bMoving = true;
    int32 LastFoot = INDEX_NONE;
    int32 StepCount = 0;
    bool bAlternating = true;
    double MaxToeDistance = 0.;
    constexpr double WalkYaw = 37.5;
    const FVector Aim(FMath::Cos(FMath::DegreesToRadians(WalkYaw)), FMath::Sin(FMath::DegreesToRadians(WalkYaw)), 0.);
    for (int32 Frame = 0; Frame < 360; ++Frame)
    {
        Owner->AddActorWorldOffset(FVector::ForwardVector * (260. * Input.DeltaSeconds));
        Input.LookWorld = Owner->GetActorLocation() + Aim * 600. + FVector::UpVector * 160.;
        if (!Body->UpdateBody(Input))
        {
            AddError(TEXT("Could not update Relay walking pose."));
            return false;
        }
        for (int32 Foot = 0; Foot < 2; ++Foot)
        {
            FVector Ball;
            if (!Body->ReadFootPlant(Foot, Ball)) continue;
            bAlternating &= Foot != LastFoot;
            LastFoot = Foot;
            ++StepCount;
            const FVector Toe = Body->GetBoneLocationByName(Foot == 0 ? TEXT("toe_L") : TEXT("toe_R"), EBoneSpaces::WorldSpace);
            MaxToeDistance = FMath::Max(MaxToeDistance, (Toe - Ball).Size2D());
        }
    }
    AddInfo(FString::Printf(TEXT("Native Relay %d steps in 6 s, greatest ball to toe %.4f cm, head yaw %.4f"),
        StepCount, MaxToeDistance, static_cast<double>(Body->ReadHeadYaw())));
    TestTrue(TEXT("Original E3 alternating cadence"), bAlternating && StepCount == 13);
    TestTrue(TEXT("Step callback is under the visually posed boot"), MaxToeDistance < 35.);
    TestTrue(TEXT("Walk head tracks the look point without turning the actor"),
        FMath::Abs(Body->ReadHeadYaw() - WalkYaw) < .2 && Owner->GetActorRotation().IsNearlyZero());

    Input.bMoving = false;
    Input.State = EFrontRoomsRelayRigState::Listen;
    Input.Hold = EFrontRoomsRelayBodyHold::LockOn;
    for (int32 Frame = 0; Frame < 16; ++Frame) Body->UpdateBody(Input);
    const FVector FrozenLeft = Body->GetBoneLocationByName(TEXT("foot_L"), EBoneSpaces::WorldSpace);
    const FVector FrozenRight = Body->GetBoneLocationByName(TEXT("foot_R"), EBoneSpaces::WorldSpace);
    double MaxDrift = 0.;
    for (int32 Frame = 0; Frame < 80; ++Frame)
    {
        Body->UpdateBody(Input);
        MaxDrift = FMath::Max(MaxDrift, (Body->GetBoneLocationByName(TEXT("foot_L"), EBoneSpaces::WorldSpace) - FrozenLeft).Length());
        MaxDrift = FMath::Max(MaxDrift, (Body->GetBoneLocationByName(TEXT("foot_R"), EBoneSpaces::WorldSpace) - FrozenRight).Length());
    }
    AddInfo(FString::Printf(TEXT("Native Relay hold foot drift %.6f cm"), MaxDrift));
    TestTrue(TEXT("Original square-up reaches full in .2 s"), FMath::IsNearlyEqual(Body->ReadSquareWeight(), 1.f));
    TestTrue(TEXT("Original S3 foot drift stays within two centimetres after the freeze settles"), MaxDrift <= 2.);

    Body->ResetArrival(290.f);
    Input = {};
    Body->UpdateBody(Input);
    FVector Position, NeutralDirection;
    TestTrue(TEXT("Valid neutral lens"), Body->GetBodyLocator(TEXT("lens"), Position, NeutralDirection));
    Input.ViewerWorld = Position + FVector::RightVector * 12.;
    Body->UpdateBody(Input);
    FVector Direction;
    TestTrue(TEXT("Valid plain Listen lens"), Body->GetBodyLocator(TEXT("lens"), Position, Direction));
    TestTrue(TEXT("Original S6 plain Listen retains clearance without revealing toward an unnoticed viewer"),
        Body->ReadCameraClearanceCm() > 0.f && FVector::DotProduct(NeutralDirection, Direction) > .99999);
    return !HasAnyErrors();
}
#endif
