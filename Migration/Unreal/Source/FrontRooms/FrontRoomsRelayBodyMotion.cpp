#include "FrontRoomsRelayBody.h"

#include "Dom/JsonObject.h"

namespace
{
    constexpr float CmPerMetre = 100.f;
    constexpr float FootPlantTurnDegrees = 50.f;
    constexpr float FootPlantStepSeconds = .16f;
    constexpr float FootPlantStepLiftCm = 5.f;
    constexpr float FootPlantOutSeconds = .22f;

    float Ease(float T) { return T * T * (3.f - 2.f * T); }

    FVector MoveTowards(FVector From, FVector To, double Distance)
    {
        const FVector Offset = To - From;
        const double Length = Offset.Length();
        return Length <= Distance ? To : From + Offset * (Distance / Length);
    }
}

bool UFrontRoomsRelayBodyComponent::BindGait(const TMap<FName, int32>& BoneIndices, const FJsonObject& Document, FString& Error)
{
    const auto Find = [&BoneIndices](FName Name)
    {
        const int32* Index = BoneIndices.Find(Name);
        return Index ? *Index : INDEX_NONE;
    };
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const TCHAR* Side = Index == 0 ? TEXT("L") : TEXT("R");
        FLeg& Leg = Legs[Index];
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
    for (const FLeg& Leg : Legs)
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
    Subtree(Find(TEXT("upperarm_L")), ArmSubtree[0]);
    Subtree(Find(TEXT("upperarm_R")), ArmSubtree[1]);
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

void UFrontRoomsRelayBodyComponent::ResetGait()
{
    GaitPhase = GaitWeight = SpeedCm = PlantWeight = 0.f;
    bGaitLocked = bPlanted = bFeetKnown = false;
    bHasBodyPosition = true;
    LastBodyLocation = GetComponentLocation();
    VelocityDirection = GetComponentTransform().TransformVectorNoScale(BindReport.ModelForward);
    for (FLeg& Leg : Legs)
    {
        Leg.bStance = true;
        Leg.bLanded = false;
        Leg.PlantTime = 1.f;
    }
}

bool UFrontRoomsRelayBodyComponent::PrepareGait(const FFrontRoomsRelayBodyInput& Input, float DeltaSeconds)
{
    const FVector Current = GetComponentLocation();
    if (!bHasBodyPosition || FVector::DistSquared(Current, LastBodyLocation) > FMath::Square(300.))
        ResetArrival(Input.CeilingCm);

    if (DeltaSeconds > 0.f)
    {
        FVector Delta = Current - LastBodyLocation;
        Delta.Z = 0.;
        const double Speed = Delta.Length() / DeltaSeconds;
        SpeedCm = FMath::Lerp(SpeedCm, static_cast<float>(Speed), 1.f - FMath::Exp(-DeltaSeconds / .12f));
        if (Delta.SizeSquared() > 1e-4) VelocityDirection = Delta.GetSafeNormal();
    }
    LastBodyLocation = Current;
    const bool bHeld = Input.State == EFrontRoomsRelayRigState::Listen && Input.Hold != EFrontRoomsRelayBodyHold::None;
    if (bHeld && !bPlanted && bFeetKnown)
    {
        bPlanted = true;
        PlantWeight = 1.f;
        const float Yaw = GetComponentRotation().Yaw;
        for (FLeg& Leg : Legs)
        {
            Leg.PlantWorld = Leg.LastWorld;
            Leg.PlantYaw = Yaw;
            Leg.PlantTime = 1.f;
        }
    }
    else if (!bHeld) bPlanted = false;
    if (!bPlanted) PlantWeight = FMath::Max(0.f, PlantWeight - DeltaSeconds / FootPlantOutSeconds);
    return Input.bMoving && SpeedCm > 15.f;
}

void UFrontRoomsRelayBodyComponent::ApplyGaitSwing(bool bRunning, float DoorWeight)
{
    const float Amplitude = GaitWeight * (1.f - .7f * DoorWeight) * (bRunning ? 1.6f : 1.f);
    if (Amplitude <= 0.f) return;
    const float Swing = FMath::Sin(GaitPhase * 2.f * UE_PI) * Amplitude;
    const auto SwingBones = [&](const TArray<int32>& Subtree, const FVector& Axis, float Degrees)
    {
        const FQuat Rotation(Axis, FMath::DegreesToRadians(Degrees * Swing));
        for (const int32 Bone : Subtree) Deltas[Bone] = Rotation * Deltas[Bone];
    };
    SwingBones(ArmSubtree[0], BindReport.ModelLeft, -13.f);
    SwingBones(ArmSubtree[1], BindReport.ModelLeft, 13.f);
    SwingBones(ChestSubtree, BindReport.ModelUp, 3.f);
}

void UFrontRoomsRelayBodyComponent::ApplyGaitLegs(float DeltaSeconds, bool bWalking, bool bRunning, float StepCm,
    float DoorWeight, double PinCm)
{
    const FTransform Model = GetComponentTransform();
    const FVector Pin = BindReport.ModelUp * PinCm;
    const FVector Neutral[2] = { Model.TransformPosition(Positions[Legs[0].Foot] - Pin),
        Model.TransformPosition(Positions[Legs[1].Foot] - Pin) };
    const float Beta = bRunning ? .40f : .62f;
    const float Lift = SwingLiftCm * (1.f - .7f * DoorWeight);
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
        GaitPhase = FMath::Frac(GaitPhase + Rate * DeltaSeconds);
    }

    for (int32 Index = 0; Index < 2; ++Index)
    {
        FLeg& Leg = Legs[Index];
        Leg.bLanded = false;
        FVector Target = Neutral[Index];
        if (bGaitLocked)
        {
            const float Phase = FMath::Frac(GaitPhase + .5f * Index);
            const bool bStance = Phase < Beta;
            const FVector Landing = Neutral[Index] + Ahead;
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
            }

            if (Leg.bStance)
            {
                if ((Leg.Locked - Neutral[Index]).Size2D() > Beta * StepCm + 35.f)
                    Leg.Locked = MoveTowards(Leg.Locked, Neutral[Index], DeltaSeconds * 250.f);
                Target = Leg.Locked;
            }
            else
            {
                const float Alpha = (Phase - Beta) / (1.f - Beta);
                Target = FMath::Lerp(Leg.SwingFrom, Landing, Ease(Alpha));
                Target.Z += Lift * FMath::Sin(Alpha * UE_PI);
            }
            if (GaitWeight < 1.f) Target = FMath::Lerp(Neutral[Index], Target, GaitWeight);
            if (!bWalking && GaitWeight <= 0.f) bGaitLocked = false;
        }
        const FVector Planted = PlantFoot(Index, Target, Neutral[Index], DeltaSeconds);
        SolveLeg(Leg, Model.InverseTransformPosition(Planted));
    }
    bFeetKnown = true;
}

FVector UFrontRoomsRelayBodyComponent::PlantFoot(int32 Index, FVector Position, FVector Neutral, float DeltaSeconds)
{
    FLeg& Leg = Legs[Index];
    if (bPlanted)
    {
        FVector Planted = Leg.PlantWorld;
        Planted.Z += FMath::Clamp(Neutral.Z - Planted.Z, -150. * DeltaSeconds, 150. * DeltaSeconds);
        const float Yaw = GetComponentRotation().Yaw;
        if (Leg.PlantTime < 1.f)
        {
            Leg.PlantTime = FMath::Min(1.f, Leg.PlantTime + DeltaSeconds / FootPlantStepSeconds);
            Planted = FMath::Lerp(Leg.PlantFrom, Neutral, Ease(Leg.PlantTime));
            Planted.Z += FootPlantStepLiftCm * FMath::Sin(Leg.PlantTime * UE_PI);
            if (Leg.PlantTime >= 1.f) Leg.PlantYaw = Yaw;
        }
        else if (Legs[1 - Index].PlantTime >= 1.f &&
            FMath::Abs(FMath::FindDeltaAngleDegrees(Leg.PlantYaw, Yaw)) > FootPlantTurnDegrees)
        {
            Leg.PlantFrom = Planted;
            Leg.PlantTime = 0.f;
        }
        Leg.PlantWorld = Planted;
    }
    if (PlantWeight > 0.f) Position = FMath::Lerp(Position, Leg.PlantWorld, PlantWeight);
    Leg.LastWorld = Position;
    return Position;
}

void UFrontRoomsRelayBodyComponent::SolveLeg(FLeg& Leg, const FVector& Target)
{
    const FVector Hip = Positions[Leg.Thigh];
    const FVector KneeKey = Positions[Leg.Shin];
    const FVector AnkleKey = Positions[Leg.Foot];
    const FVector Offset = Target - Hip;
    const double Distance = Offset.Length();
    if (Distance < .01) return;
    const FVector Direction = Offset / Distance;
    const double Reach = FMath::Clamp(Distance, FMath::Abs(ThighCm - ShinCm) + .1, ThighCm + ShinCm - .1);
    const double Cos = FMath::Clamp((ThighCm * ThighCm + Reach * Reach - ShinCm * ShinCm) / (2. * ThighCm * Reach), -1., 1.);
    const double Sin = FMath::Sqrt(1. - Cos * Cos);
    FVector Pole = FVector::VectorPlaneProject(KneeKey - Hip, Direction);
    if (Pole.SizeSquared() < .01) Pole = FVector::VectorPlaneProject(BindReport.ModelForward, Direction);
    const FVector Knee = Hip + Direction * (ThighCm * Cos) + Pole.GetSafeNormal() * (ThighCm * Sin);
    const FVector Ankle = Hip + Direction * Reach;
    Deltas[Leg.Thigh] = FQuat::FindBetweenVectors(KneeKey - Hip, Knee - Hip) * Deltas[Leg.Thigh];
    Deltas[Leg.Shin] = FQuat::FindBetweenVectors(AnkleKey - KneeKey, Ankle - Knee) * Deltas[Leg.Shin];
    Positions[Leg.Shin] = Knee;
    Positions[Leg.Foot] = Ankle;
    if (Leg.Toe != INDEX_NONE) Positions[Leg.Toe] += Ankle - AnkleKey;
}

bool UFrontRoomsRelayBodyComponent::ReadFootPlant(int32 Leg, FVector& WorldBall) const
{
    if (!bReady || Leg < 0 || Leg >= 2 || !Legs[Leg].bLanded) return false;
    WorldBall = GetComponentTransform().TransformPosition(LocatorPosition(Locators[Legs[Leg].Ball]));
    return true;
}
