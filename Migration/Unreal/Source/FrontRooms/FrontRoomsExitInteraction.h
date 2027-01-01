#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsReceptionKeyPickup.h"
#include "FrontRoomsExitInteraction.generated.h"

class APlayerController;
class UPrimitiveComponent;
class USceneComponent;
struct FHitResult;

DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsExitLockChanged, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsStairKeyTaken, FVector);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FFrontRoomsExitDoorCrack, FFrontRoomsDoorEdgeKey, FVector, bool);
DECLARE_MULTICAST_DELEGATE_TwoParams(FFrontRoomsExitLockedTry, FFrontRoomsDoorEdgeKey, FVector);

/** The floor-key rule and EXIT lock are retained independently of the streamed door and key props. */
UCLASS()
class FRONTROOMS_API UFrontRoomsExitInteractionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsExitInteractionComponent();

    void StartExit(FFrontRoomsDoorEdgeKey Edge, bool bFloorKeyRequired, bool bBodyDoors = true);
    void ResetExit();
    void RelocateExit(FFrontRoomsDoorEdgeKey Edge);
    void SetStairKeyTargets(UPrimitiveComponent* Target, USceneComponent* Presentation, FVector StationTakePoint);

    bool IsActive() const { return bHasExit; }
    bool HasFloorKeyRule() const { return bHasExit && bRequiresStairKey; }
    bool HasStairKey() const { return HasFloorKeyRule() && bKeyTaken; }
    bool IsStairKeyTaken() const { return HasStairKey(); }
    bool IsStairKeyPresenting() const { return KeyPickup.Clock.Active(); }
    bool IsStairKeyReadyForHud() const { return HasStairKey() && !KeyPickup.Clock.ShowsMesh(); }
    void FinishStairKeyPickup();
    float StepKeyAim(float WorldSeconds, float LookDegrees) { return KeyPickup.StepAim(WorldSeconds, LookDegrees); }
    bool IsUnlocked() const { return bHasExit && !bLocked; }
    bool IsUnlockInProgress() const { return bTurningKey; }
    bool IsHoldingExit() const { return bTurningKey && !bReleasedDoor; }
    bool IsExitDoor(FFrontRoomsDoorEdgeKey Key) const { return bHasExit && Key == ExitEdge; }
    bool IsDoorLocked(FFrontRoomsDoorEdgeKey Key) const { return IsExitDoor(Key) && bLocked; }
    float GetLookScale() const;

    FText DescribeAim(FVector Eye, const FHitResult& Hit) const;
    bool HandleUse(APlayerController* Player, FVector Eye, const FHitResult& Hit);
    bool HandleBack();
    void TickPlayer(APlayerController* Player, float GameDelta);

    FFrontRoomsExitLockChanged OnLockChanged;
    FFrontRoomsStairKeyTaken OnStairKeyTaken;
    FSimpleMulticastDelegate OnStairKeyAnnounced;
    FFrontRoomsExitDoorCrack OnCrackDoor;
    FFrontRoomsExitLockedTry OnLockedTry;

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    TWeakObjectPtr<UPrimitiveComponent> KeyTarget;
    TWeakObjectPtr<USceneComponent> KeyVisual;
    FFrontRoomsKeyPickupPresentation KeyPickup;
    bool bStairKeyAnnounced = false;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> TurningDoor;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> UnlockAudioDoor;
    TWeakObjectPtr<APlayerController> ControlOwner;
    FFrontRoomsDoorEdgeKey ExitEdge;
    // In the map's own space: the title sets the key out with the map parked, and moves the map at the start.
    FVector TakePoint = FVector::ZeroVector;
    FVector TurningFeet = FVector::ZeroVector;
    float FloorClock = 0.0f;
    float LastLockedTry = -TNumericLimits<float>::Max();
    float TurnSeconds = 0.0f;
    float UnlockAudioTail = -1.f;
    int32 NextUnlockCue = 0;
    bool bHasExit = false;
    bool bRequiresStairKey = false;
    bool bBodyDoorMode = true;
    bool bLocked = false;
    bool bKeyTaken = false;
    bool bTurningKey = false;
    bool bReleasedDoor = false;
    bool bMoveInputHeld = false;
    bool bLookInputHeld = false;

    bool CanMutate() const;
    bool IsAimOnKey(const FHitResult& Hit) const;
    void UpdateKeyVisual();
    void AnnounceStairKey();
    void TickStairKeyPickup(float WorldSeconds);
    void EmitUnlockAudio(float Clock, bool bShotActive);
    void CancelTurn(bool bFromUse, bool bThreat = false);
    void FinishTurn();
    void ReleaseDoor();
    void SetControls(APlayerController* Player);
};
