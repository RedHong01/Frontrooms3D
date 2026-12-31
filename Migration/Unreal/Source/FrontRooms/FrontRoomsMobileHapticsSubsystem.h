#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsMobileHaptics.hpp"
#include "FrontRoomsMobileHapticsSubsystem.generated.h"

struct FForceFeedbackValues;

namespace FrontRoomsMobileHaptics
{
    using FMoment = frontrooms::migration::mobile_haptics::Moment;
    void Play(UWorld* World, FMoment Moment, float Value = 0.f);
    void PlayNear(UWorld* World, FVector Source, FMoment Moment, float Value = 0.f);
    void UpdateWindowProgress(UWorld* World, bool bGlass, float Progress);
    void ResetWindowProgress(UWorld* World, bool bGlass);
    bool PreferencesAvailable();
    bool IsEnabled(bool bGameplay);
    void SetEnabled(bool bGameplay, bool bEnabled);
    /** Adds the running pulse to what the player's controller sends to its motors this frame. */
    void DrivePad(UWorld* World, FForceFeedbackValues& Motors);
}

UCLASS()
class FRONTROOMS_API UFrontRoomsMobileHapticsSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    using FChannel = frontrooms::migration::mobile_haptics::Channel;
    using FStyle = frontrooms::migration::mobile_haptics::Style;
    using FMoment = FrontRoomsMobileHaptics::FMoment;
    DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnPulse, FChannel, FStyle, float);

    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;
    void Play(FMoment Moment, float Value);
    void UpdateWindowProgress(bool bGlass, float Progress);
    void ResetWindowProgress(bool bGlass);
    void Tick(float DeltaSeconds) override;
    void DrivePad(FForceFeedbackValues& Motors);
    bool IsTickableWhenPaused() const override { return true; }
    TStatId GetStatId() const override;
    FOnPulse OnPulse;

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    void Dispatch(FChannel Channel, FStyle Style, float Intensity);
    void PlayPad(FStyle Style, float Intensity);
    void OnWindowActivation(bool bActive);
    frontrooms::migration::mobile_haptics::Queue Pulses;
    float GlassBeat = 0.f;
    float PryBeat = 0.f;
    float PadHeavy = 0.f;
    float PadLight = 0.f;
    double PadStopsAt = -1.;
    bool bPadPulseSent = false;
};
