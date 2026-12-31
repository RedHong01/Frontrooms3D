#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRelayBody.h"

#if !UE_BUILD_SHIPPING

/**
 * Walks one body through one doorway the way the maze walks its pursuer: on straight legs, a hand's breadth past the
 * wall, turning on the spot, and hammering when the leaf is shut. The tests measure it and the film command shows it.
 */
struct FFrontRoomsRelayRehearsal
{
    /** On the floor in the middle of the opening. X points through the wall, the way the pursuer goes. */
    FTransform Doorway = FTransform::Identity;
    float CeilingCm = 290.f;
    float HalfCm = 50.f;
    bool bRunning = true;
    /** The same way with left and right exchanged. The folded body is not alike on both sides. */
    bool bMirrored = false;
    /** How far the leaf stands open. The caller moves it. */
    float LeafDegrees = 90.f;

    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<UFrontRoomsRelayBodyComponent> Body;
    /** What the last step gave the body, and what it did to the leaf. */
    FFrontRoomsRelayBodyInput Input;
    TOptional<int32> Blow;
    bool bBroke = false;
    float Seconds = 0.f;

    static constexpr float WalkSpeedCm = 260.f;
    static constexpr float RunSpeedCm = 520.f;
    static constexpr float BreakSeconds = 2.5f;
    static constexpr int32 BlowCount = 5;
    static constexpr float DoorStopCm = 45.f;
    static constexpr float PastWallCm = 35.f;

    bool Spawn(UWorld& World, FString& Error);
    void Destroy();
    /** straight, side, zig, back, break or turn. */
    bool Begin(const FString& Scene);
    /** False once the walk is over. */
    bool Step(float DeltaSeconds, bool bStage = true);
    FVector ReadFeet() const { return FVector(Feet, 0.); }

private:
    TArray<FVector2D> Way;
    int32 Next = 0;
    FVector2D Feet = FVector2D::ZeroVector;
    float Heading = 0.f;
    float DoorClock = -1.f;
    float StandSeconds = 0.f;
    int32 Struck = 0;
    bool bShut = false;
    bool bGone = false;
};

#endif
