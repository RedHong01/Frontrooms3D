#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"
#include "FrontRoomsSliceCharacter.generated.h"

class UCameraComponent;
class UFrontRoomsPlayerRunMeter;
class UFrontRoomsPlayerAudioComponent;
class UFrontRoomsGradeVolume;
class UFrontRoomsPlayerBody;

/**
 * First playable movement slice for the migration.
 *
 * The input names are deliberately backed by DefaultInput.ini rather than
 * generated assets so the slice can run immediately in a fresh checkout.
 */
UCLASS(BlueprintType)
class FRONTROOMS_API AFrontRoomsSliceCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AFrontRoomsSliceCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FrontRooms|Movement", meta = (ClampMin = "0.0"))
    float WalkSpeed = 300.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FrontRooms|Movement", meta = (ClampMin = "0.0"))
    float SprintSpeed = 480.0f;

    UPROPERTY(BlueprintReadOnly, Category = "FrontRooms|Movement")
    bool bSprinting = false;

    UPROPERTY(BlueprintReadOnly, Category = "FrontRooms|Movement")
    FVector2D LastMoveInput = FVector2D::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FrontRooms|Camera")
    TObjectPtr<UCameraComponent> FrontRoomsCamera;

    /** The look wherever no zone sets its own. A volume, because a camera's own settings would override every zone. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FrontRooms|Camera")
    TObjectPtr<UFrontRoomsGradeVolume> BaseLook;

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Movement")
    virtual void MoveForward(float Value);

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Movement")
    virtual void MoveRight(float Value);

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Movement")
    void StartSprint();

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Movement")
    void StopSprint();

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Movement")
    float GetCurrentMoveSpeed() const;

    float GetPlayerStamina01() const { return AuthoredMovement.Stamina01(); }
    bool IsPlayerWinded() const { return AuthoredMovement.Winded(); }
    frontrooms::migration::PlayerGait GetPlayerGait() const;
    int32 GetStaminaFilledSegments() const { return AuthoredMovement.Segments(); }
    bool IsStaminaMeterVisible() const { return bUseAuthoredMovement && AuthoredMovement.MeterVisible(); }
    FVector2D GetPlayerMoveIntent() const;
    void SetTouchLocomotion(FVector2D Move, bool bSprintHeld);
    UFrontRoomsPlayerAudioComponent* GetPlayerAudio() const { return PlayerAudio; }

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Run")
    void BeginRunPressed();

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Run")
    void TogglePausePressed();

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Run")
    void InteractPressed();

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Run")
    void PickupKeyPressed();

protected:
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void EnableAuthoredMovement();
    bool IsSprintInputHeld() const;
    void AdvanceAuthoredMovement(float DeltaSeconds, bool bPhoneSlow, bool bBlockMovement, bool bFreezeClock);
    virtual float AdjustAuthoredMove(const frontrooms::migration::PlayerMoveFrame& Frame, float DeltaSeconds, bool bHeld);

private:
    UPROPERTY(Transient)
    TObjectPtr<UFrontRoomsPlayerRunMeter> RunMeter;

    UPROPERTY(VisibleAnywhere, Category = "FrontRooms|Audio")
    TObjectPtr<UFrontRoomsPlayerAudioComponent> PlayerAudio;

    /** Only reflections show it. */
    UPROPERTY(VisibleAnywhere, Category = "FrontRooms|Camera")
    TObjectPtr<UFrontRoomsPlayerBody> ReflectedBody;

    frontrooms::migration::PlayerMovement AuthoredMovement;
    FVector2D KeyMove = FVector2D::ZeroVector;
    FVector2D StickMove = FVector2D::ZeroVector;
    FVector2D TouchMove = FVector2D::ZeroVector;
    bool bTouchSprintHeld = false;
    bool bUseAuthoredMovement = false;
    bool bSprintRequested = false;

    void MoveStick(float Value);
    void UpdateRunMeter(bool bVisible);
    void RefreshMoveSpeed();
};
