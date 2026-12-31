#include "FrontRoomsRelayPose.h"

#include "Dom/JsonObject.h"

namespace
{
    constexpr float CmPerMetre = 100.f;
    constexpr float FootPlantTurnDegrees = 50.f;
    constexpr float FootPlantStepSeconds = .16f;
    constexpr float FootPlantStepLiftCm = 5.f;
    constexpr float FootPlantOutSeconds = .22f;

    // The drawn body only: how it turns and shifts where it stands, and what it keeps clear of the jambs.
    constexpr float StandTurnDegrees = 28.f;
    constexpr float StandShiftCm = 14.f;
    constexpr float StepInTime = .5f;
    constexpr float BootHalfCm = 10.f;
    constexpr float BootAheadCm = 25.f;
    constexpr float BootTwistDegrees = 50.f;
    constexpr float KneeHalfCm = 17.f;
    constexpr float CalfHalfCm = 13.f;
    /** A bent knee: how near its joint comes to the floor, how far it points outward, and how fast it swings round, in degrees a second. */
    constexpr double KneeFloorCm = 8.;
    constexpr double KneeApart = .35;
    constexpr double KneeSwingDegrees = 400.;
    /** How quickly the boots take to a new course. */
    constexpr float CourseSeconds = .05f;
    constexpr double WallHalfCm = 8.;
    /** How alike the two ways round the corner of a jamb must be for a limb to take some of each. */
    constexpr double CornerBlend = .15;
    /** From how far before the wall an arm is drawn in, and how far behind it may hang as it likes again. */
    constexpr double GatherCm = 75.;
    constexpr double SpreadCm = 110.;
    /** The share of its swing in which a boot leaves the opening before it goes to the side. */
    constexpr float RoundTheJamb = .3f;
    /** Half as thick as the arm is at the shoulder, elbow, wrist, knuckles and fingertips, folds and glove included. */
    constexpr double ArmHalfCm[] = {15., 13., 10., 9.5, 8.};
    constexpr double FingersCm = 16.;
    /** How fast an arm is drawn in and let go, in radians a second. */
    constexpr double TuckSpeed = 8.;

    // The fist: its height on the leaf and drawn back, by room, and how far the wrist stays off the leaf's middle.
    constexpr float FistHighCm = 240.f;
    constexpr float FistHitCm = 174.f;
    constexpr float WristToLeafCm = 22.5f;
    constexpr float DrawBackCm = 36.f;
    constexpr float FistCloseDegrees = 88.f;

    float Ease(float T) { return T * T * (3.f - 2.f * T); }

    float Smooth(double From, double To, double Value) { return Ease(static_cast<float>(FMath::Clamp((Value - From) / (To - From), 0., 1.))); }

    FVector SideOf(const FVector& Through) { return FVector(-Through.Y, Through.X, 0.); }

    /** The wall round the opening, for a limb that hangs from a joint of the body. */
    struct FWallBeside
    {
        FVector Centre, Through, Side;
        double HalfCm, Between, Past;

        FWallBeside(const FFrontRoomsRelayCarried& Carried, const FVector& Joint)
            : Centre(Carried.Centre), Through(Carried.Through), Side(SideOf(Carried.Through)), HalfCm(Carried.HalfCm)
        {
            // Off to the side of the opening there is only wall.
            Between = 1. - Smooth(HalfCm - 10., HalfCm + 45., FMath::Abs((Joint - Centre) | Side));
            Past = Smooth(5., 45., (Joint - Centre) | Through);
        }

        /**
         * The way out for a point this thick: in between the jambs or, once the body is through, off the wall on the body's
         * side. Round the corner, where both are as long, it takes a little of each rather than jump from one to the other.
         * Inside is the share in which a limb is drawn in however short the other way is: an arm whose shoulder is between the jambs.
         */
        FVector Out(const FVector& Point, double RadiusCm, double Inside = 0.) const
        {
            const FVector Offset = Point - Centre;
            const double Across = Offset | Side, Along = Offset | Through;
            const double In = FMath::Abs(Across) - (HalfCm - RadiusCm);
            if (In <= 0.) return FVector::ZeroVector;
            const FVector Inward = Side * (Across > 0. ? -In : In);
            const double Near = 1. - Smooth(18., FMath::Lerp(50., Along > 0. ? SpreadCm : GatherCm, Inside), FMath::Abs(Along));
            const double Off = FMath::Max(0., WallHalfCm + RadiusCm - Along);
            const double InCost = In / FMath::Max(Between, .01), OffCost = Off / FMath::Max(Past * (1. - Inside), 1e-6);
            const double Share = OffCost / (InCost + OffCost);
            return Inward * (Near * FMath::Lerp(Between, FMath::Max(Inside, FMath::Clamp((Share - .5) / CornerBlend + 1., 0., 1.)), Past)) +
                Through * (Off * FMath::Clamp((.5 - Share) / CornerBlend + 1., 0., 1.));
        }
    };

    /** The way out of the wall for a whole boot that points Ahead: for its heel or its toe, whichever stands deeper in. */
    FVector BootOut(const FWallBeside& Wall, const FVector& Boot, const FVector& Ahead)
    {
        const FVector Heel = Wall.Out(Boot - Ahead * .12, BootHalfCm), Toe = Wall.Out(Boot + Ahead, BootHalfCm);
        return Heel.SizeSquared() > Toe.SizeSquared() ? Heel : Toe;
    }

    FVector MoveTowards(FVector From, FVector To, double Distance)
    {
        const FVector Offset = To - From;
        const double Length = Offset.Length();
        return Length <= Distance ? To : From + Offset * (Distance / Length);
    }
}

bool FFrontRoomsRelayRig::BindGait(const TMap<FName, int32>& BoneIndices, const FJsonObject& Document, FString& Error)
{
    const auto Find = [&BoneIndices](FName Name)
    {
        const int32* Index = BoneIndices.Find(Name);
        return Index ? *Index : INDEX_NONE;
    };
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const TCHAR* Side = Index == 0 ? TEXT("L") : TEXT("R");
        FLegBones& Leg = Legs[Index];
        Leg.Thigh = Find(FName(*FString::Printf(TEXT("thigh_%s"), Side)));
        Leg.Shin = Find(FName(*FString::Printf(TEXT("shin_%s"), Side)));
        Leg.Foot = Find(FName(*FString::Printf(TEXT("foot_%s"), Side)));
        Leg.Toe = Find(FName(*FString::Printf(TEXT("toe_%s"), Side)));
        const FName Ball(*FString::Printf(TEXT("ball_%s"), Side));
        Leg.Ball = Locators.IndexOfByPredicate([Ball](const FLocator& Entry) { return Entry.Name == Ball; });
        if (Leg.Thigh == INDEX_NONE || Leg.Shin == INDEX_NONE || Leg.Foot == INDEX_NONE || Leg.Ball == INDEX_NONE)
        {
            Error = TEXT("Relay pose lacks required legs or ball locators.");
            return false;
        }
    }

    ThighCm = 0.0;
    ShinCm = 0.0;
    for (const FLegBones& Leg : Legs)
    {
        const FVector Hip = RefComponent[Bones[Leg.Thigh].MeshIndex].GetLocation();
        const FVector Knee = RefComponent[Bones[Leg.Shin].MeshIndex].GetLocation();
        const FVector Foot = RefComponent[Bones[Leg.Foot].MeshIndex].GetLocation();
        ThighCm += .5 * (Knee - Hip).Length();
        ShinCm += .5 * (Foot - Knee).Length();
    }
    if (ThighCm < 1. || ShinCm < 1.)
    {
        Error = TEXT("Relay reference leg lengths are invalid.");
        return false;
    }

    const TSharedPtr<FJsonObject>* Data = nullptr;
    if (Document.TryGetObjectField(TEXT("gait"), Data) && Data && Data->IsValid())
    {
        const auto ReadCm = [&](const TCHAR* Name, float KeepCm)
        {
            double Value = 0.;
            return (*Data)->TryGetNumberField(Name, Value) && FMath::IsFinite(Value) && Value > 0.
                ? static_cast<float>(Value * CmPerMetre) : KeepCm;
        };
        WalkStepCm[0] = ReadCm(TEXT("stepLow"), WalkStepCm[0]);
        WalkStepCm[1] = ReadCm(TEXT("stepStd"), WalkStepCm[1]);
        WalkStepCm[2] = ReadCm(TEXT("stepTall"), WalkStepCm[2]);
        RunStepCm[0] = ReadCm(TEXT("stepLowRun"), RunStepCm[0]);
        RunStepCm[1] = ReadCm(TEXT("stepStdRun"), RunStepCm[1]);
        RunStepCm[2] = ReadCm(TEXT("stepTallRun"), RunStepCm[2]);
        SwingLiftCm = ReadCm(TEXT("swingLift"), SwingLiftCm);
    }

    const auto Subtree = [&](int32 Root, TArray<int32>& Indices)
    {
        Indices.Reset();
        if (Root == INDEX_NONE) return;
        for (int32 Bone = Root; Bone < Bones.Num(); ++Bone)
        {
            for (int32 Parent = Bone; Parent != INDEX_NONE; Parent = Bones[Parent].Parent)
            {
                if (Parent != Root) continue;
                Indices.Add(Bone);
                break;
            }
        }
    };
    Subtree(Find(TEXT("chest")), ChestSubtree);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const TCHAR* Side = Index == 0 ? TEXT("L") : TEXT("R");
        const auto Joint = [&](const TCHAR* Name) { return Find(FName(*FString::Printf(TEXT("%s_%s"), Name, Side))); };
        FArmBones& Arm = Arms[Index];
        Subtree(Joint(TEXT("upperarm")), Arm.Upper);
        Subtree(Joint(TEXT("forearm")), Arm.Fore);
        Subtree(Joint(TEXT("hand")), Arm.Hand);
        Subtree(Joint(TEXT("fingers")), Arm.Fingers);
        Arm.Thumb = Joint(TEXT("thumb"));
        if (Arm.Upper.IsEmpty() || Arm.Fore.IsEmpty() || Arm.Hand.IsEmpty() || Arm.Fingers.IsEmpty() || Arm.Thumb == INDEX_NONE)
        {
            Error = TEXT("Relay pose lacks the joints of its arms.");
            return false;
        }
        Arm.FingersAlong = (RefComponent[Bones[Arm.Fingers[0]].MeshIndex].GetLocation() -
            RefComponent[Bones[Arm.Hand[0]].MeshIndex].GetLocation()).GetSafeNormal();
    }
    const int32 Spine = Find(TEXT("spine_02"));
    Subtree(Spine == INDEX_NONE ? Find(TEXT("chest")) : Spine, SpineSubtree);
    Subtree(Find(TEXT("neck_02")), Neck2Subtree);
    Subtree(Find(TEXT("neck_03")), Neck3Subtree);
    Subtree(Find(TEXT("head")), HeadSubtree);
    const auto FindLocator = [&](FName Name)
    {
        return Locators.IndexOfByPredicate([Name](const FLocator& Entry) { return Entry.Name == Name; });
    };
    LensLocator = FindLocator(TEXT("lens"));
    HoodTop = FindLocator(TEXT("hood_front_top"));
    HoodLow = FindLocator(TEXT("hood_front_low"));
    if (LensLocator == INDEX_NONE || HoodTop == INDEX_NONE || HoodLow == INDEX_NONE ||
        HeadSubtree.IsEmpty() || Neck2Subtree.IsEmpty() || Neck3Subtree.IsEmpty())
    {
        Error = TEXT("Relay pose lacks required neck or hood landmarks.");
        return false;
    }
    return true;
}

void FFrontRoomsRelayPoser::ResetGait()
{
    GaitPhase = GaitWeight = SpeedCm = PlantWeight = 0.f;
    bGaitLocked = bPlanted = bFeetKnown = false;
    bHasBodyPosition = true;
    LastBodyLocation = Model.GetLocation();
    VelocityDirection = Model.TransformVectorNoScale(Rig->BindReport.ModelForward);
    for (FQuat& Tuck : Tucked) Tuck = FQuat::Identity;
    for (FLeg& Leg : Legs)
    {
        Leg.bStance = true;
        Leg.bLanded = false;
        Leg.PlantTime = 1.f;
        Leg.Yaw = Model.Rotator().Yaw;
    }
}

bool FFrontRoomsRelayPoser::HasJumped(const FTransform& Next) const
{
    return !bHasBodyPosition || FVector::DistSquared(Next.GetLocation(), LastBodyLocation) > FMath::Square(300.);
}

bool FFrontRoomsRelayPoser::PrepareGait(const FFrontRoomsRelayBodyInput& Input, float DeltaSeconds,
    const FFrontRoomsRelayCarried* Carried)
{
    const FVector Current = Model.GetLocation();
    if (DeltaSeconds > 0.f)
    {
        FVector Delta = Current - LastBodyLocation;
        Delta.Z = 0.;
        const double Speed = Delta.Length() / DeltaSeconds;
        SpeedCm = FMath::Lerp(SpeedCm, static_cast<float>(Speed), 1.f - FMath::Exp(-DeltaSeconds / .12f));
        if (Delta.SizeSquared() > 1e-4)
        {
            // Where the boots come down turns with the body, not in one frame.
            const FVector Course = Delta.GetSafeNormal();
            const FVector Turning = Carried ? FMath::Lerp(VelocityDirection, Course, 1. - FMath::Exp(-DeltaSeconds / CourseSeconds)).GetSafeNormal() : Course;
            VelocityDirection = Turning.IsZero() ? Course : Turning;
        }
    }
    LastBodyLocation = Current;
    const bool bWalking = (Input.bMoving || (Carried && Carried->bStepping)) && SpeedCm > 15.f;
    // A drawn body that turns or shifts where it stands does it in steps.
    bStandSteps = Carried && !bWalking && GaitWeight <= 0.f;
    const bool bHeld = bStandSteps || (Input.State == EFrontRoomsRelayRigState::Listen && Input.Hold != EFrontRoomsRelayBodyHold::None);
    if (bHeld && !bPlanted && bFeetKnown)
    {
        bPlanted = true;
        PlantWeight = 1.f;
        const float Yaw = Model.Rotator().Yaw;
        for (FLeg& Leg : Legs)
        {
            Leg.PlantWorld = Leg.LastWorld;
            Leg.PlantYaw = Yaw;
            Leg.PlantTime = 1.f;
        }
    }
    else if (!bHeld) bPlanted = false;
    if (!bPlanted) PlantWeight = FMath::Max(0.f, PlantWeight - DeltaSeconds / FootPlantOutSeconds);
    return bWalking;
}

void FFrontRoomsRelayPoser::ApplyGaitSwing(bool bRunning, float DoorWeight)
{
    const FFrontRoomsRelayRig& R = *Rig;
    const float Amplitude = GaitWeight * (1.f - .7f * DoorWeight) * (bRunning ? 1.6f : 1.f);
    if (Amplitude <= 0.f) return;
    const float Swing = FMath::Sin(GaitPhase * 2.f * UE_PI) * Amplitude;
    const auto SwingBones = [&](const TArray<int32>& Subtree, const FVector& Axis, float Degrees)
    {
        const FQuat Rotation(Axis, FMath::DegreesToRadians(Degrees * Swing));
        for (const int32 Bone : Subtree) Deltas[Bone] = Rotation * Deltas[Bone];
    };
    SwingBones(R.Arms[0].Upper, R.BindReport.ModelLeft, -13.f);
    SwingBones(R.Arms[1].Upper, R.BindReport.ModelLeft, 13.f);
    SwingBones(R.ChestSubtree, R.BindReport.ModelUp, 3.f);
}

void FFrontRoomsRelayPoser::ApplyGaitLegs(float DeltaSeconds, bool bWalking, bool bRunning, float StepCm,
    float DoorWeight, double PinCm, const FFrontRoomsRelayCarried* Carried, const FFrontRoomsRelayPoser* Lead)
{
    const FFrontRoomsRelayRig& R = *Rig;
    const FVector Pin = R.BindReport.ModelUp * PinCm;
    const float Yaw = Model.Rotator().Yaw;
    const FVector Toes[2] = { BootAhead(0, Yaw), BootAhead(1, Yaw) };
    const auto OffTheWall = [&](int32 Index, const FVector& Boot)
    {
        if (!Carried || !Carried->bInOpening) return Boot;
        return Boot + BootOut(FWallBeside(*Carried, Model.TransformPosition(Positions[R.Legs[Index].Thigh])), Boot, Toes[Index]);
    };
    const FVector Neutral[2] = { OffTheWall(0, Model.TransformPosition(Positions[R.Legs[0].Foot] - Pin)),
        OffTheWall(1, Model.TransformPosition(Positions[R.Legs[1].Foot] - Pin)) };
    const float Beta = bRunning ? .40f : .62f;
    float Advanced = 0.f;
    const float Lift = R.SwingLiftCm * (1.f - .7f * DoorWeight);
    const FVector Ahead = VelocityDirection * (Beta * StepCm);
    if (bWalking)
    {
        if (!bGaitLocked)
        {
            bGaitLocked = true;
            for (int32 Index = 0; Index < 2; ++Index)
            {
                Legs[Index].Locked = Neutral[Index];
                Legs[Index].bStance = true;
            }
        }
        const float Rate = SpeedCm / FMath::Max(2.f * StepCm, 20.f);
        float Turned = Rate * DeltaSeconds;
        GaitPhase = FMath::Frac(GaitPhase + Turned);
        if (Lead && Lead->bGaitLocked)
        {
            // The boots land with the steps that are heard. After a stand at a door they catch up within a stride.
            float Behind = Lead->GaitPhase - GaitPhase;
            Behind -= FMath::RoundToFloat(Behind);
            Turned *= .5f;
            GaitPhase = FMath::Abs(Behind) <= Turned ? Lead->GaitPhase : FMath::Frac(GaitPhase + FMath::Sign(Behind) * Turned + 1.f);
            Turned *= 3.f;
        }
        Advanced = Turned;
    }

    for (int32 Index = 0; Index < 2; ++Index)
    {
        FLeg& Leg = Legs[Index];
        Leg.bLanded = false;
        FVector Target = Neutral[Index];
        if (bGaitLocked)
        {
            const float Phase = FMath::Frac(GaitPhase + .5f * Index);
            // From a run into a walk the floor's share of the stride changes. A boot in the air still comes down where it was going.
            const bool bStance = Phase < (Carried && !Leg.bStance ? Leg.LiftPhase : Beta);
            const FVector Landing = OffTheWall(Index, Neutral[Index] + Ahead);
            if (bStance && !Leg.bStance)
            {
                Leg.bStance = true;
                Leg.Locked = Landing;
                Leg.bLanded = true;
            }
            else if (!bStance && Leg.bStance)
            {
                Leg.bStance = false;
                Leg.SwingFrom = Leg.Locked;
                Leg.LiftPhase = Carried ? FMath::Max(Beta, Phase - Advanced) : Beta;
                Leg.LiftYaw = Leg.Yaw;
            }

            if (Leg.bStance)
            {
                if ((Leg.Locked - Neutral[Index]).Size2D() > Beta * StepCm + 35.f)
                    Leg.Locked = MoveTowards(Leg.Locked, Neutral[Index], DeltaSeconds * 250.f);
                Target = Leg.Locked;
            }
            else
            {
                const float From = Carried ? Leg.LiftPhase : Beta;
                const float Alpha = (Phase - From) / (1.f - From);
                Target = FMath::Lerp(Leg.SwingFrom, Landing, Ease(Alpha));
                Target.Z += Lift * FMath::Sin(Alpha * UE_PI);
                Leg.Yaw = Leg.LiftYaw + FMath::FindDeltaAngleDegrees(Leg.LiftYaw, Yaw) * Ease(FMath::Min(1.f, Alpha * 1.5f));
                if (Carried && Carried->bInOpening)
                {
                    // Round the jamb, not through it: sideways first on the way in, and out of the opening first on the way out.
                    const FWallBeside Wall(*Carried, Model.TransformPosition(Positions[R.Legs[Index].Thigh]));
                    const FVector Lifted = Leg.SwingFrom - Wall.Centre, Lands = Landing - Wall.Centre, Way = Landing - Leg.SwingFrom;
                    const auto Outside = [&](const FVector& At) { return Smooth(0., 45., FMath::Abs(At | Wall.Side) + BootHalfCm - Wall.HalfCm); };
                    const float Through = RoundTheJamb * Smooth(-40., 0., Lands | Wall.Through) * (1.f - Smooth(15., 50., Lifted | Wall.Through));
                    const float ForthLate = Through * Outside(Lifted) * Smooth(10., 40., -(Lifted | Wall.Through)), SideLate = Through * Outside(Lands);
                    const auto Share = [&](float Late) { return Ease(FMath::Clamp((Alpha - Late) / (1.f - SideLate - ForthLate), 0.f, 1.f)) - Ease(Alpha); };
                    Target += Wall.Through * ((Way | Wall.Through) * Share(ForthLate)) + Wall.Side * ((Way | Wall.Side) * Share(SideLate));
                    Target += BootOut(Wall, Target, BootAhead(Index, Leg.Yaw));
                }
            }
            if (Carried && !bWalking)
            {
                // Coming to rest, one boot after the other goes home.
                const float Home = Ease(FMath::Clamp((GaitWeight - StepInTime * Index) / StepInTime, 0.f, 1.f));
                const double Way = FVector::Dist2D(Neutral[Index], Target);
                Target = FMath::Lerp(Neutral[Index], Target, Home);
                Target.Z += FootPlantStepLiftCm * FMath::Sin(Home * UE_PI) * FMath::Min(1., Way / 20.);
            }
            else if (GaitWeight < 1.f) Target = FMath::Lerp(Neutral[Index], Target, GaitWeight);
            if (!bWalking && GaitWeight <= 0.f) bGaitLocked = false;
        }
        const FVector Planted = PlantFoot(Index, Target, Neutral[Index], DeltaSeconds);
        SolveLeg(Index, Model.InverseTransformPosition(Planted), DeltaSeconds, Carried);
        if (Carried) TurnBoot(Index);
        else Leg.Yaw = Yaw;
    }
    bFeetKnown = true;
}

FVector FFrontRoomsRelayPoser::BootAhead(int32 Index, float Yaw) const
{
    const FVector Toe = Model.TransformVectorNoScale(Deltas[Rig->Legs[Index].Foot].RotateVector(Rig->BindReport.ModelForward));
    return FQuat(FVector::UpVector, FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Model.Rotator().Yaw, Yaw)))
        .RotateVector(FVector(Toe.X, Toe.Y, 0.).GetSafeNormal() * BootAheadCm);
}

void FFrontRoomsRelayPoser::TurnBoot(int32 Index)
{
    // A boot on the floor stays as it came down while the body turns over it, as far as an ankle goes.
    const FFrontRoomsRelayRig& R = *Rig;
    const auto& Bones = R.Legs[Index];
    FLeg& Leg = Legs[Index];
    const float Yaw = Model.Rotator().Yaw;
    const float Twist = FMath::Clamp(static_cast<float>(FMath::FindDeltaAngleDegrees(Yaw, Leg.Yaw)), -BootTwistDegrees, BootTwistDegrees);
    Leg.Yaw = Yaw + Twist;
    if (FMath::Abs(Twist) < .01f) return;
    const FQuat Turn(R.BindReport.ModelUp, FMath::DegreesToRadians(Twist));
    Deltas[Bones.Foot] = Turn * Deltas[Bones.Foot];
    if (Bones.Toe == INDEX_NONE) return;
    Deltas[Bones.Toe] = Turn * Deltas[Bones.Toe];
    Positions[Bones.Toe] = Positions[Bones.Foot] + Turn.RotateVector(Positions[Bones.Toe] - Positions[Bones.Foot]);
}

FVector FFrontRoomsRelayPoser::PlantFoot(int32 Index, FVector Position, FVector Neutral, float DeltaSeconds)
{
    FLeg& Leg = Legs[Index];
    if (bPlanted)
    {
        FVector Planted = Leg.PlantWorld;
        Planted.Z += FMath::Clamp(Neutral.Z - Planted.Z, -150. * DeltaSeconds, 150. * DeltaSeconds);
        const float Yaw = Model.Rotator().Yaw;
        if (Leg.PlantTime < 1.f)
        {
            Leg.PlantTime = FMath::Min(1.f, Leg.PlantTime + DeltaSeconds / FootPlantStepSeconds);
            Planted = FMath::Lerp(Leg.PlantFrom, Neutral, Ease(Leg.PlantTime));
            Planted.Z += FootPlantStepLiftCm * FMath::Sin(Leg.PlantTime * UE_PI);
            Leg.Yaw = Leg.LiftYaw + FMath::FindDeltaAngleDegrees(Leg.LiftYaw, Yaw) * Ease(Leg.PlantTime);
            if (Leg.PlantTime >= 1.f) Leg.PlantYaw = Yaw;
        }
        else if (Legs[1 - Index].PlantTime >= 1.f &&
            (FMath::Abs(FMath::FindDeltaAngleDegrees(Leg.PlantYaw, Yaw)) > (bStandSteps ? StandTurnDegrees : FootPlantTurnDegrees) ||
                (bStandSteps && FVector::Dist2D(Planted, Neutral) > StandShiftCm)))
        {
            Leg.PlantFrom = Planted;
            Leg.LiftYaw = Leg.Yaw;
            Leg.PlantTime = 0.f;
        }
        Leg.PlantWorld = Planted;
    }
    if (PlantWeight > 0.f) Position = FMath::Lerp(Position, Leg.PlantWorld, PlantWeight);
    Leg.LastWorld = Position;
    return Position;
}

void FFrontRoomsRelayPoser::SolveLeg(int32 Index, const FVector& Target, float DeltaSeconds, const FFrontRoomsRelayCarried* Carried)
{
    const FFrontRoomsRelayRig& R = *Rig;
    const auto& Leg = R.Legs[Index];
    const FVector Hip = Positions[Leg.Thigh];
    const FVector KneeKey = Positions[Leg.Shin];
    const FVector AnkleKey = Positions[Leg.Foot];
    const FVector Offset = Target - Hip;
    const double Distance = Offset.Length();
    if (Distance < .01) return;
    const FVector Direction = Offset / Distance;
    const double Reach = FMath::Clamp(Distance, FMath::Abs(R.ThighCm - R.ShinCm) + .1, R.ThighCm + R.ShinCm - .1);
    const double Cos = FMath::Clamp((R.ThighCm * R.ThighCm + Reach * Reach - R.ShinCm * R.ShinCm) / (2. * R.ThighCm * Reach), -1., 1.);
    const double Sin = FMath::Sqrt(1. - Cos * Cos);
    FVector Pole = FVector::VectorPlaneProject(KneeKey - Hip, Direction);
    if (Carried && Carried->DoorWeight > 0.f)
    {
        // Folded, it goes on bent legs with the knees ahead and a little apart. The key pose's own knees, which trail behind the
        // body, would snap over whenever a boot comes under it.
        const FVector Apart = R.BindReport.ModelLeft * (Index == 0 ? KneeApart : -KneeApart);
        const FVector Ahead = FVector::VectorPlaneProject(R.BindReport.ModelForward + Apart, Direction).GetSafeNormal();
        Pole = FMath::Lerp(Pole.GetSafeNormal(), Ahead, FMath::Min(1., 3. * Carried->DoorWeight));
    }
    if (Pole.SizeSquared() < .01) Pole = FVector::VectorPlaneProject(R.BindReport.ModelForward, Direction);
    Pole = Pole.GetSafeNormal();
    FVector Knee = Hip + Direction * (R.ThighCm * Cos) + Pole * (R.ThighCm * Sin);
    if (Carried)
    {
        // A leg that would meet the wall or a knee that would sink into the floor turns out of the way, by as little as it takes,
        // round the line from hip to ankle.
        const FWallBeside Wall(*Carried, Model.TransformPosition(Hip));
        const FVector Middle = Hip + Direction * (R.ThighCm * Cos), Low = Hip + Direction * Reach;
        const FVector Up = Model.InverseTransformVectorNoScale(FVector::UpVector);
        const double Radius = R.ThighCm * Sin;
        // It swings from one side to the other rather than snap over.
        const FVector Ahead = FVector::VectorPlaneProject(R.BindReport.ModelForward, Direction).GetSafeNormal(), Aside = Direction ^ Ahead;
        const auto SwingKnee = [&]
        {
            const FVector Out = Knee - Middle;
            const double Wanted = FMath::Atan2(Out | Aside, Out | Ahead);
            double& Swivel = Legs[Index].Swivel;
            const double Most = FMath::DegreesToRadians(KneeSwingDegrees) * DeltaSeconds;
            Swivel = FMath::UnwindRadians(Swivel + FMath::Clamp(FMath::UnwindRadians(Wanted - Swivel), -Most, Most));
            Knee = Middle + (Ahead * FMath::Cos(Swivel) + Aside * FMath::Sin(Swivel)) * Radius;
        };
        for (int32 Pass = 0; Pass < 3 && Radius > 1.; ++Pass)
        {
            // Of all the places along thigh and shin the one that asks most of the knee.
            double Way = Pass > 0 ? .01 : FMath::Max(.01, Model.GetLocation().Z + KneeFloorCm - Model.TransformPosition(Knee).Z);
            FVector Clear = Way > .01 ? Up : FVector::ZeroVector;
            for (int32 Step = 2; Step <= 8 && Pass > 0 && Carried->bInOpening; ++Step)
            {
                const double Down = Step * .2, Share = Down <= 1. ? Down : 2. - Down;
                const FVector Point = Down <= 1. ? FMath::Lerp(Hip, Knee, Down) : FMath::Lerp(Knee, Low, Down - 1.);
                const FVector Out = Wall.Out(Model.TransformPosition(Point), Down <= 1. ? KneeHalfCm : FMath::Lerp(KneeHalfCm, CalfHalfCm, Down - 1.));
                const double Need = Out.Length() / Share;
                if (Need <= Way) continue;
                Way = Need;
                Clear = Model.InverseTransformVectorNoScale(Out).GetSafeNormal();
            }
            if (Clear.IsZero())
            {
                if (Pass == 0) SwingKnee();
                continue;
            }
            const FVector Out = (Knee - Middle) / Radius, Across = Direction ^ Out;
            const double Along = Out | Clear, Beside = Across | Clear, Most = FMath::Sqrt(Along * Along + Beside * Beside);
            if (Most < .001) break;
            const double Best = FMath::Atan2(Beside, Along), Spare = FMath::Acos(FMath::Clamp((Along + Way / Radius) / Most, -1., 1.));
            const double Turn = Best > 0. ? FMath::Max(0., Best - Spare) : FMath::Min(0., Best + Spare);
            Knee = Middle + (Out * FMath::Cos(Turn) + Across * FMath::Sin(Turn)) * Radius;
            if (Pass == 0) SwingKnee();
        }
    }
    const FVector Ankle = Hip + Direction * Reach;
    Deltas[Leg.Thigh] = FQuat::FindBetweenVectors(KneeKey - Hip, Knee - Hip) * Deltas[Leg.Thigh];
    Deltas[Leg.Shin] = FQuat::FindBetweenVectors(AnkleKey - KneeKey, Ankle - Knee) * Deltas[Leg.Shin];
    Positions[Leg.Shin] = Knee;
    Positions[Leg.Foot] = Ankle;
    if (Leg.Toe != INDEX_NONE) Positions[Leg.Toe] += Ankle - AnkleKey;
}

void FFrontRoomsRelayPoser::ApplyHammer(const FFrontRoomsRelayCarried& Carried)
{
    const FFrontRoomsRelayRig& R = *Rig;
    const auto& Arm = R.Arms[1];
    const float Share = Ease(Carried.HammerWeight);
    const float Back = Carried.HammerBack;
    const FVector Shoulder = Positions[Arm.Upper[0]];
    const FVector Elbow = Positions[Arm.Fore[0]];
    const FVector Wrist = Positions[Arm.Hand[0]];

    // Drawn back beside the hood, then down and forward onto the leaf, a hand to the right of its middle.
    const float High = FistHighCm - 42.f * Carried.LowShare;
    const float Hit = FistHitCm - 26.f * Carried.LowShare + 12.f * Carried.TallShare;
    const FVector World = Carried.Centre + SideOf(Carried.Through) * (20.f + 20.f * Back) + FVector::UpVector * FMath::Lerp(Hit, High, Back)
        - Carried.Through * (WristToLeafCm + DrawBackCm * Back + 5.f * FMath::Sin(Back * UE_PI));
    const FVector Target = FMath::Lerp(Wrist, Model.InverseTransformPosition(World), Share);
    const double Upper = (Elbow - Shoulder).Length(), Fore = (Wrist - Elbow).Length();
    const FVector Offset = Target - Shoulder;
    const FVector Direction = Offset.GetSafeNormal();
    if (Direction.IsZero()) return;
    const double Reach = FMath::Clamp(Offset.Length(), FMath::Abs(Upper - Fore) + 1., Upper + Fore - .5);
    const auto Square = [&](const FVector& Outwards) { return FVector::VectorPlaneProject(Outwards, Direction).GetSafeNormal(); };
    const FVector Outward = -.8 * R.BindReport.ModelLeft - .25 * R.BindReport.ModelForward - (.35 + .2 * (1. - Back)) * R.BindReport.ModelUp;
    const FVector Pole = Square(FMath::Lerp(Square(Elbow - Shoulder), Square(Outward), Share));
    const double Cos = FMath::Clamp((Upper * Upper + Reach * Reach - Fore * Fore) / (2. * Upper * Reach), -1., 1.);
    const FVector ElbowTo = Shoulder + Direction * (Upper * Cos) + Pole * (Upper * FMath::Sqrt(1. - Cos * Cos));
    RotateAtJoint(Arm.Upper, FQuat::FindBetweenVectors(Elbow - Shoulder, ElbowTo - Shoulder));
    const FVector At = Positions[Arm.Fore[0]];
    RotateAtJoint(Arm.Fore, FQuat::FindBetweenVectors(Positions[Arm.Hand[0]] - At, Shoulder + Direction * Reach - At));

    // Closed, so that the knuckles meet the leaf.
    const FVector Palm = Positions[Arm.Hand[0]];
    const FVector Along = (Positions[Arm.Fingers[0]] - Palm).GetSafeNormal();
    const FVector Across = FVector::VectorPlaneProject(Positions[Arm.Thumb] - Palm, Along).GetSafeNormal();
    if (!Across.IsZero()) RotateAtJoint(Arm.Fingers, FQuat(-Across, FMath::DegreesToRadians(FistCloseDegrees * Share)));
}

void FFrontRoomsRelayPoser::TuckArm(int32 Index, const FFrontRoomsRelayCarried& Carried, float DeltaSeconds)
{
    const auto& Arm = Rig->Arms[Index];
    FQuat Whole = FQuat::Identity;
    const auto Turn = [&](const FQuat& Rotation)
    {
        RotateAtJoint(Arm.Upper, Rotation);
        Whole = Rotation * Whole;
    };
    // An arm that would meet the wall, usually the one that trails while the body already turns away, is drawn in from the shoulder.
    const FVector Shoulder = Positions[Arm.Upper[0]];
    const FWallBeside Wall(Carried, Model.TransformPosition(Shoulder));
    if (Carried.bInOpening && Wall.Past > 0.)
    {
        // One that reaches back through the opening comes along as soon as the body turns off to the side.
        const FVector Facing = Model.TransformVectorNoScale(Rig->BindReport.ModelForward);
        const FVector Beside = Model.TransformPosition(Shoulder) - Wall.Centre;
        const double Turned = Wall.Past * Smooth(.985, .75, Facing | Wall.Through) * (1. - Smooth(130., 200., Beside | Wall.Through)) *
            (1. - Smooth(Wall.HalfCm + 60., Wall.HalfCm + 140., FMath::Abs(Beside | Wall.Side)));
        const FVector Hang = Positions[Arm.Hand[0]] - Shoulder;
        const double Back = FMath::Atan2(-(Hang | Rig->BindReport.ModelForward), FMath::Max(1., -(Hang | Rig->BindReport.ModelUp)));
        if (Back > 0. && Turned > 0.) Turn(FQuat(Rig->BindReport.ModelLeft, Back * Turned));
    }
    for (int32 Pass = 0; Pass < 3 && Carried.bInOpening; ++Pass)
    {
        const FVector Wrist = Positions[Arm.Hand[0]], Knuckles = Positions[Arm.Fingers[0]];
        const FVector Joints[] = {Shoulder, Positions[Arm.Fore[0]], Wrist, Knuckles,
            Knuckles + Deltas[Arm.Fingers[0]].RotateVector(Arm.FingersAlong) * FingersCm};
        double Most = .001;
        FVector Round = FVector::ZeroVector;
        for (int32 Part = 0; Part + 1 < UE_ARRAY_COUNT(Joints); ++Part)
        {
            const int32 Steps = Part < 2 ? 6 : 2;
            for (int32 Step = 1; Step <= Steps; ++Step)
            {
                const double Along = static_cast<double>(Step) / Steps;
                const FVector Point = FMath::Lerp(Joints[Part], Joints[Part + 1], Along);
                const FVector Out = Model.InverseTransformVectorNoScale(
                    Wall.Out(Model.TransformPosition(Point), FMath::Lerp(ArmHalfCm[Part], ArmHalfCm[Part + 1], Along), Wall.Between));
                const double Way = Out.Length();
                if (Way < .05) continue;
                // Too near the shoulder to be moved by turning it.
                const FVector Axis = (Point - Shoulder) ^ (Out / Way);
                const double Lever = Axis.Length();
                if (Lever < 25. || Way / Lever <= Most) continue;
                Most = Way / Lever;
                Round = Axis / Lever;
            }
        }
        if (Round.IsZero()) break;
        Turn(FQuat(Round, FMath::Min(Most, .6)));
    }

    // It is drawn in and let go no faster than an arm moves.
    FQuat& Shown = Tucked[Index];
    const double Angle = 2. * FMath::Acos(FMath::Min(1., FMath::Abs((Whole * Shown.Inverse()).W))), Most = TuckSpeed * DeltaSeconds;
    Shown = Angle > Most ? FQuat::Slerp(Shown, Whole, Most / Angle) : Whole;
    RotateAtJoint(Arm.Upper, Shown * Whole.Inverse());
}

bool FFrontRoomsRelayPoser::ReadFootPlant(int32 Leg, FVector& WorldBall) const
{
    if (!Rig || Leg < 0 || Leg >= 2 || !Legs[Leg].bLanded) return false;
    WorldBall = Model.TransformPosition(LocatorPosition(Rig->Locators[Rig->Legs[Leg].Ball]));
    return true;
}
