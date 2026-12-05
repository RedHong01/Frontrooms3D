#pragma once

#include "FrontRoomsFmodRuntime.h"

class UWorld;

/** Native playback of the authored Studio events, with the existing SoundWave seam for legacy one-shots. */
namespace FrontRoomsAudioBridge
{
    using FrontRoomsFmodRuntime::FEmitter;
    using FrontRoomsFmodRuntime::FEventInfo;
    using FrontRoomsFmodRuntime::FParameter;
    using FrontRoomsFmodRuntime::FPlayOptions;
    using FrontRoomsFmodRuntime::FVoice;
    using FrontRoomsFmodRuntime::InspectEvent;
    using FrontRoomsFmodRuntime::GetVoiceTimelineSeconds;
    using FrontRoomsFmodRuntime::IsVoicePlaying;
    using FrontRoomsFmodRuntime::KeyOffVoice;
    using FrontRoomsFmodRuntime::SetBusPaused;
    using FrontRoomsFmodRuntime::SetBusVolume;
    using FrontRoomsFmodRuntime::SetGlobalParameter;
    using FrontRoomsFmodRuntime::SetListener;
    using FrontRoomsFmodRuntime::SetVoiceEmitter;
    using FrontRoomsFmodRuntime::SetVoiceParameter;
    using FrontRoomsFmodRuntime::SetVoicePaused;
    using FrontRoomsFmodRuntime::SetVoiceVolume;
    using FrontRoomsFmodRuntime::SetVoiceDistances;
    using FrontRoomsFmodRuntime::StartVoice;
    using FrontRoomsFmodRuntime::StopBusEvents;
    using FrontRoomsFmodRuntime::StopVoice;

    FRONTROOMS_API void Emit(UWorld* World, const TCHAR* EventName);
    FRONTROOMS_API bool EmitEvent(UWorld* World, const TCHAR* EventName, const FPlayOptions& Options = {});
    FRONTROOMS_API bool EmitAt(UWorld* World, const TCHAR* EventName, FVector Position,
        TConstArrayView<FParameter> Parameters = {});
}
