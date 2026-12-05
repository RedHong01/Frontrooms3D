#include "FrontRoomsDoorAudio.h"

namespace
{
    constexpr float VelocityFull = 320.f;
    constexpr float OpenLimit = 95.f;

    void Impact(UWorld* World, const TCHAR* Event, const FFrontRoomsDoorCue& Cue)
    {
        const FrontRoomsAudioBridge::FParameter Value{ FName(TEXT("Impact")), FMath::Clamp(Cue.AngularSpeed / VelocityFull, 0.f, 1.f) };
        FrontRoomsAudioBridge::EmitAt(World, Event, Cue.Position, MakeArrayView(&Value, 1));
    }
}

void FFrontRoomsDoorAudio::Apply(UWorld* World, const FFrontRoomsDoorCue& Cue)
{
    if (Cue.bVestibuleNorth)
    {
        const FVector Handle = Cue.Position + FVector::UpVector * 100.f;
        switch (Cue.Kind)
        {
        case EFrontRoomsDoorCue::OpenStarted:
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/NorthOpen"), Handle);
            break;
        case EFrontRoomsDoorCue::ShutStarted:
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/ExitCloser"), Handle);
            break;
        case EFrontRoomsDoorCue::Latched:
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/ExitClose"), Cue.Position);
            break;
        default:
            break;
        }
        return;
    }
    switch (Cue.Kind)
    {
    case EFrontRoomsDoorCue::Handle:
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/Handle"), Cue.Position);
        break;
    case EFrontRoomsDoorCue::OpenStarted:
    case EFrontRoomsDoorCue::ShutStarted:
        if (Cue.bFast)
            FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/FastSwing"), Cue.Position + FVector::UpVector * 100.f);
        break;
    case EFrontRoomsDoorCue::Locked:
        FrontRoomsAudioBridge::EmitAt(World, Cue.bSteel ? TEXT("event:/Mechanism/Door/ExitChainTug") :
            TEXT("event:/Mechanism/Door/Locked"), Cue.Position);
        break;
    case EFrontRoomsDoorCue::Unlatch:
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/Unlatch"), Cue.Position);
        break;
    case EFrontRoomsDoorCue::Latched:
        Impact(World, Cue.bSteel ? TEXT("event:/Mechanism/Door/ExitClose") :
            !Cue.bPlayerAction ? TEXT("event:/Mechanism/Door/LatchStrike") :
            Cue.bFast ? TEXT("event:/Mechanism/Door/SlamBang") : TEXT("event:/Mechanism/Door/EaseClick"), Cue);
        break;
    case EFrontRoomsDoorCue::StopLimit:
        Impact(World, TEXT("event:/Mechanism/Door/StopLimit"), Cue);
        break;
    case EFrontRoomsDoorCue::Motion:
        Sample(World, Cue);
        break;
    case EFrontRoomsDoorCue::Quiet:
        Stop();
        break;
    }
}

void FFrontRoomsDoorAudio::Sample(UWorld* World, const FFrontRoomsDoorCue& Cue)
{
    if (Cue.AngularSpeed > (bMoving ? 2.f : 6.f))
    {
        StillTime = 0.f;
        const FrontRoomsAudioBridge::FEmitter Emitter{ Cue.Position };
        const FrontRoomsAudioBridge::FParameter Parameters[] = {
            { FName(TEXT("AngularVelocity")), FMath::Clamp(Cue.AngularSpeed / VelocityFull, 0.f, 1.f) },
            { FName(TEXT("Openness")), FMath::Clamp(Cue.Angle / OpenLimit, 0.f, 1.f) }
        };
        if (!bMoving)
        {
            FrontRoomsAudioBridge::FPlayOptions Options;
            Options.Emitter = Emitter;
            Options.Parameters = MakeArrayView(Parameters);
            Voice = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Mechanism/Door/Swing"), Options);
            bMoving = true;
        }
        else if (Voice.IsSet())
        {
            FrontRoomsAudioBridge::SetVoiceEmitter(Voice, Emitter);
            for (const auto& Parameter : Parameters) FrontRoomsAudioBridge::SetVoiceParameter(Voice, Parameter);
        }
    }
    else if (bMoving && (StillTime += Cue.DeltaSeconds) > .05f)
    {
        Stop();
    }
}

void FFrontRoomsDoorAudio::Stop(bool bImmediate)
{
    FrontRoomsAudioBridge::StopVoice(Voice, bImmediate);
    bMoving = false;
    StillTime = 0.f;
}
