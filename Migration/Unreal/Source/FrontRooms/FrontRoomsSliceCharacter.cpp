#include "FrontRoomsSliceCharacter.h"

#include "FrontRoomsGrade.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsSliceGameMode.h"
#include "FrontRoomsPlayerRunMeter.h"
#include "FrontRoomsPlayerAudio.h"
#include "FrontRoomsPlayerBody.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopKeyboardProfile.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"

AFrontRoomsSliceCharacter::AFrontRoomsSliceCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

    PlayerAudio = CreateDefaultSubobject<UFrontRoomsPlayerAudioComponent>(TEXT("FrontRoomsPlayerAudio"));
    FrontRoomsCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FrontRoomsCamera"));
    FrontRoomsCamera->SetupAttachment(GetCapsuleComponent());
    FrontRoomsCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
    FrontRoomsCamera->bUsePawnControlRotation = true;

    BaseLook = CreateDefaultSubobject<UFrontRoomsGradeVolume>(TEXT("BaseLook"));
    BaseLook->SetupAttachment(GetCapsuleComponent());
    BaseLook->SetLook(FrontRoomsGrade::EZone::Level0);

    ReflectedBody = CreateDefaultSubobject<UFrontRoomsPlayerBody>(TEXT("ReflectedBody"));
    ReflectedBody->SetupAttachment(GetCapsuleComponent());
}

void AFrontRoomsSliceCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    check(PlayerInputComponent);

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AFrontRoomsSliceCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AFrontRoomsSliceCharacter::MoveRight);
    if (bUseAuthoredMovement)
    {
        PlayerInputComponent->BindAxisKey(EKeys::Gamepad_LeftY, this, &AFrontRoomsSliceCharacter::MoveStick);
        PlayerInputComponent->BindAxisKey(EKeys::Gamepad_LeftX, this, &AFrontRoomsSliceCharacter::MoveStick);
    }
    else
    {
        PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AFrontRoomsSliceCharacter::StartSprint);
        PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AFrontRoomsSliceCharacter::StopSprint);
    }
    PlayerInputComponent->BindAction(TEXT("BeginRun"), IE_Pressed, this, &AFrontRoomsSliceCharacter::BeginRunPressed);
    PlayerInputComponent->BindAction(TEXT("TogglePause"), IE_Pressed, this, &AFrontRoomsSliceCharacter::TogglePausePressed);
    PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &AFrontRoomsSliceCharacter::InteractPressed);
    PlayerInputComponent->BindAction(TEXT("PickupKey"), IE_Pressed, this, &AFrontRoomsSliceCharacter::PickupKeyPressed);
}

void AFrontRoomsSliceCharacter::MoveForward(float Value)
{
    if (bUseAuthoredMovement)
    {
        KeyMove.X = FMath::Clamp(Value, -1.0f, 1.0f);
        LastMoveInput = GetPlayerMoveIntent();
        return;
    }
    LastMoveInput.X = FMath::Clamp(Value, -1.0f, 1.0f);
    if (!FMath::IsNearlyZero(Value))
    {
        AddMovementInput(GetActorForwardVector(), Value);
    }
}

void AFrontRoomsSliceCharacter::MoveRight(float Value)
{
    if (bUseAuthoredMovement)
    {
        KeyMove.Y = FMath::Clamp(Value, -1.0f, 1.0f);
        LastMoveInput = GetPlayerMoveIntent();
        return;
    }
    LastMoveInput.Y = FMath::Clamp(Value, -1.0f, 1.0f);
    if (!FMath::IsNearlyZero(Value))
    {
        AddMovementInput(GetActorRightVector(), Value);
    }
}

void AFrontRoomsSliceCharacter::StartSprint()
{
    if (bUseAuthoredMovement)
    {
        bSprintRequested = true;
        return;
    }
    bSprinting = true;
    RefreshMoveSpeed();
}

void AFrontRoomsSliceCharacter::StopSprint()
{
    if (bUseAuthoredMovement)
    {
        bSprintRequested = false;
        return;
    }
    bSprinting = false;
    RefreshMoveSpeed();
}

void AFrontRoomsSliceCharacter::BeginRunPressed()
{
    if (AFrontRoomsSliceGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsSliceGameMode>() : nullptr)
    {
        Mode->BeginRun(Mode->Seed);
    }
}

void AFrontRoomsSliceCharacter::TogglePausePressed()
{
    if (AFrontRoomsSliceGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsSliceGameMode>() : nullptr)
    {
        Mode->TogglePause();
    }
}

void AFrontRoomsSliceCharacter::InteractPressed()
{
    if (AFrontRoomsSliceGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsSliceGameMode>() : nullptr)
    {
        Mode->TryInteractDoor();
    }
}

void AFrontRoomsSliceCharacter::PickupKeyPressed()
{
    if (AFrontRoomsSliceGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsSliceGameMode>() : nullptr)
    {
        Mode->PickupKey();
    }
}

float AFrontRoomsSliceCharacter::GetCurrentMoveSpeed() const
{
    return GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : 0.0f;
}

void AFrontRoomsSliceCharacter::EnableAuthoredMovement()
{
    bUseAuthoredMovement = true;
    PlayerAudio->Enable();
    WalkSpeed = frontrooms::migration::PlayerMovement::WalkCm;
    SprintSpeed = frontrooms::migration::PlayerMovement::RunCm;
    if (auto* Movement = GetCharacterMovement())
    {
        // The authored gait queues the combined input on the pawn tick, before physics consumes it.
        Movement->bTickBeforeOwner = false;
        PrimaryActorTick.RemovePrerequisite(Movement, Movement->PrimaryComponentTick);
        Movement->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);
    }
    RefreshMoveSpeed();
}

FVector2D AFrontRoomsSliceCharacter::GetPlayerMoveIntent() const
{
    if (!bUseAuthoredMovement) return LastMoveInput;
    const FVector2D Physical = KeyMove.IsNearlyZero() ? StickMove : KeyMove;
    return Physical.SizeSquared() > TouchMove.SizeSquared() ? Physical : TouchMove;
}

void AFrontRoomsSliceCharacter::SetTouchLocomotion(FVector2D Move, bool bSprintHeld)
{
    TouchMove = Move.GetClampedToMaxSize(1.0);
    bTouchSprintHeld = bSprintHeld;
    if (bUseAuthoredMovement) LastMoveInput = GetPlayerMoveIntent();
}

void AFrontRoomsSliceCharacter::MoveStick(float)
{
    // One round dead zone for both axes, as the right stick has: the engine's own cuts each axis alone and bends a slanted walk.
    const auto* Player = Cast<APlayerController>(GetController());
    const UPlayerInput* Input = Player ? Player->PlayerInput.Get() : nullptr;
    const FVector2D Tilt = Input ? FrontRoomsLookPreferences::StickTilt(
        {Input->GetRawKeyValue(EKeys::Gamepad_LeftX), Input->GetRawKeyValue(EKeys::Gamepad_LeftY)}) : FVector2D::ZeroVector;
    StickMove = {Tilt.Y, Tilt.X};
    LastMoveInput = GetPlayerMoveIntent();
}

frontrooms::migration::PlayerGait AFrontRoomsSliceCharacter::GetPlayerGait() const
{
    using frontrooms::migration::PlayerGait;
    if (bUseAuthoredMovement) return AuthoredMovement.Gait();
    if (LastMoveInput.IsNearlyZero()) return PlayerGait::Still;
    return bSprinting ? PlayerGait::Run : PlayerGait::Walk;
}

bool AFrontRoomsSliceCharacter::IsSprintInputHeld() const
{
    if (bSprintRequested || bTouchSprintHeld) return true;
    const auto* Player = Cast<APlayerController>(GetController());
    namespace Keyboard = FrontRoomsDesktopKeyboardProfile;
    namespace Pad = FrontRoomsDesktopPadBinding;
    const FKey& FixedKeyboardSprint = (PLATFORM_MAC || PLATFORM_IOS) ? EKeys::RightAlt : EKeys::RightControl;
    return Player && (Player->IsInputKeyDown(Keyboard::Key(Player, Keyboard::EAction::Sprint)) ||
        Player->IsInputKeyDown(FixedKeyboardSprint) || Player->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick) ||
        Player->IsInputKeyDown(Pad::Key(Player, Pad::EAction::Sprint)));
}

void AFrontRoomsSliceCharacter::AdvanceAuthoredMovement(float DeltaSeconds, bool bPhoneSlow, bool bBlockMovement, bool bFreezeClock)
{
    if (!bUseAuthoredMovement) return;
    const APlayerController* Player = Cast<APlayerController>(GetController());
    namespace Keyboard = FrontRoomsDesktopKeyboardProfile;
    const bool bSlowInput = Player && (Player->IsInputKeyDown(Keyboard::Key(Player, Keyboard::EAction::Slow)) ||
        Player->IsInputKeyDown(EKeys::RightShift));
    LastMoveInput = GetPlayerMoveIntent();
    const frontrooms::migration::PlayerMoveInput Input{ static_cast<float>(LastMoveInput.X), static_cast<float>(LastMoveInput.Y),
        IsSprintInputHeld(), bSlowInput, bPhoneSlow, bBlockMovement, bFreezeClock };
    const auto Move = AuthoredMovement.Advance(Input, DeltaSeconds);
    bSprinting = Move.gait == frontrooms::migration::PlayerGait::Run;

    const float Scale = AdjustAuthoredMove(Move, DeltaSeconds, bBlockMovement || bFreezeClock);
    if (UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        const float Speed = Move.speedCm > 0.f ? Move.speedCm : bPhoneSlow ? frontrooms::migration::PlayerMovement::SlowCm : WalkSpeed;
        Movement->MaxWalkSpeed = Speed * Scale;
        if (Scale <= 0.f) Movement->StopMovementImmediately();
    }
    if (Scale > 0.f && Move.gait != frontrooms::migration::PlayerGait::Still && DeltaSeconds > 0.f)
        AddMovementInput(GetActorForwardVector() * Move.forward + GetActorRightVector() * Move.right);
    UpdateRunMeter(!bFreezeClock && IsStaminaMeterVisible());
}

float AFrontRoomsSliceCharacter::AdjustAuthoredMove(const frontrooms::migration::PlayerMoveFrame&, float, bool)
{
    return 1.f;
}

void AFrontRoomsSliceCharacter::UpdateRunMeter(bool bVisible)
{
    if (bVisible && !RunMeter && FApp::CanEverRender())
    {
        if (auto* Player = Cast<APlayerController>(GetController()); Player && Player->GetLocalPlayer())
        {
            RunMeter = CreateWidget<UFrontRoomsPlayerRunMeter>(Player, UFrontRoomsPlayerRunMeter::StaticClass());
            if (RunMeter) RunMeter->AddToPlayerScreen(8);
        }
    }
    if (RunMeter) RunMeter->SetMeterState(bVisible, GetStaminaFilledSegments());
}

void AFrontRoomsSliceCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (RunMeter) RunMeter->RemoveFromParent();
    RunMeter = nullptr;
    Super::EndPlay(EndPlayReason);
}

void AFrontRoomsSliceCharacter::RefreshMoveSpeed()
{
    if (UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        Movement->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;
    }
}
