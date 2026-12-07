#include "FrontRoomsStructuresWalker.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

AFrontRoomsStructuresWalker::AFrontRoomsStructuresWalker()
{
    EnableAuthoredMovement();
    bUseControllerRotationYaw = true;
    auto* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->MaxStepHeight = 30.f;
    Movement->SetWalkableFloorAngle(45.f);
    GetCapsuleComponent()->SetCapsuleSize(30.f, 87.5f);
    FrontRoomsCamera->SetRelativeLocation(FVector(0., 0., 74.5));
    FrontRoomsCamera->SetFieldOfView(108.5f);
    FrontRoomsCamera->bOverrideAspectRatioAxisConstraint = true;
    FrontRoomsCamera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
}

void AFrontRoomsStructuresWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    FrontRoomsStructuresGallery::BindTravelInput(*Input,*this);
    Input->BindAxisKey(EKeys::MouseX, this, &AFrontRoomsStructuresWalker::Turn);
    Input->BindAxisKey(EKeys::MouseY, this, &AFrontRoomsStructuresWalker::Look);
    if (auto* Player = Cast<APlayerController>(GetController()); Player && Player->PlayerCameraManager)
    {
        Player->PlayerCameraManager->ViewPitchMin = -75.f;
        Player->PlayerCameraManager->ViewPitchMax = 75.f;
    }
}

void AFrontRoomsStructuresWalker::MoveForward(float Value)
{
    KeyboardAxes.X = Value;
}

void AFrontRoomsStructuresWalker::MoveRight(float Value)
{
    KeyboardAxes.Y = Value;
}

void AFrontRoomsStructuresWalker::Turn(float Value)
{
    if (!RouteStructuresLook(Value, 0.f)) AddControllerYawInput(Value);
}

void AFrontRoomsStructuresWalker::Look(float Value)
{
    if (!RouteStructuresLook(0.f, Value)) AddControllerPitchInput(-Value);
}

void AFrontRoomsStructuresWalker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsStructuresMotionOwned()) return;
    FVector2D Move = KeyboardAxes;
    if (const auto* Player = Cast<APlayerController>(GetController()))
    {
        Move.X += int32(Player->IsInputKeyDown(EKeys::Up)) - int32(Player->IsInputKeyDown(EKeys::Down));
        Move.Y += int32(Player->IsInputKeyDown(EKeys::Right)) - int32(Player->IsInputKeyDown(EKeys::Left));
    }
    Super::MoveForward(static_cast<float>(Move.X));
    Super::MoveRight(static_cast<float>(Move.Y));
    AdvanceAuthoredMovement(DeltaSeconds, false, false, false);
}
