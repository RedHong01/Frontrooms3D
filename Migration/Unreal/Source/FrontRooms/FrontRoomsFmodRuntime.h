#pragma once

#include "CoreMinimal.h"

class UWorld;

/** Win64 Studio adapter for the pinned, separately shipped FMOD runtime. Call from the game thread. */
namespace FrontRoomsFmodRuntime
{
    struct FVoice
    {
        uint64 Id = 0;
        bool IsSet() const { return Id != 0; }
        void Reset() { Id = 0; }
    };

    /** Unreal coordinates (centimetres and centimetres per second). */
    struct FEmitter
    {
        FVector Position = FVector::ZeroVector;
        FQuat Rotation = FQuat::Identity;
        FVector Velocity = FVector::ZeroVector;
    };

    struct FParameter
    {
        FName Name;
        float Value = 0.0f;
        bool bIgnoreSeekSpeed = false;
    };

    struct FPlayOptions
    {
        TOptional<FEmitter> Emitter;
        TConstArrayView<FParameter> Parameters;
        float Volume = 1.0f;
    };

    struct FEventInfo
    {
        bool bSpatial = false;
        bool bOneShot = false;
    };

    FRONTROOMS_API const TCHAR* ResolveEvent(const TCHAR* Name);
    FRONTROOMS_API bool Emit(UWorld* World, const TCHAR* Name, const FPlayOptions& Options = {});
    FRONTROOMS_API FVoice StartVoice(UWorld* World, const TCHAR* Name, const FPlayOptions& Options = {});
    FRONTROOMS_API bool IsVoicePlaying(FVoice Voice);
    FRONTROOMS_API TOptional<float> GetVoiceTimelineSeconds(FVoice Voice);
    FRONTROOMS_API bool SetVoiceEmitter(FVoice Voice, const FEmitter& Emitter);
    FRONTROOMS_API bool SetVoiceParameter(FVoice Voice, const FParameter& Parameter);
    FRONTROOMS_API bool SetVoiceVolume(FVoice Voice, float Volume);
    FRONTROOMS_API bool SetVoiceDistances(FVoice Voice, float MinMetres, float MaxMetres);
    FRONTROOMS_API bool SetVoicePaused(FVoice Voice, bool bPaused);
    FRONTROOMS_API bool KeyOffVoice(FVoice Voice);
    FRONTROOMS_API bool StopVoice(FVoice& Voice, bool bImmediate = false);

    FRONTROOMS_API bool InspectEvent(const TCHAR* Name, FEventInfo& OutInfo);
    FRONTROOMS_API bool SetListener(UWorld* World, const FEmitter& Listener, TOptional<FVector> AttenuationPosition = {});
    FRONTROOMS_API bool SetGlobalParameter(UWorld* World, const FParameter& Parameter);
    FRONTROOMS_API bool SetBusPaused(UWorld* World, const TCHAR* BusPath, bool bPaused);
    FRONTROOMS_API bool SetBusVolume(UWorld* World, const TCHAR* BusPath, float Volume);
    FRONTROOMS_API bool StopBusEvents(UWorld* World, const TCHAR* BusPath, bool bImmediate = true);
#if PLATFORM_WINDOWS && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    bool ReadBusMixForTest(UWorld& World, const TCHAR* BusPath, bool& bPaused, float& Volume);

    struct FScreenVoiceProbe
    {
        uint64 Id = 0;
        FVector Emitter = FVector::ZeroVector;
        float Volume = 0.f;
        float GainDb = 0.f;
        float CutoffHz = 0.f;
        float MinMetres = -1.f;
        float MaxMetres = -1.f;
        int32 TimelineMilliseconds = 0;
        bool bPlaying = false;
        bool bPaused = false;
    };

    bool ReadScreenVoicesForTest(UWorld& World, const TCHAR* EventPath, TArray<FScreenVoiceProbe>& Result);
#endif
}
