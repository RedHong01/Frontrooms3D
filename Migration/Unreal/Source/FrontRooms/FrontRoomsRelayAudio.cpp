#include "FrontRoomsRelayAudio.h"
#include "FrontRoomsCaptions.h"
#include "../../../UnrealCore/FrontRoomsRelayAcoustics.hpp"

#include "Engine/World.h"
#include "FrontRoomsEnvironmentAudio.h"

namespace
{
    constexpr float NearBand = 18.0f;
    constexpr float FarBand = 24.0f;
    constexpr float GainFloor = 0.55f;
    constexpr float ChaseFade = 3.0f;

    float MuffleFromOpening(float Cost)
    {
        if (!FMath::IsFinite(Cost)) return 0.85f;
        if (Cost <= 0.0f) return 0.0f;
        if (Cost <= 4.0f) return 0.3f * Cost / 4.0f;
        if (Cost <= 9.0f) return 0.3f + 0.25f * (Cost - 4.0f) / 5.0f;
        return FMath::Min(0.85f, 0.55f + 0.3f * (Cost - 9.0f) / 9.0f);
    }
}

UFrontRoomsRelayAudioSubsystem* UFrontRoomsRelayAudioSubsystem::Get(UWorld* World)
{
    return World ? World->GetSubsystem<UFrontRoomsRelayAudioSubsystem>() : nullptr;
}

bool UFrontRoomsRelayAudioSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

void UFrontRoomsRelayAudioSubsystem::UpdateRelay(UWorld* World, const FFrontRoomsRelayAudioFrame& Frame, float Seconds)
{
    auto* Audio = Get(World);
    if (!Audio || Audio->bCaught || !FMath::IsFinite(Seconds) || Seconds <= 0.0f) return;
    Audio->LastFrame = Frame;
    if (!Frame.bRunLive)
    {
        Audio->StopLocal();
        return;
    }
    if (Audio->BreakContact.Take(World->GetTimeSeconds()))
    {
        const FrontRoomsAudioBridge::FParameter Impact{ FName(TEXT("Impact")), 1.0f };
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/StopLimit"), Audio->BreakContactPosition,
            MakeArrayView(&Impact, 1));
    }
    Audio->UpdateHearing(Frame, Seconds);
    if (!Frame.bInspectFrozen) Audio->UpdateSubjective(Frame, Seconds);
}

void UFrontRoomsRelayAudioSubsystem::UpdateHearing(const FFrontRoomsRelayAudioFrame& Frame, float Seconds)
{
    if (Frame.bBehindGlass && !Frame.bReleased)
    {
        const float Away = static_cast<float>(FVector::Distance(Frame.PlayerEye, Frame.Feet) * 0.01);
        bAudible = true;
        Gain = Away <= NearBand ? GainFloor + (1.0f - GainFloor) * (1.0f - Away / NearBand) : GainFloor * NearBand / Away;
        Muffle = FMath::Max(MuffleFromOpening(frontrooms::migration::relay::ShutOpening), 0.5f * FMath::Clamp((Away - 3.0f) / 21.0f, 0.0f, 1.0f));
        FrontRoomsAudioBridge::StopVoice(Hum, true);
        return;
    }
    bAudible = Frame.bReleased && (Frame.WarnStage >= 2 || Frame.bSeen || Frame.bSafeDoorBeat);
    if (!bAudible)
    {
        Gain = 0.0f;
        FrontRoomsAudioBridge::StopVoice(Hum, !Frame.bReleased);
        return;
    }

    const float Straight = static_cast<float>(FVector::Distance(Frame.PlayerEye, Frame.Feet) * 0.01);
    const float Reported = Frame.PathDistance.Get(Straight);
    const float Distance = FMath::IsFinite(Reported) ? FMath::Max(0.0f, Reported) : Straight;
    if (Distance <= NearBand) Gain = GainFloor + (1.0f - GainFloor) * (1.0f - Distance / NearBand);
    else if (Frame.bSeen) Gain = GainFloor * NearBand / Distance;
    else Gain = GainFloor * FMath::Clamp(1.0f - (Distance - NearBand) / (FarBand - NearBand), 0.0f, 1.0f);

    float Openings = MuffleFromOpening(Frame.PathOpeningCost);
    if (Frame.bSeen) Openings = MuffleFromOpening(Frame.SightOpeningCost);
    else if (Frame.bSafe)
        Openings = FMath::Max(MuffleFromOpening(Frame.SanctuaryOpeningCost), FMath::Clamp(Frame.SanctuaryWallMuffle, 0.0f, 0.85f));
    if (Frame.bPeek) Openings = FMath::Max(0.0f, Openings - 0.15f);
    Muffle = FMath::Max(Openings, 0.5f * FMath::Clamp((Distance - 3.0f) / 21.0f, 0.0f, 1.0f));

    if (Frame.bSafe)
    {
        FrontRoomsAudioBridge::StopVoice(Hum);
        return;
    }
    const FrontRoomsAudioBridge::FEmitter Emitter{ Frame.Feet + FVector::UpVector * 120.0 };
    if (FrontRoomsAudioBridge::IsVoicePlaying(Hum))
    {
        HumGain = FMath::FInterpConstantTo(HumGain, Gain, Seconds, 1.5f);
        HumMuffle = FMath::FInterpConstantTo(HumMuffle, Muffle, Seconds, 2.0f);
        FrontRoomsAudioBridge::SetVoiceEmitter(Hum, Emitter);
        FrontRoomsAudioBridge::SetVoiceParameter(Hum, { FName(TEXT("PathGain")), HumGain });
        FrontRoomsAudioBridge::SetVoiceParameter(Hum, { FName(TEXT("Occlusion")), HumMuffle });
        return;
    }

    HumGain = Gain;
    HumMuffle = Muffle;
    const FrontRoomsAudioBridge::FParameter Parameters[] = {
        { FName(TEXT("PathGain")), HumGain },
        { FName(TEXT("Occlusion")), HumMuffle },
    };
    FrontRoomsAudioBridge::FPlayOptions Options;
    Options.Emitter = Emitter;
    Options.Parameters = MakeArrayView(Parameters);
    Hum = FrontRoomsAudioBridge::StartVoice(GetWorld(), TEXT("event:/Relay/Hum"), Options);
    if (Hum.IsSet()) FrontRoomsCaptions::Post(GetWorld(), TEXT("[LOW HUM]"), Frame.Feet, 3.f);
}

void UFrontRoomsRelayAudioSubsystem::UpdateSubjective(const FFrontRoomsRelayAudioFrame& Frame, float Seconds)
{
    UWorld* World = GetWorld();
    float Target = 0.05f;
    if (Frame.bReleased && !Frame.bSafe)
    {
        if (Frame.bLockedOn) Target = 1.0f;
        else if (Frame.WarnStage >= 2) Target = 0.4f;
        else if (Frame.WarnStage == 1) Target = 0.2f;
    }
    Tension = FMath::FInterpConstantTo(Tension, Target, Seconds, Target > Tension ? 1.0f : 0.25f);
    FrontRoomsAudioBridge::SetGlobalParameter(World, { FName(TEXT("Tension")), Tension });
    if (Frame.Zone != LastZone &&
        FrontRoomsAudioBridge::SetGlobalParameter(World, { FName(TEXT("Zone")), static_cast<float>(Frame.Zone) }))
        LastZone = Frame.Zone;

    SinceChase = Frame.bReleased && Frame.bChasing ? 0.0f : FMath::Min(ChaseFade, SinceChase + Seconds);
    const float Stamina = FMath::Clamp(Frame.Stamina, 0.0f, 1.0f);
    const float Chase = 1.0f - SinceChase / ChaseFade;
    const float Exertion = Frame.bWinded ? 0.5f : 0.4f * FMath::Clamp(1.0f - Stamina / 0.25f, 0.0f, 1.0f);
    if (!FrontRoomsAudioBridge::IsVoicePlaying(Breath))
        Breath = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Subjective/Breath"));
    if (!FrontRoomsAudioBridge::IsVoicePlaying(Heartbeat))
        Heartbeat = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Subjective/Heartbeat"));
    FrontRoomsAudioBridge::SetVoiceParameter(Breath, { FName(TEXT("Stamina")), Stamina });
    FrontRoomsAudioBridge::SetVoiceParameter(Heartbeat, { FName(TEXT("Arousal")), FMath::Max(Chase, Exertion) });
}

void UFrontRoomsRelayAudioSubsystem::PlayFoot(FVector Position, frontrooms::migration::relay::FootCue Cue)
{
    using namespace frontrooms::migration::relay;
    if (bCaught || !LastFrame.bRunLive || !(LastFrame.bReleased || LastFrame.bBehindGlass) || !bAudible || Gain <= 0.001f) return;
    const float Gait = Cue != FootCue::Step ? 2.0f : LastFrame.bChaseGait ? 1.0f : LastFrame.SpeedCm < 120.0f ? 2.0f : 0.0f;
    const FrontRoomsAudioBridge::FParameter Parameters[] = {
        { FName(TEXT("RelayGait")), Gait },
        { FName(TEXT("Occlusion")), Muffle },
        { FName(TEXT("Dampness")), FMath::Clamp(LastFrame.Dampness, 0.0f, 1.0f) },
        { FName(TEXT("PathGain")), Gain },
    };
    const bool bEmitted = FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Relay/Footstep"), Position, MakeArrayView(Parameters));
    switch (HeardFootCaption(Cue, bEmitted, Muffle))
    {
        case FootCaption::HeavySteps:
            FrontRoomsCaptions::Post(GetWorld(), TEXT("[HEAVY STEPS]"), Position, 1.2f);
            break;
        case FootCaption::MuffledHeavySteps:
            FrontRoomsCaptions::Post(GetWorld(), TEXT("[MUFFLED HEAVY STEPS]"), Position, 1.2f);
            break;
        case FootCaption::StopsAndTurns:
            FrontRoomsCaptions::Post(GetWorld(), TEXT("[IT STOPS AND TURNS]"), Position);
            break;
        case FootCaption::None:
            break;
    }
}

void UFrontRoomsRelayAudioSubsystem::FootPlanted(UWorld* World, FVector FootWorld)
{
    if (auto* Audio = Get(World)) Audio->PlayFoot(FootWorld, frontrooms::migration::relay::FootCue::Step);
}

void UFrontRoomsRelayAudioSubsystem::AlmostSeen(UWorld* World, FVector Feet)
{
    if (auto* Audio = Get(World)) Audio->PlayFoot(Feet, frontrooms::migration::relay::FootCue::AlmostSeen);
}

void UFrontRoomsRelayAudioSubsystem::StoppedAtSafeDoor(UWorld* World, FVector Feet)
{
    if (auto* Audio = Get(World)) Audio->PlayFoot(Feet, frontrooms::migration::relay::FootCue::SafeDoorStop);
}

void UFrontRoomsRelayAudioSubsystem::Acquired(UWorld* World, FVector PlayerEye, bool bReacquired)
{
    if (const auto* Audio = Get(World); Audio && !Audio->bCaught)
    {
        const TCHAR* Event = bReacquired ? TEXT("event:/Relay/LockOnShort") : TEXT("event:/Relay/LockOn");
        FrontRoomsAudioBridge::EmitAt(World, Event, PlayerEye + FVector::UpVector * 120.0);
    }
}

void UFrontRoomsRelayAudioSubsystem::PanelClicks(UWorld* World, FVector PlayerEye)
{
    if (const auto* Audio = Get(World); Audio && !Audio->bCaught)
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Relay/Clicks"), PlayerEye + FVector::UpVector * 120.0);
}

void UFrontRoomsRelayAudioSubsystem::WindowStep(UWorld* World, FVector Crossing)
{
    if (const auto* Audio = Get(World); Audio && !Audio->bCaught &&
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Relay/WindowStep"), Crossing + FVector::UpVector * 90.0))
        FrontRoomsCaptions::Post(World, TEXT("[IT CLIMBS THROUGH A WINDOW]"), Crossing, 2.5f, 3000.f);
}

void UFrontRoomsRelayAudioSubsystem::DoorBlow(UWorld* World, FVector Position, float Damage, int32 Stage,
    bool bSteel, bool bCrackOnThisBeat)
{
    const auto* Audio = Get(World);
    if (!Audio || Audio->bCaught) return;
    const int32 VisibleStage = FMath::Clamp(Stage, 0, 4);
    const FrontRoomsAudioBridge::FParameter Parameters[] = {
        { FName(TEXT("Stage")), static_cast<float>(VisibleStage) },
        { FName(TEXT("DoorType")), bSteel ? 1.0f : 0.0f },
        { FName(TEXT("Damage")), FMath::Clamp(Damage, 0.0f, 1.0f) },
    };
    // The visual stage changes inside DoorBlowStruck before the hunter raises DoorBlow.
    if (bCrackOnThisBeat && VisibleStage >= 2)
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/BlowCrack"), Position, MakeArrayView(Parameters, 2));
    FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/Blow"), Position, MakeArrayView(Parameters));
}

void UFrontRoomsRelayAudioSubsystem::DoorBroke(UWorld* World, FVector Position)
{
    if (auto* Audio = Get(World); Audio && !Audio->bCaught)
    {
        FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Door/Break"), Position);
        Audio->BreakContactPosition = Position;
        Audio->BreakContact.Begin(World->GetTimeSeconds());
    }
}

void UFrontRoomsRelayAudioSubsystem::Caught(UWorld* World)
{
    auto* Audio = Get(World);
    if (!Audio || Audio->bCaught) return;
    Audio->bCaught = true;
    Audio->StopLocal();
    if (auto* Environment = World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>())
        Environment->SetSuppressed(true);
    for (const TCHAR* Bus : { TEXT("bus:/SFX"), TEXT("bus:/AMB"), TEXT("bus:/Music") })
        FrontRoomsAudioBridge::StopBusEvents(World, Bus, true);
    FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Subjective/Tinnitus"));
}

void UFrontRoomsRelayAudioSubsystem::Reset(UWorld* World)
{
    if (auto* Audio = Get(World))
    {
        Audio->StopLocal();
        Audio->bCaught = false;
        if (auto* Environment = World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>())
            Environment->SetSuppressed(false);
    }
}

void UFrontRoomsRelayAudioSubsystem::StopLocal()
{
    FrontRoomsAudioBridge::StopVoice(Hum, true);
    FrontRoomsAudioBridge::StopVoice(Breath, true);
    FrontRoomsAudioBridge::StopVoice(Heartbeat, true);
    LastFrame = {};
    BreakContact.Cancel();
    bAudible = false;
    Gain = Muffle = HumGain = HumMuffle = Tension = 0.0f;
    SinceChase = ChaseFade;
    LastZone = INDEX_NONE;
}

void UFrontRoomsRelayAudioSubsystem::OnWorldEndPlay(UWorld& World)
{
    StopLocal();
    Super::OnWorldEndPlay(World);
}

void UFrontRoomsRelayAudioSubsystem::Deinitialize()
{
    StopLocal();
    Super::Deinitialize();
}
