#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCaptions.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsAudioBridge, Log, All);

namespace
{
    void CaptionOneShot(UWorld* World, const TCHAR* Name, const FrontRoomsFmodRuntime::FPlayOptions& Options)
    {
        // Distances are the listener gates from the Unity sound director, converted to centimetres.
        struct FCue { const TCHAR* Event; const TCHAR* Text; float Range; float Duration; bool bSpatial; };
        static const FCue Cues[] = {
            {TEXT("event:/Mechanism/Window/Crack"), TEXT("[GLASS CRACKS]"), 2200.f, 2.5f, true},
            {TEXT("event:/Mechanism/Window/Shatter"), TEXT("[GLASS SHATTERS]"), 5000.f, 2.5f, true},
            {TEXT("event:/Mechanism/Window/SashGive"), TEXT("[SASH SLIDES UP]"), 1600.f, 2.5f, true},
            {TEXT("event:/Mechanism/Alarm/FoilBell"), TEXT("[WINDOW ALARM]"), 4000.f, 2.5f, true},
            {TEXT("event:/Mechanism/Door/Blow"), TEXT("[DOOR BLOWS]"), 3600.f, 2.5f, true},
            {TEXT("event:/Mechanism/Door/Break"), TEXT("[DOOR BREAKS]"), 4000.f, 2.5f, true},
            {TEXT("event:/Relay/LockOn"), TEXT("[ALARM CHIME: YOU ARE SEEN]"), 0.f, 2.f, false},
            {TEXT("event:/Relay/LockOnShort"), TEXT("[ALARM CHIME: YOU ARE SEEN]"), 0.f, 2.f, false},
            {TEXT("event:/Relay/Clicks"), TEXT("[ALARM PANEL CLICKS]"), 0.f, 2.f, false},
            {TEXT("event:/Phone/Dock"), TEXT("[CRADLE CLICKS]"), 0.f, 2.5f, true},
            {TEXT("event:/Phone/LowBattery"), TEXT("[LOW-BATTERY TONE]"), 0.f, 2.5f, false},
            {TEXT("event:/Ambience/FarDoorSlam"), TEXT("[FAR DOOR SLAMS]"), 0.f, 2.5f, false},
            {TEXT("event:/Screen/PowerOff"), TEXT("[TV SWITCHES OFF]"), 0.f, 2.f, true}
        };
        const TCHAR* Resolved = FrontRoomsFmodRuntime::ResolveEvent(Name);
        if (!Resolved) return;
        for (const FCue& Cue : Cues)
        {
            if (FCString::Stricmp(Resolved, Cue.Event) != 0) continue;
            if (!Cue.bSpatial) FrontRoomsCaptions::Post(World, Cue.Text, {}, Cue.Duration);
            else if (Options.Emitter) FrontRoomsCaptions::Post(World, Cue.Text, Options.Emitter->Position, Cue.Duration, Cue.Range);
            return;
        }
    }

    const TCHAR* SoundPathForEvent(const TCHAR* EventName)
    {
        if (!EventName) return nullptr;
        if (FCString::Stricmp(EventName, TEXT("door.open")) == 0)
            return TEXT("/Game/FrontRooms/Audio/FMOD/Door/door_stream_swing_01/door_stream_swing_01.door_stream_swing_01");
        if (FCString::Stricmp(EventName, TEXT("door.close")) == 0)
            return TEXT("/Game/FrontRooms/Audio/FMOD/Door/door_latch_soft_01/door_latch_soft_01.door_latch_soft_01");
        if (FCString::Stricmp(EventName, TEXT("key.pickup")) == 0)
            return TEXT("/Game/FrontRooms/Audio/FMOD/Foley/plr_key_pickup_01/plr_key_pickup_01.plr_key_pickup_01");
        if (FCString::Stricmp(EventName, TEXT("run.begin")) == 0)
            return TEXT("/Game/FrontRooms/Audio/FMOD/Ambience/amb_air_hall_loop/amb_air_hall_loop.amb_air_hall_loop");
        if (FCString::Stricmp(EventName, TEXT("relay.caught")) == 0)
            return TEXT("/Game/FrontRooms/Audio/FMOD/Relay/rly_step_carpet_walk_body_01/rly_step_carpet_walk_body_01.rly_step_carpet_walk_body_01");
        return nullptr;
    }
}

namespace FrontRoomsAudioBridge
{
    void Emit(UWorld* World, const TCHAR* EventName)
    {
        UE_LOG(LogFrontRoomsAudioBridge, Display, TEXT("FrontRooms audio event: %s (world=%s)"),
            EventName ? EventName : TEXT("<none>"), World ? *World->GetName() : TEXT("<none>"));
        EmitEvent(World, EventName);
    }

    bool EmitEvent(UWorld* World, const TCHAR* EventName, const FPlayOptions& Options)
    {
        if (!IsInGameThread() || !World || !FMath::IsFinite(Options.Volume) || Options.Volume < 0.0f) return false;
        if (FrontRoomsFmodRuntime::Emit(World, EventName, Options))
        {
            CaptionOneShot(World, EventName, Options);
            return true;
        }
        const TCHAR* SoundPath = SoundPathForEvent(EventName);
        if (!SoundPath) return false;

        auto* Sound = Cast<USoundBase>(StaticLoadObject(USoundBase::StaticClass(), nullptr, SoundPath, nullptr, LOAD_NoWarn));
        if (!Sound)
        {
            UE_LOG(LogFrontRoomsAudioBridge, Verbose, TEXT("Legacy audio asset unavailable: %s"), SoundPath);
            return false;
        }

        if (Options.Emitter.IsSet())
            UGameplayStatics::PlaySoundAtLocation(World, Sound, Options.Emitter->Position,
                Options.Emitter->Rotation.Rotator(), Options.Volume);
        else UGameplayStatics::PlaySound2D(World, Sound, Options.Volume);
        UE_LOG(LogFrontRoomsAudioBridge, Verbose, TEXT("FrontRooms native audio playback: %s"), SoundPath);
        return true;
    }

    bool EmitAt(UWorld* World, const TCHAR* EventName, FVector Position, TConstArrayView<FParameter> Parameters)
    {
        FPlayOptions Options;
        Options.Emitter = FEmitter{ Position };
        Options.Parameters = Parameters;
        return EmitEvent(World, EventName, Options);
    }
}
