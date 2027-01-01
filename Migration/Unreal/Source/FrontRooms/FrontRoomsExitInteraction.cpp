#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsDoorHandles.h"
#include "FrontRoomsExitChain.h"
#include "FrontRoomsUnlockShot.h"

#include "../../../UnrealCore/FrontRoomsUnlockCues.hpp"
#include "FrontRoomsAudioBridge.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "FrontRoomsExitInteraction"

namespace UnlockAudio = frontrooms::migration::unlockAudio;

namespace
{
    // FrontRoomsShotTimings.Unlock and Rattle.
    constexpr float UnlockCancelAfter = 0.20f;
    constexpr float UnlockCommit = UnlockAudio::Commit;
    constexpr float UnlockLeafRelease = 1.00f;
    constexpr float UnlockLookEnd = 1.30f;
    constexpr float UnlockLookBlend = 0.20f;
    constexpr float UnlockMoveEnd = 1.45f;
    constexpr float UnlockDuration = 1.55f;
    constexpr float LockedTryCooldown = 0.50f;
    // FrontRoomsExitChainKit.LockedKeyway, converted from Unity metres to door-local UE centimetres.
    const FVector ExitKeyway(90.2165, 15.6735, 89.2252);

    bool IsWithinReach(FVector Eye, const FHitResult& Hit)
    {
        return Hit.bBlockingHit &&
            FVector::DistSquared(Eye, Hit.ImpactPoint) <= FMath::Square(AFrontRoomsStreamedDoor::Reach);
    }
}

UFrontRoomsExitInteractionComponent::UFrontRoomsExitInteractionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UFrontRoomsExitInteractionComponent::StartExit(FFrontRoomsDoorEdgeKey Edge, bool bFloorKeyRequired, bool bBodyDoors)
{
    if (!CanMutate()) return;
    ResetExit();
    ExitEdge = Edge;
    bHasExit = true;
    bRequiresStairKey = bFloorKeyRequired;
    bBodyDoorMode = bBodyDoors;
    bLocked = HasFloorKeyRule();
    if (bLocked) OnLockChanged.Broadcast(true);
}

void UFrontRoomsExitInteractionComponent::RelocateExit(FFrontRoomsDoorEdgeKey Edge)
{
    if (!CanMutate() || !bHasExit || bTurningKey) return;
    ExitEdge = Edge;
    OnLockChanged.Broadcast(bLocked);
}

void UFrontRoomsExitInteractionComponent::ResetExit()
{
    KeyPickup.Release();
    KeyPickup.Clock.Reset();
    bStairKeyAnnounced = false;
    bHasExit = bRequiresStairKey = bLocked = bKeyTaken = false;
    UnlockAudioTail = -1.f;
    NextUnlockCue = 0;
    FinishTurn();
    SetControls(nullptr);
    UpdateKeyVisual();
    KeyTarget.Reset();
    KeyVisual.Reset();
    FloorClock = TurnSeconds = 0.0f;
    LastLockedTry = -TNumericLimits<float>::Max();
}

void UFrontRoomsExitInteractionComponent::SetStairKeyTargets(UPrimitiveComponent* Target,
    USceneComponent* Presentation, FVector StationTakePoint)
{
    KeyTarget = Target;
    KeyVisual = Presentation;
    TakePoint = GetOwner()->GetActorTransform().InverseTransformPosition(StationTakePoint);
    UpdateKeyVisual();
}

void UFrontRoomsExitInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetExit();
    Super::EndPlay(EndPlayReason);
}

bool UFrontRoomsExitInteractionComponent::CanMutate() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

bool UFrontRoomsExitInteractionComponent::IsAimOnKey(const FHitResult& Hit) const
{
    return HasFloorKeyRule() && !bKeyTaken && KeyTarget.IsValid() && Hit.GetComponent() == KeyTarget.Get();
}

void UFrontRoomsExitInteractionComponent::UpdateKeyVisual()
{
    const bool bCollectable = HasFloorKeyRule() && !bKeyTaken;
    if (USceneComponent* Visual = KeyVisual.Get())
        Visual->SetVisibility(bCollectable || KeyPickup.Clock.ShowsMesh(), true);
    if (UPrimitiveComponent* Target = KeyTarget.Get())
        Target->SetCollisionEnabled(bCollectable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void UFrontRoomsExitInteractionComponent::AnnounceStairKey()
{
    if (!bKeyTaken || bStairKeyAnnounced) return;
    bStairKeyAnnounced = true;
    OnStairKeyAnnounced.Broadcast();
    FrontRoomsAudioBridge::EmitEvent(GetWorld(), TEXT("event:/Foley/Player/KeyPickup"));
}

void UFrontRoomsExitInteractionComponent::FinishStairKeyPickup()
{
    if (!KeyPickup.Clock.Active()) return;
    AnnounceStairKey();
    KeyPickup.Release();
    KeyPickup.Clock.Reset();
    UpdateKeyVisual();
}

void UFrontRoomsExitInteractionComponent::TickStairKeyPickup(float WorldSeconds)
{
    if (!KeyPickup.Clock.Active()) return;
    if (KeyPickup.Clock.ShowsMesh() && !KeyPickup.HasView())
    {
        FinishStairKeyPickup();
        return;
    }
    const auto Beats = KeyPickup.Clock.Advance(WorldSeconds);
    if (Beats.announce) AnnounceStairKey();
    if (Beats.handoff)
    {
        UpdateKeyVisual();
        KeyPickup.Release();
    }
    else if (KeyPickup.Clock.ShowsMesh() && WorldSeconds > 0.f) KeyPickup.Place();
    if (Beats.end) FinishStairKeyPickup();
}

float UFrontRoomsExitInteractionComponent::GetLookScale() const
{
    return bTurningKey ? FMath::Clamp((TurnSeconds - UnlockLookEnd) / UnlockLookBlend, 0.0f, 1.0f) : 1.0f;
}

FText UFrontRoomsExitInteractionComponent::DescribeAim(FVector Eye, const FHitResult& Hit) const
{
    if (!bHasExit || bTurningKey || !IsWithinReach(Eye, Hit)) return FText::GetEmpty();
    if (IsAimOnKey(Hit)) return LOCTEXT("TakeStairKey", "E  ·  TAKE KEY");
    if (const auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()); Door && IsDoorLocked(Door->GetEdgeKey()))
    {
        return HasStairKey() ? LOCTEXT("UnlockExit", "E  ·  UNLOCK")
            : LOCTEXT("RequiresStairKey", "LOCKED  ·  NEEDS STAIR KEY");
    }
    return FText::GetEmpty();
}

bool UFrontRoomsExitInteractionComponent::HandleUse(APlayerController* Player, FVector Eye, const FHitResult& Hit)
{
    if (!bHasExit || !CanMutate()) return false;
    if (bTurningKey)
    {
        CancelTurn(true);
        return true;
    }
    if (!IsWithinReach(Eye, Hit)) return false;

    if (IsAimOnKey(Hit))
    {
        bKeyTaken = true;
        KeyTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // The station, Relay and phone use the contact event. The tally and
        // pickup cue use the distinct, once-only held-pose notification.
        OnStairKeyTaken.Broadcast(GetOwner()->GetActorTransform().TransformPosition(TakePoint));
        if (auto* Reception = GetOwner()->FindComponentByClass<UFrontRoomsReceptionComponent>())
            Reception->FinishDoorKeyPickup();
        UFrontRoomsUnlockShot::Remember(GetWorld(), UFrontRoomsUnlockShot::ELock::Padlock, KeyVisual.Get());
        const bool bPresent = KeyPickup.Begin(KeyVisual.Get(), KeyTarget.Get(), Player, EFrontRoomsKeyPickupKind::Stair);
        UpdateKeyVisual();
        if (!bPresent) AnnounceStairKey();
        return true;
    }

    auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor());
    if (!Door || !IsDoorLocked(Door->GetEdgeKey())) return false;
    if (FloorClock - LastLockedTry < LockedTryCooldown) return true;

    const FVector Feet = Player && Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : Eye;
    if (!HasStairKey())
    {
        LastLockedTry = FloorClock;
        OnLockedTry.Broadcast(ExitEdge, Feet);
        return true;
    }

    FinishStairKeyPickup();
    if (auto* Reception = GetOwner()->FindComponentByClass<UFrontRoomsReceptionComponent>())
        Reception->FinishDoorKeyPickup();
    TurningDoor = Door;
    UnlockAudioDoor = Door;
    UnlockAudioTail = -1.f;
    NextUnlockCue = 0;
    TurningFeet = Feet;
    TurnSeconds = 0.0f;
    bReleasedDoor = false;
    bTurningKey = true;
    FrontRoomsExitChain::BeginTurn(*Door);
    UFrontRoomsUnlockShot::Begin(Player, *Door, UFrontRoomsUnlockShot::ELock::Padlock,
        Door->GetActorTransform().TransformPosition(ExitKeyway));
    SetControls(Player);
    return true;
}

bool UFrontRoomsExitInteractionComponent::HandleBack()
{
    if (!bHasExit || !CanMutate() || !bTurningKey) return false;
    CancelTurn(false);
    return true;
}

void UFrontRoomsExitInteractionComponent::CancelTurn(bool bFromUse, bool bThreat)
{
    if (!bThreat && TurnSeconds < UnlockCancelAfter) return;
    if (UnlockAudio::WithdrawOnCancel(TurnSeconds, !bLocked))
    {
        if (const auto* Door = UnlockAudioDoor.Get())
            FrontRoomsAudioBridge::EmitAt(GetWorld(), UTF8_TO_TCHAR(UnlockAudio::Withdraw.event),
                Door->GetActorTransform().TransformPosition(ExitKeyway));
    }
    // The shot-only bar ends with the shot. The committed chain cut still reaches the slip and run.
    if (!bLocked && TurnSeconds < UnlockAudio::LastExitBeat)
        UnlockAudioTail = TurnSeconds;

    // A11: before commit the exit stays locked. After commit only a second E in
    // classic controls releases an unopened leaf. Body mode waits for a push.
    if (!bLocked && !bBodyDoorMode && bFromUse)
    {
        const auto* Door = TurningDoor.Get();
        if (Door && !bReleasedDoor && !Door->IsOpeningLocked() && !Door->IsPassable() &&
            UnlockAudio::NeedsExitBarForClassicSkip(TurnSeconds))
        {
            // Unity releases this use with an undrawn latch. DoorHandleTurned plays ExitBar
            // at LockPoint on the maze face, separately from the normal shot's keyway beat.
            const FTransform& Frame = Door->GetActorTransform();
            const double Side = Frame.InverseTransformPosition(TurningFeet).Y >= 0. ? 1. : -1.;
            const FVector LockPoint = Frame.TransformPosition(FVector(92., Side * 5.5, 100.));
            FrontRoomsAudioBridge::EmitAt(GetWorld(), UTF8_TO_TCHAR(UnlockAudio::ExitShotBar.cue.event), LockPoint);
        }
        ReleaseDoor();
    }
    FinishTurn();
}

void UFrontRoomsExitInteractionComponent::FinishTurn()
{
    if (bTurningKey) UFrontRoomsUnlockShot::Finish(GetWorld());
    if (auto* Door = TurningDoor.Get()) FrontRoomsExitChain::FinishTurn(*Door, bHasExit && !bLocked, !bHasExit);
    bTurningKey = bReleasedDoor = false;
    TurningDoor.Reset();
    if (UnlockAudioTail < 0.f) UnlockAudioDoor.Reset();
    SetControls(ControlOwner.Get());
}

void UFrontRoomsExitInteractionComponent::ReleaseDoor()
{
    if (bReleasedDoor || !TurningDoor.IsValid()) return;
    bReleasedDoor = true;
    OnCrackDoor.Broadcast(ExitEdge, TurningFeet, bBodyDoorMode);
    if (const auto* Door = TurningDoor.Get()) UFrontRoomsDoorHandles::Crack(*Door);
}

void UFrontRoomsExitInteractionComponent::EmitUnlockAudio(float Clock, bool bShotActive)
{
    const auto* Door = UnlockAudioDoor.Get();
    if (!Door) return;
    UnlockAudio::Advance(UnlockAudio::Track::Exit, NextUnlockCue, Clock, !bLocked, bShotActive, [&](UnlockAudio::Cue Cue)
    {
        // FrontRoomsExitChainKit: locked padlock top and the run's bar-latch end in the shut leaf frame.
        FVector Point = ExitKeyway;
        if (Cue.place == UnlockAudio::Place::Padlock) Point = FVector(90.3, 15.2, 93.8);
        if (Cue.place == UnlockAudio::Place::ChainAtBar) Point = FVector(89., 9.5, 100.);
        FrontRoomsAudioBridge::EmitAt(GetWorld(), UTF8_TO_TCHAR(Cue.event), Door->GetActorTransform().TransformPosition(Point));
    });
}

void UFrontRoomsExitInteractionComponent::TickPlayer(APlayerController* Player, float GameDelta)
{
    if (!bHasExit || !CanMutate()) return;
    const float Delta = FMath::Max(0.0f, GameDelta);
    FloorClock += Delta;
    if (!GetWorld()->IsPaused()) TickStairKeyPickup(Delta);
    if (!bTurningKey)
    {
        if (UnlockAudioTail >= 0.f)
        {
            UnlockAudioTail += Delta;
            EmitUnlockAudio(UnlockAudioTail, false);
            if (UnlockAudioTail >= UnlockAudio::LastExitBeat || !UnlockAudioDoor.IsValid())
            {
                UnlockAudioTail = -1.f;
                UnlockAudioDoor.Reset();
            }
        }
        return;
    }
    if (!bReleasedDoor && !TurningDoor.IsValid())
    {
        FinishTurn();
        return;
    }

    // FrontRoomsDoorShot.Tick: a threat gives the player back at once. Before the commit the door stays locked.
    if (UFrontRoomsUnlockShot::IsThreatened(GetOwner()))
    {
        CancelTurn(false, true);
        return;
    }

    TurnSeconds += Delta;
    EmitUnlockAudio(TurnSeconds, true);
    if (bLocked && TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockCommit)
    {
        // M3: CommitUnlock lowers the EXIT lock and keeps the stair key held.
        // ForgetStation removes the stair key when changing floors.
        bLocked = false;
        OnLockChanged.Broadcast(false);
        EmitUnlockAudio(TurnSeconds, true);
    }
    if (bTurningKey && TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockLeafRelease) ReleaseDoor();
    if (auto* Door = TurningDoor.Get()) FrontRoomsExitChain::UpdateTurn(*Door, TurnSeconds);
    UFrontRoomsUnlockShot::Advance(GetWorld(), TurnSeconds);
    if (TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockDuration) FinishTurn();
    else SetControls(Player);
}

void UFrontRoomsExitInteractionComponent::SetControls(APlayerController* Player)
{
    if (ControlOwner.Get() != Player)
    {
        if (APlayerController* Previous = ControlOwner.Get())
        {
            if (bMoveInputHeld) Previous->SetIgnoreMoveInput(false);
            if (bLookInputHeld) Previous->SetIgnoreLookInput(false);
        }
        ControlOwner = Player;
        bMoveInputHeld = bLookInputHeld = false;
    }
    if (!Player) return;

    const bool bHoldMove = bTurningKey && TurnSeconds < UnlockMoveEnd;
    const bool bHoldLook = GetLookScale() == 0.0f;
    if (bHoldMove != bMoveInputHeld)
    {
        bMoveInputHeld = bHoldMove;
        Player->SetIgnoreMoveInput(bHoldMove);
        if (bHoldMove)
        {
            if (ACharacter* Character = Cast<ACharacter>(Player->GetPawn()))
            {
                Character->ConsumeMovementInputVector();
                Character->GetCharacterMovement()->StopMovementImmediately();
            }
        }
    }
    if (bHoldLook != bLookInputHeld)
    {
        bLookInputHeld = bHoldLook;
        Player->SetIgnoreLookInput(bHoldLook);
    }
}

#undef LOCTEXT_NAMESPACE
