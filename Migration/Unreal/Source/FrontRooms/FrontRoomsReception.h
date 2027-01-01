#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsStreamedDoor.h"
#include "../../../UnrealCore/FrontRoomsReadCue.hpp"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontRoomsReceptionKeyPickup.h"
#include "FrontRoomsReception.generated.h"

class APlayerController;
class UDynamicMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class UTexture2D;
struct FHitResult;

UCLASS()
class UFrontRoomsReceptionSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    bool bReadThisLaunch = false;
};

class UFrontRoomsReceptionComponent;

UCLASS()
class UFrontRoomsReceptionWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void BindReception(UFrontRoomsReceptionComponent* InReception);

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
        const FSlateRect& CullingRect, FSlateWindowElementList& OutElements, int32 LayerId,
        const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    TWeakObjectPtr<UFrontRoomsReceptionComponent> Reception;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> KeyHudArt;
    void LoadKeyHudArt();
    int32 PaintKeyPanels(const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId) const;
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FFrontRoomsReceptionCrack, FFrontRoomsDoorEdgeKey, FVector, bool);

/** Floor-one reception state survives the streamed props and the two door actors. */
UCLASS()
class FRONTROOMS_API UFrontRoomsReceptionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsReceptionComponent();

    /** Without E2 the room has one door. */
    bool StartReception(FFrontRoomsDoorEdgeKey E1, TOptional<FFrontRoomsDoorEdgeKey> E2, bool bReadGate = true,
        bool bLookOnly = false, bool bEveryRun = false, bool bBodyDoors = true);
    void ResetReception();
    /** The desk's terminal opens the doors, and no key fits them. */
    void UseTerminal() { bByTerminal = true; }
    void UnlockByTerminal();
    void SetFloorCheck(bool bWaiting) { bFloorCheck = bWaiting; }
    void SetTargets(FTransform PlacardPose, UPrimitiveComponent* PlacardTarget, UPrimitiveComponent* KeyTarget,
        USceneComponent* KeyPresentation = nullptr);
    void SetPlanArtwork(const FTransform& Anchor, UMaterialInterface* Print, bool bExitLocked);

    bool IsReceptionDoor(FFrontRoomsDoorEdgeKey Key) const;
    bool IsDoorLocked(FFrontRoomsDoorEdgeKey Key) const;
    bool IsActive() const { return bActive; }
    bool HasRead() const { return Read.read; }
    void SetHasPhone(bool bHas) { Read.hasPhone = bHas; }
    bool IsPlanRequiredForKey() const { return bReadGateActive && !HasRead(); }
    bool HasStoredPlan() const { return Read.stored; }
    float GetReadCueDrawn() const { return Read.Drawn(); }
    bool IsLockedSheet() const { return bLockedSheet; }
    bool HasKey() const { return bHeldKey; }
    bool IsKeyTaken() const { return bKeyTaken; }
    bool IsDoorKeyPresenting() const { return KeyPickup.Clock.Active(); }
    void FinishDoorKeyPickup();
    float StepKeyAim(float WorldSeconds, float LookDegrees) { return KeyPickup.StepAim(WorldSeconds, LookDegrees); }
    bool IsUnlocked() const { return bUnlocked; }
    bool IsCloseUpOpen() const { return bCloseUpOpen; }
    bool IsUnlockInProgress() const { return bTurningKey; }
    float GetOnboardingSeconds() const;
    float GetLookScale() const;
    float GetCloseUpSeconds() const { return Read.closeUp; }
    float GetFacingSeconds() const { return Read.look; }
    FText GetPrompt() const { return Prompt.IsEmpty() ? WorldPrompt : Prompt; }
    bool IsOverlayVisible() const { return bCloseUpOpen || !bHideWorldPrompt; }
    float GetWorldHoldProgress() const { return WorldHoldProgress; }
    void SetWorldPrompt(APlayerController* Player, FText InPrompt, bool bInTurning, bool bInHidden, float InHoldProgress = 0.f);
    void UpdateKeyHud(bool bHasStairKey, int32 CurrentFloor, float RealDelta);
    float GetDoorKeyOpacity() const { return DoorKeyOpacity; }
    bool IsStairKeyShown() const { return bShowStairKey; }
    /** Since the stair key came up on the screen. */
    float GetStairKeySeconds() const { return StairKeySeconds; }
    int32 GetKeyHudFloor() const { return KeyHudFloor; }
    FText GetReceptionLockHint() const;
    bool IsShowingKeyTurn() const { return IsUnlockInProgress() || bFloorExitTurning; }
    UTexture2D* GetPlanTexture() const { return bLockedSheet ? PlanTexture : PhaseZeroTexture; }
    UTexture2D* GetCloseUpPlanTexture() const;

    bool HandleUse(APlayerController* Player, FVector Eye, FVector Forward, const FHitResult& Hit);
    bool HandleBack();
    void ReleaseBack() { bBackLatched = false; }
    bool IsBackLatched() const { return bBackLatched; }
    bool HandleEscape();
    void TickPlayer(APlayerController* Player, FVector Eye, FVector Forward, const FHitResult& Hit,
        float GameDelta, float RealDelta);

    FSimpleMulticastDelegate OnDoorKeyTaken;
    FSimpleMulticastDelegate OnUnlockCommitted;
    FSimpleMulticastDelegate OnPlanStored;
    TMulticastDelegate<void(bool)> OnPlanDocumentClosed;
    FFrontRoomsReceptionCrack OnCrackDoor;

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY()
    TObjectPtr<UTexture2D> PlanTexture;

    UPROPERTY()
    TObjectPtr<UTexture2D> PhaseZeroTexture;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> CloseUpPlanTexture;

    FString CloseUpPlanLanguage;

    UPROPERTY(Transient)
    TObjectPtr<UFrontRoomsReceptionWidget> Overlay;

    FText WorldPrompt;
    float WorldHoldProgress = 0.f;
    float DoorKeyOpacity = 0.f;
    int32 KeyHudFloor = 1;
    bool bShowStairKey = false;
    float StairKeySeconds = 0.f;
    bool bAimingLockedReception = false;
    bool bHideWorldPrompt = true;
    bool bFloorExitTurning = false;
    TWeakObjectPtr<UPrimitiveComponent> PlacardAimTarget;
    TWeakObjectPtr<UPrimitiveComponent> KeyAimTarget;
    TWeakObjectPtr<USceneComponent> KeyVisual;
    FFrontRoomsKeyPickupPresentation KeyPickup;
    bool bDoorKeyAnnounced = false;
    TWeakObjectPtr<APlayerController> ControlOwner;
    // In the map's own space: the title hangs the plan with the map parked, and moves the map at the start.
    FTransform Placard = FTransform::Identity;
    FTransform PlacardAnchor = FTransform::Identity;
    TWeakObjectPtr<UMaterialInterface> PlacardPrint;
    TWeakObjectPtr<UDynamicMeshComponent> KeyLine;
    frontrooms::migration::read_cue::State Read;
    float AppliedDrawn = 0.f;
    bool bLockedSheet = true;
    TArray<FFrontRoomsDoorEdgeKey, TInlineAllocator<2>> Doors;
    FFrontRoomsDoorEdgeKey TurningDoor;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> UnlockAudioDoor;
    float UnlockCancelTail = -1.f;
    float UnlockCancelPlug = 0.f;
    bool bTurningCylinder = false;
    FVector KeywayInDoor = FVector::ZeroVector;
    FVector TurningFeet = FVector::ZeroVector;
    FText Prompt;
    float GameSeconds = 0.0f;
    float TurnSeconds = 0.0f;
    int32 NextUnlockCue = 0;
    float UnlockAt = -1.0f;
    bool bActive = false;
    bool bReadGateActive = false;
    bool bFaceOnly = false;
    bool bBodyDoorMode = true;
    bool bHasPlacardPose = false;
    bool bHeldKey = false;
    bool bKeyTaken = false;
    bool bUnlocked = false;
    bool bByTerminal = false;
    bool bFloorCheck = false;
    bool bCloseUpOpen = false;
    bool bTurningKey = false;
    bool bCrackSent = false;
    bool bMoveInputHeld = false;
    bool bLookInputHeld = false;
    bool bBackLatched = false;

    bool CanMutate() const;
    bool CanOpenCloseUp() const;
    void RefreshCloseUpPlanTexture();
    bool IsFacingPlacard(FVector Eye, FVector Forward) const;
    void UpdateKeyVisual();
    void AnnounceDoorKey();
    void TickDoorKeyPickup(float WorldSeconds);
    void UpdateReadCue();
    void MarkRead();
    void EnsureOverlay(APlayerController* Player);
    void UpdatePrompt(FVector Eye, const FHitResult& Hit);
    void SetControls(APlayerController* Player);
    void CloseUpFinished();
    void TickUnlock(float DeltaSeconds);
    void EmitUnlockAudio();
};
