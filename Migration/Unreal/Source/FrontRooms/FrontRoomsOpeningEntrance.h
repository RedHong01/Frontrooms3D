#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

struct FFrontRoomsOpeningEntrance
{
    // FrontRoomsRoomStream's terminal double-door opening in centimetres.
    static constexpr double Width = 240.0;
    static constexpr double Head = 266.0;

    bool Build(AActor& Owner, USceneComponent& Root, FVector Centre, bool bTerminal = true);
    void PoseStreamDoor(float InProgress, float Swing);
    void Update(FVector LocalFeet, float DeltaSeconds);
    void Destroy(AActor& Owner);
    bool AreMeshProxiesReady() const;
    bool IsPassable() const { return Progress >= 0.57f; }
    bool HasStartedOpening() const { return bOpening; }
    bool IsLightGateOpen() const { return Progress > 0.f || (bOpening && !bSealing); }
    bool IsSealed() const { return bSealing && Progress <= 0; }

#if WITH_DEV_AUTOMATION_TESTS
    DECLARE_MULTICAST_DELEGATE_FiveParams(FOnTerminalPlayback, const AActor&, const TCHAR*, int32, FVector, bool);
    static FOnTerminalPlayback& TerminalPlaybackForTest();
#endif

private:
    struct FLeafMotion
    {
        float PreviousAngle = 0.f;
        float StillSeconds = 0.f;
        bool bMoving = false;
        bool bClosing = false;
    };

    void UpdateTerminalAudio(float DeltaSeconds);

    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    TWeakObjectPtr<USceneComponent> Hinge[2];
    TWeakObjectPtr<UStaticMeshComponent> LeafMeshes[2];
    FLeafMotion LeafMotion[2];
    FVector Centre = FVector::ZeroVector;
    FVector PreviousFeet = FVector::ZeroVector;
    int32 ExpectedMeshCount = 3; // The casing and two renderable leaves.
    float Progress = 0;
    bool bHasPrevious = false;
    bool bOpening = false;
    bool bSealing = false;
    bool bTerminalDoor = false;
    bool bLockPlayed = false;
};
