#include "FrontRoomsPlayerAudio.h"
#include "FrontRoomsCaptions.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsSliceCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

UFrontRoomsPlayerAudioComponent::UFrontRoomsPlayerAudioComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.bTickEvenWhenPaused = true; // Phone READ cues still flush while the world clock is held.
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFrontRoomsPlayerAudioComponent::Enable()
{
    PrimaryComponentTick.bStartWithTickEnabled = true;
    if (IsRegistered()) SetComponentTickEnabled(true);
}

void UFrontRoomsPlayerAudioComponent::BindPhone(UFrontRoomsPlayerPhoneComponent* Phone)
{
    if (Phone == BoundPhone.Get()) return;
    ClearPhone();
    BoundPhone = Phone;
    if (!Phone) return;
    Phone->OnRaiseStarted.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnRaise);
    Phone->OnLowered.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnLower);
    Phone->OnScreenChanged.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnScreen);
    Phone->OnReaderChanged.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnReader);
    Phone->OnLowWarning.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnLow);
    Phone->OnDocked.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnDock);
    Phone->OnUndocked.AddUObject(this, &UFrontRoomsPlayerAudioComponent::OnUndock);
    if (Phone->IsDocked() && GetWorld())
    {
        DockPoint = Phone->GetDockPose().Point;
        DockedAt = GetWorld()->GetTimeSeconds();
    }
}

void UFrontRoomsPlayerAudioComponent::ClearPhone()
{
    if (auto* Phone = BoundPhone.Get())
    {
        Phone->OnRaiseStarted.RemoveAll(this);
        Phone->OnLowered.RemoveAll(this);
        Phone->OnScreenChanged.RemoveAll(this);
        Phone->OnReaderChanged.RemoveAll(this);
        Phone->OnLowWarning.RemoveAll(this);
        Phone->OnDocked.RemoveAll(this);
        Phone->OnUndocked.RemoveAll(this);
    }
    BoundPhone.Reset();
    PhoneCues.Reset();
    FrontRoomsAudioBridge::StopVoice(ChargerHum, true);
    DockedAt = HumStopAt = -1.0;
}

void UFrontRoomsPlayerAudioComponent::SetFootSurface(EFrontRoomsFootSurface Surface, float Dampness)
{
    Floor = Surface;
    GroundDampness = FMath::Clamp(Dampness, 0.0f, 1.0f);
}

void UFrontRoomsPlayerAudioComponent::SetSuppressed(bool bSuppress)
{
    if (bSuppressed == bSuppress) return;
    bSuppressed = bSuppress;
    bHasPreviousFeet = false;
    Footsteps = {};
    if (bSuppressed)
    {
        PhoneCues.Reset();
        FrontRoomsAudioBridge::StopVoice(ChargerHum, true);
        DockedAt = HumStopAt = -1.0;
    }
}

void UFrontRoomsPlayerAudioComponent::TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaSeconds, TickType, TickFunction);
    auto* Player = Cast<AFrontRoomsSliceCharacter>(GetOwner());
    if (!Player || !Player->IsLocallyControlled() || bSuppressed)
    {
        PhoneCues.Reset();
        return;
    }

    if (auto* Phone = BoundPhone.Get(); Phone && Phone->IsActive())
    {
        PlayPhoneCues(*Phone);
        UpdateHum(*Phone);
    }
    else
    {
        PhoneCues.Reset();
        FrontRoomsAudioBridge::StopVoice(ChargerHum, true);
        DockedAt = HumStopAt = -1.0;
    }
    if (DeltaSeconds <= 0.0f || GetWorld()->IsPaused()) return;

    const FVector Feet = Player->GetActorLocation() - FVector::UpVector * Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (!bHasPreviousFeet)
    {
        PreviousFeet = Feet;
        bHasPreviousFeet = true;
        return;
    }
    const float Distance = static_cast<float>(FVector::Dist2D(PreviousFeet, Feet));
    PreviousFeet = Feet;
    const auto Gait = Player->GetPlayerGait();
    const auto Contact = Footsteps.Advance(Distance, DeltaSeconds, Player->GetCharacterMovement()->IsMovingOnGround(), Gait);
    if (!Contact) return;

    const FrontRoomsAudioBridge::FParameter Parameters[] = {
        { FName(TEXT("Surface")), static_cast<float>(Floor) },
        { FName(TEXT("Gait")), static_cast<float>(*Contact) },
        { FName(TEXT("Dampness")), Footsteps.ContactDampness(GroundDampness) },
    };
    FrontRoomsAudioBridge::FPlayOptions Options;
    Options.Emitter = FrontRoomsAudioBridge::FEmitter{ Feet };
    Options.Parameters = MakeArrayView(Parameters);
    if (Gait == frontrooms::migration::PlayerGait::Slow) Options.Volume = FMath::Pow(10.0f, -15.0f / 20.0f);
    FrontRoomsAudioBridge::EmitEvent(GetWorld(), TEXT("event:/Foley/Player/Footstep"), Options);
}

void UFrontRoomsPlayerAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearPhone();
    Super::EndPlay(EndPlayReason);
}

void UFrontRoomsPlayerAudioComponent::OnRaise() { PhoneCues.Add({EPhoneCue::Raise}); }
void UFrontRoomsPlayerAudioComponent::OnLower() { PhoneCues.Add({EPhoneCue::Lower}); }
void UFrontRoomsPlayerAudioComponent::OnScreen() { PhoneCues.Add({EPhoneCue::Key}); }
void UFrontRoomsPlayerAudioComponent::OnReader(bool bOpened) { PhoneCues.Add({bOpened ? EPhoneCue::ReadOpen : EPhoneCue::ReadClose}); }
void UFrontRoomsPlayerAudioComponent::OnLow() { PhoneCues.Add({EPhoneCue::LowBattery}); }

void UFrontRoomsPlayerAudioComponent::OnDock(const FFrontRoomsPhoneDockPose& Dock)
{
    if (!GetWorld() || bSuppressed) return;
    FrontRoomsAudioBridge::StopVoice(ChargerHum, true);
    DockPoint = Dock.Point;
    DockedAt = GetWorld()->GetTimeSeconds();
    HumStopAt = -1.0;
    PhoneCues.Add({EPhoneCue::Dock, DockPoint});
}

void UFrontRoomsPlayerAudioComponent::OnUndock(bool bWalkedAway)
{
    if (!GetWorld() || bSuppressed) return;
    DockedAt = -1.0;
    HumStopAt = GetWorld()->GetTimeSeconds() + 0.2;
    FVector SoundPoint = DockPoint;
    const auto* Player = Cast<AFrontRoomsSliceCharacter>(GetOwner());
    if (bWalkedAway && Player && Player->FrontRoomsCamera)
        SoundPoint = Player->FrontRoomsCamera->GetComponentLocation() - FVector::UpVector * 50.0;
    PhoneCues.Add({EPhoneCue::Unplug, SoundPoint});
}

void UFrontRoomsPlayerAudioComponent::PlayPhoneCues(UFrontRoomsPlayerPhoneComponent& Phone)
{
    const bool bUnplugged = PhoneCues.ContainsByPredicate([](const FPendingCue& Pending) { return Pending.Cue == EPhoneCue::Unplug; });
    UWorld* World = GetWorld();
    for (const FPendingCue& Pending : PhoneCues)
    {
        switch (Pending.Cue)
        {
        case EPhoneCue::Raise:
            if (!bUnplugged) FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/Raise"));
            break;
        case EPhoneCue::Lower: FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/Lower")); break;
        case EPhoneCue::Key:
            if (Phone.IsRaised()) FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/Key"));
            break;
        case EPhoneCue::ReadOpen:
            if (Phone.IsReaderOpen()) FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/ReadOpen"));
            break;
        case EPhoneCue::ReadClose:
            if (Phone.IsRaised()) FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/ReadClose"));
            break;
        case EPhoneCue::LowBattery: FrontRoomsAudioBridge::EmitEvent(World, TEXT("event:/Phone/LowBattery")); break;
        case EPhoneCue::Dock: FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Phone/Dock"), Pending.Point); break;
        case EPhoneCue::Unplug: FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Phone/Unplug"), Pending.Point); break;
        }
    }
    PhoneCues.Reset();
}

void UFrontRoomsPlayerAudioComponent::UpdateHum(UFrontRoomsPlayerPhoneComponent& Phone)
{
    UWorld* World = GetWorld();
    const double Now = World->GetTimeSeconds();
    if (HumStopAt >= 0.0 && Now >= HumStopAt)
    {
        HumStopAt = -1.0;
        FrontRoomsAudioBridge::StopVoice(ChargerHum);
    }
    if (!Phone.IsDocked() || DockedAt < 0.0 || Now < DockedAt + 0.4) return;
    if (!FrontRoomsAudioBridge::IsVoicePlaying(ChargerHum))
    {
        FrontRoomsAudioBridge::FPlayOptions Options;
        Options.Emitter = FrontRoomsAudioBridge::FEmitter{ DockPoint };
        ChargerHum = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Phone/ChargerHum"), Options);
        NextHumCaption = 0.;
    }
    const auto* Walker = Cast<AFrontRoomsSliceCharacter>(GetOwner());
    if (ChargerHum.IsSet() && Now >= NextHumCaption && Walker && Walker->FrontRoomsCamera &&
        FVector::DistSquared(Walker->FrontRoomsCamera->GetComponentLocation(), DockPoint) <= 400. * 400.)
    {
        NextHumCaption = Now + 2.5;
        FrontRoomsCaptions::Post(World, TEXT("[CHARGER HUMS]"), DockPoint, 3.f);
    }
}
