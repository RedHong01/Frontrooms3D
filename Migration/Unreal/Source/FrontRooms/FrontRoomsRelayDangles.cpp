#include "FrontRoomsRelayDangles.h"

#include "FrontRoomsRelayPose.h"

namespace
{
    constexpr double Gravity = 981.;
    constexpr double LongestStep = 1. / 240.;
    constexpr float FadeSeconds = .3f;

    enum class ESide : uint8 { Chest, LeftHip, RightHip };

    // How long a part is, how soon it comes to rest, and how far it may swing away from the body and toward it.
    struct FKind
    {
        const TCHAR* Bone;
        double LengthCm;
        double Damping;
        double Outward;
        double Inward;
        ESide Side;
    };

    constexpr FKind Kinds[] = {
        {TEXT("cord_L"), 31., 2.2, 50., 12., ESide::Chest},
        {TEXT("cord_R"), 31., 2.2, 50., 12., ESide::Chest},
        {TEXT("keyring"), 6.3, 3.2, 62., 10., ESide::LeftHip},
        {TEXT("pouch"), 12.5, 7., 20., 3., ESide::RightHip},
    };
}

void FFrontRoomsRelayDangles::Bind(const FFrontRoomsRelayRig& Rig)
{
    Parts.Reset();
    Down = -Rig.BindReport.ModelUp;
    for (const FKind& Kind : Kinds)
    {
        const FName Name(Kind.Bone);
        const int32 Bone = Rig.Bones.IndexOfByPredicate([Name](const auto& Entry) { return Entry.Name == Name; });
        if (Bone == INDEX_NONE) continue;
        FPart& Part = Parts.AddDefaulted_GetRef();
        Part.Name = Name;
        Part.Bone = Bone;
        // An evenly heavy rod swings like a weight at two thirds of its length.
        Part.LengthCm = Kind.LengthCm * 2. / 3.;
        Part.Damping = Kind.Damping;
        Part.Outward = FMath::DegreesToRadians(Kind.Outward);
        Part.Inward = FMath::DegreesToRadians(Kind.Inward);
        Part.Body = Kind.Side == ESide::Chest ? -Rig.BindReport.ModelForward
            : Kind.Side == ESide::LeftHip ? -Rig.BindReport.ModelLeft : Rig.BindReport.ModelLeft;
    }
    Reset();
}

void FFrontRoomsRelayDangles::Reset()
{
    bHanging = false;
    Weight = 0.f;
    for (FPart& Part : Parts) Part.Swing = 0.f;
}

void FFrontRoomsRelayDangles::Jolt(FVector WorldVelocity)
{
    if (bHanging)
        for (FPart& Part : Parts) Part.Velocity += WorldVelocity;
}

void FFrontRoomsRelayDangles::Advance(FFrontRoomsRelayPoser& Body, const FTransform& Model, float Seconds, bool bSeen)
{
    Weight = FMath::Clamp(Weight + (bSeen ? Seconds : -Seconds) / FadeSeconds, 0.f, 1.f);
    if (Weight <= 0.f)
    {
        Reset();
        return;
    }
    const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Seconds / LongestStep), 1, 48);
    const double Step = Seconds / Steps;
    for (FPart& Part : Parts)
    {
        const FVector Pivot = Model.TransformPosition(Body.ReadBone(Part.Bone));
        const FVector Rest = Model.TransformVectorNoScale(Body.ReadTurn(Part.Bone).RotateVector(Down)).GetSafeNormal();
        if (!bHanging)
        {
            Part.Pivot = Pivot;
            Part.Rest = Part.Hangs = Rest;
            Part.Velocity = FVector::ZeroVector;
        }
        const FVector Inward = Model.TransformVectorNoScale(Part.Body);
        if (Step > 0.)
        {
            const FVector Carried = (Pivot - Part.Pivot) / Seconds;
            // A weight on a rod that falls toward where the pose has it. The body carries the other end along.
            FVector At = Part.Pivot + Part.Hangs * Part.LengthCm;
            for (int32 Index = 1; Index <= Steps; ++Index)
            {
                const double Share = double(Index) / Steps;
                const FVector End = FMath::Lerp(Part.Pivot, Pivot, Share);
                const FVector Fall = FMath::Lerp(Part.Rest, Rest, Share).GetSafeNormal();
                Part.Velocity += (Fall * Gravity - (Part.Velocity - Carried) * Part.Damping) * Step;
                At += Part.Velocity * Step;
                FVector Hangs = (At - End).GetSafeNormal(UE_SMALL_NUMBER, Fall);
                FVector Bare = Part.Velocity - Carried;

                const double Straight = FMath::Clamp(Hangs | Fall, -1., 1.);
                const FVector Aside = (Hangs - Fall * Straight).GetSafeNormal();
                const double Limit = FMath::Lerp(Part.Outward, Part.Inward, FMath::Clamp(Aside | Inward, 0., 1.));
                if (FMath::Acos(Straight) > Limit)
                {
                    // It meets the body, or the end of its loop, and falls back a little.
                    Hangs = Fall * FMath::Cos(Limit) + Aside * FMath::Sin(Limit);
                    const FVector Away = Aside * FMath::Cos(Limit) - Fall * FMath::Sin(Limit);
                    if (const double Out = Bare | Away; Out > 0.) Bare -= Away * (1.25 * Out);
                }
                At = End + Hangs * Part.LengthCm;
                Part.Velocity = Carried + Bare - Hangs * (Bare | Hangs);
                Part.Hangs = Hangs;
            }
        }
        Part.Pivot = Pivot;
        Part.Rest = Rest;

        const FQuat Swing = FQuat::FindBetweenNormals(Model.InverseTransformVectorNoScale(Rest),
            Model.InverseTransformVectorNoScale(Part.Hangs));
        Part.Swing = static_cast<float>(FMath::RadiansToDegrees(Swing.GetAngle())) * Weight;
        Body.TurnLeaf(Part.Bone, FQuat::Slerp(FQuat::Identity, Swing, Weight));
    }
    bHanging = true;
}
