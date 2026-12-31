#pragma once

#include "CoreMinimal.h"

class FFrontRoomsRelayPoser;
struct FFrontRoomsRelayRig;

/**
 * The hood cords, the key ring and the pouch. Each swings on its own bone, a pendulum around where the authored pose has
 * it, by the way the body carries it along.
 */
class FFrontRoomsRelayDangles
{
public:
    void Bind(const FFrontRoomsRelayRig& Rig);
    /** The body was put somewhere else, rather than walked there: everything hangs still. */
    void Reset();
    /** A blow or a footfall runs through the body. The speed it gives the parts, in centimetres a second. */
    void Jolt(FVector WorldVelocity);
    /** Swings the parts and turns their bones in Body. Nobody near enough to see it leaves them where the pose has them. */
    void Advance(FFrontRoomsRelayPoser& Body, const FTransform& Model, float Seconds, bool bSeen);

    int32 Num() const { return Parts.Num(); }
    FName ReadBone(int32 Part) const { return Parts[Part].Name; }
    /** How far a part hangs from where the pose has it, in degrees. */
    float ReadSwing(int32 Part) const { return Parts[Part].Swing; }

private:
    struct FPart
    {
        FName Name;
        int32 Bone = INDEX_NONE;
        double LengthCm = 1.;
        double Damping = 1.;
        double Outward = 0.;
        double Inward = 0.;
        /** Toward the body, in the frame of the mesh. */
        FVector Body = FVector::ZeroVector;

        FVector Pivot = FVector::ZeroVector;
        FVector Rest = FVector::ZeroVector;
        FVector Hangs = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        float Swing = 0.f;
    };

    TArray<FPart, TInlineAllocator<4>> Parts;
    FVector Down = -FVector::UpVector;
    float Weight = 0.f;
    bool bHanging = false;
};
