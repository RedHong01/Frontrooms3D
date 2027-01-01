#pragma once

#include "FrontRoomsAudioBridge.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsRelaySafeDoor.hpp"
#include "../../../UnrealCore/FrontRoomsRelayAudioTiming.hpp"
#include "FrontRoomsRelayAudio.generated.h"

/** Snapshot of the live rig, player and acoustic path. Distances and opening costs from the path are in metres. */
struct FFrontRoomsRelayAudioFrame
{
    FVector Feet = FVector::ZeroVector;
    FVector PlayerEye = FVector::ZeroVector;
    float SpeedCm = 0.0f;
    TOptional<float> PathDistance;
    float PathOpeningCost = TNumericLimits<float>::Max();
    float SightOpeningCost = 0.0f;
    float SanctuaryOpeningCost = 0.0f;
    float SanctuaryWallMuffle = 0.0f;
    float Dampness = 0.4f;
    float Stamina = 1.0f;
    int32 WarnStage = 0;
    int32 Zone = 1;
    bool bReleased = false;
    bool bSeen = false;
    bool bSafeDoorBeat = false;
    bool bSafe = false;
    bool bPeek = false;
    bool bLockedOn = false;
    bool bChasing = false;
    bool bChaseGait = false;
    bool bWinded = false;
    bool bInspectFrozen = false;
    bool bRunLive = true;
    /** Not out, but walking the hall behind the reception's glass: only its steps are heard, through the pane. */
    bool bBehindGlass = false;
};

UCLASS()
class FRONTROOMS_API UFrontRoomsRelayAudioSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static void UpdateRelay(UWorld* World, const FFrontRoomsRelayAudioFrame& Frame, float Seconds);
    static void FootPlanted(UWorld* World, FVector FootWorld);
    static void AlmostSeen(UWorld* World, FVector Feet);
    static void StoppedAtSafeDoor(UWorld* World, FVector Feet);
    static void Acquired(UWorld* World, FVector PlayerEye, bool bReacquired);
    /** The alarm panel in the ceiling over the player ticks: the stair key was taken. */
    static void PanelClicks(UWorld* World, FVector PlayerEye);
    static void WindowStep(UWorld* World, FVector Crossing);
    static void DoorBlow(UWorld* World, FVector Position, float Damage, int32 Stage, bool bSteel, bool bCrackOnThisBeat);
    static void DoorBroke(UWorld* World, FVector Position);
    static void Caught(UWorld* World);
    static void Reset(UWorld* World);

    void OnWorldEndPlay(UWorld& World) override;
    void Deinitialize() override;

protected:
    bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    FFrontRoomsRelayAudioFrame LastFrame;
    FrontRoomsAudioBridge::FVoice Hum;
    FrontRoomsAudioBridge::FVoice Breath;
    FrontRoomsAudioBridge::FVoice Heartbeat;
    frontrooms::migration::relay::DoorBreakContact BreakContact;
    FVector BreakContactPosition = FVector::ZeroVector;
    float Gain = 0.0f;
    float Muffle = 0.0f;
    float HumGain = 0.0f;
    float HumMuffle = 0.0f;
    float Tension = 0.0f;
    float SinceChase = 3.0f;
    int32 LastZone = INDEX_NONE;
    bool bAudible = false;
    bool bCaught = false;

    static UFrontRoomsRelayAudioSubsystem* Get(UWorld* World);
    void UpdateHearing(const FFrontRoomsRelayAudioFrame& Frame, float Seconds);
    void UpdateSubjective(const FFrontRoomsRelayAudioFrame& Frame, float Seconds);
    void PlayFoot(FVector Position, frontrooms::migration::relay::FootCue Cue);
    void StopLocal();
};
