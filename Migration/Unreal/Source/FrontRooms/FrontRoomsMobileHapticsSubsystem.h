#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsMobileHaptics.hpp"
#include "FrontRoomsMobileHapticsSubsystem.generated.h"

namespace FrontRoomsMobileHaptics
{
    using FMoment = frontrooms::migration::mobile_haptics::Moment;
    void Play(UWorld* World, FMoment Moment, float Value = 0.f);
    void PlayNear(UWorld* World, FVector Source, FMoment Moment, float Value = 0.f);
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

    void Play(FMoment Moment, float Value);
    void Tick(float DeltaSeconds) override;
    bool IsTickableWhenPaused() const override { return true; }
    TStatId GetStatId() const override;
    FOnPulse OnPulse;

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    void Dispatch(FChannel Channel, FStyle Style, float Intensity);
    frontrooms::migration::mobile_haptics::Queue Pulses;
};
