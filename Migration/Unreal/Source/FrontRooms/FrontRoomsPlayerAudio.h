#pragma once

#include "Components/ActorComponent.h"
#include "FrontRoomsAudioBridge.h"
#include "../../../UnrealCore/FrontRoomsPlayerFootsteps.hpp"
#include "FrontRoomsPlayerAudio.generated.h"

class UFrontRoomsPlayerPhoneComponent;
struct FFrontRoomsPhoneDockPose;

enum class EFrontRoomsFootSurface : uint8 { Carpet, CarpetTile, Metal, Vct };

UCLASS()
class FRONTROOMS_API UFrontRoomsPlayerAudioComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsPlayerAudioComponent();

    void Enable();
    void BindPhone(UFrontRoomsPlayerPhoneComponent* Phone);
    void SetFootSurface(EFrontRoomsFootSurface Surface, float Dampness);
    void SetSuppressed(bool bSuppress);

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    enum class EPhoneCue : uint8 { Raise, Lower, Key, ReadOpen, ReadClose, LowBattery, Dock, Unplug };
    struct FPendingCue
    {
        EPhoneCue Cue;
        FVector Point = FVector::ZeroVector;
    };

    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> BoundPhone;
    TArray<FPendingCue, TInlineAllocator<8>> PhoneCues;
    FrontRoomsAudioBridge::FVoice ChargerHum;
    frontrooms::migration::PlayerFootsteps Footsteps;
    FVector PreviousFeet = FVector::ZeroVector;
    FVector DockPoint = FVector::ZeroVector;
    EFrontRoomsFootSurface Floor = EFrontRoomsFootSurface::Carpet;
    float GroundDampness = 0.4f;
    double DockedAt = -1.0;
    double HumStopAt = -1.0;
    double NextHumCaption = 0.;
    bool bHasPreviousFeet = false;
    bool bSuppressed = false;

    void ClearPhone();
    void PlayPhoneCues(UFrontRoomsPlayerPhoneComponent& Phone);
    void UpdateHum(UFrontRoomsPlayerPhoneComponent& Phone);
    void OnRaise();
    void OnLower();
    void OnScreen();
    void OnReader(bool bOpened);
    void OnLow();
    void OnDock(const FFrontRoomsPhoneDockPose& Dock);
    void OnUndock(bool bWalkedAway);
};
