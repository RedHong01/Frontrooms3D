#pragma once

#include "CoreMinimal.h"

/** A way through a wall beside the pursuer. World space, centimetres, on the floor. */
struct FFrontRoomsRelayOpening
{
    FVector Centre = FVector::ZeroVector;
    /** Unit vector across the wall. Either side will do, unless the way leads through here next. */
    FVector Through = FVector::ForwardVector;
    float HalfCm = 50.f;
    /** How far its leaf stands open. An opening without a leaf stands at 90. */
    float LeafDegrees = 90.f;
    bool bAhead = false;
};

/** The blows on a shut leaf. All times count from the moment the pursuer set to it. */
struct FFrontRoomsRelayBlows
{
    float Clock = 0.f;
    float BreakAt = 0.f;
    TOptional<float> Last;
    TOptional<float> Next;
    bool bLastWasFinal = false;
    bool bNextIsFinal = false;

    /** Struck of Count blows on a leaf that gives way after Seconds of the door's own clock, which stood at From. */
    static FFrontRoomsRelayBlows Read(int32 Struck, int32 Count, float Seconds, float From, float Clock);
};

/** What stands around the pursuer this frame. The pursuer's own steering and senses never read it. */
struct FFrontRoomsRelayStage
{
    TArray<FFrontRoomsRelayOpening, TInlineAllocator<8>> Openings;
    TOptional<FFrontRoomsRelayBlows> Blows;
    /** The lowest ceiling over the length of the body. */
    float CeilingCm = 290.f;
    /** Free floor ahead of the boots at the height of the hood, when something stands there. */
    TOptional<float> ClearAheadCm;
    /** Stopped dead, looking: the body keeps the heading and the place it has. */
    bool bFrozen = false;
    /** How far beside the pursuer the body is drawn, whichever way it faces. Only the scene behind the reception's glass asks for it. */
    FVector Aside = FVector::ZeroVector;
};

/** Where the drawn body stands and what the doorway asks of its pose. */
struct FFrontRoomsRelayCarried
{
    FTransform Root = FTransform::Identity;
    float DoorWeight = 0.f;
    float DoorTravelCm = 0.f;
    /** The height the body makes itself for: the room's, or less before a shut door in a high hall. */
    float CeilingCm = 290.f;
    /** The body itself is on the move, even when the pursuer stands. */
    bool bStepping = false;

    /** The opening beside the boots; boots, knees and arms stay between its jambs. */
    bool bInOpening = false;
    FVector Centre = FVector::ZeroVector;
    FVector Through = FVector::ForwardVector;
    float HalfCm = 50.f;

    /** The striking arm: its share, how far the fist is drawn back (0 is on the leaf), and the bow of the chest in degrees. */
    float HammerWeight = 0.f;
    float HammerBack = 0.f;
    float HammerLean = 0.f;
    float LowShare = 0.f;
    float TallShare = 0.f;
};

/**
 * Carries the drawn body. The pursuer itself snaps to its heading and walks a straight line through every
 * doorway, and its senses are measured from there. The body turns at a person's rate, lines itself up with
 * the opening, folds under the head of it and keeps off a shut leaf.
 */
class FFrontRoomsRelayCarriage
{
public:
    void Reset(const FTransform& Feet);
    const FFrontRoomsRelayCarried& Advance(const FTransform& Feet, const FFrontRoomsRelayStage& Stage, float DeltaSeconds);
    const FFrontRoomsRelayCarried& Read() const { return Carried; }

    static constexpr float TurnDegreesPerSecond = 360.f;
    /** Half the width the folded body needs. */
    static constexpr float FoldedHalfCm = 49.f;

private:
    struct FWay
    {
        bool bSet = false;
        FVector Centre = FVector::ZeroVector;
        FVector Through = FVector::ForwardVector;
        FVector Side = FVector::RightVector;
        float HalfCm = 50.f;
        float LeafDegrees = 90.f;
        bool bAhead = false;
        double Along = 0.;
        double Across = 0.;

        void Measure(const FVector& Feet);
    };

    FFrontRoomsRelayCarried Carried;
    /** The opening it is about to pass and the one it has just passed. */
    FWay Ahead;
    FWay Passed;
    FVector LastFeet = FVector::ZeroVector;
    FVector Pull = FVector::ZeroVector;
    FVector StandBackAlong = FVector::ForwardVector;
    float StandBackCm = 0.f;
    float WallBackCm = 0.f;
    float HeightCm = 0.f;
    float Yaw = 0.f;

    void FindWays(const FVector& Feet, const FVector& Facing, const FFrontRoomsRelayStage& Stage);
    void AdvanceBlows(const TOptional<FFrontRoomsRelayBlows>& Blows, float DeltaSeconds);
};
