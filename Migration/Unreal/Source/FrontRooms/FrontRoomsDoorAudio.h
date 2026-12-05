#pragma once

#include "FrontRoomsAudioBridge.h"

class UWorld;

enum class EFrontRoomsDoorCue : uint8
{
    Handle, OpenStarted, ShutStarted, Locked, Latched, StopLimit, Unlatch, Motion, Quiet
};

/** Observable action after procedural collision has accepted it. Speed is in degrees per second. */
struct FFrontRoomsDoorCue
{
    EFrontRoomsDoorCue Kind;
    FVector Position;
    bool bPlayerAction = false;
    bool bFast = false;
    bool bSteel = false;
    float AngularSpeed = 0.f;
    float Angle = 0.f;
    float DeltaSeconds = 0.f;
    bool bVestibuleNorth = false;
};

/** One owned hinge voice per live leaf. Authored one-shots still use the world event bridge. */
struct FFrontRoomsDoorAudio
{
    void Apply(UWorld* World, const FFrontRoomsDoorCue& Cue);
    bool IsMoving() const { return bMoving; }

private:
    void Sample(UWorld* World, const FFrontRoomsDoorCue& Cue);
    void Stop(bool bImmediate = false);
    FrontRoomsAudioBridge::FVoice Voice;
    float StillTime = 0.f;
    bool bMoving = false;
};
