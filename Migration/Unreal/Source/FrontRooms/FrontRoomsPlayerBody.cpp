#include "FrontRoomsPlayerBody.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSliceCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
    constexpr TCHAR MeshPath[] = TEXT("/Game/FrontRooms/PlayerBody/SM_PlayerBody.SM_PlayerBody");
    constexpr double StandingEye = 162., DeepestDrop = 20.;

    TAutoConsoleVariable<int32> CVarBody(TEXT("FrontRooms.PlayerBody"), 1,
        TEXT("Shows the player's body in reflections. 0 takes it out."));
    // The original keeps the body out of every shadow, so nobody mistakes their own shadow for the pursuer's.
    TAutoConsoleVariable<int32> CVarBodyShadow(TEXT("FrontRooms.PlayerBody.Shadow"), 0,
        TEXT("Lets the player's body cast a shadow as well. The original does not."));
}

UFrontRoomsPlayerBody::UFrontRoomsPlayerBody()
{
    PrimaryComponentTick.bCanEverTick = true;
    // After the camera of this frame is known.
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    SetUsingAbsoluteLocation(true);
    SetUsingAbsoluteRotation(true);
    SetUsingAbsoluteScale(true);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    SetOwnerNoSee(true);
    SetCastShadow(false);
    bHiddenInSceneCapture = true;
    bReceivesDecals = false;
    SetVisibility(false);
}

void UFrontRoomsPlayerBody::BeginPlay()
{
    Super::BeginPlay();
    SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet));
    if (GetStaticMesh()) return;
    UE_LOG(LogTemp, Warning, TEXT("Reflections show no player: %s is not baked."), MeshPath);
    SetComponentTickEnabled(false);
}

TOptional<UFrontRoomsPlayerBody::FPose> UFrontRoomsPlayerBody::Pose(FVector Feet, double EyeAboveFeet, FVector CameraOffset,
    const FQuat& Camera)
{
    const FVector Aside = FVector(CameraOffset.X, CameraOffset.Y, 0.).GetClampedToMaxSize(25.);
    const double Eye = EyeAboveFeet + FMath::Clamp(CameraOffset.Z, -25., 10.);
    if (StandingEye - Eye > DeepestDrop) return {};
    FVector Facing = Camera.GetForwardVector().GetSafeNormal2D();
    if (FMath::Abs(Camera.GetForwardVector().Z) > .9999) Facing = Camera.GetUpVector() * -FMath::Sign(Camera.GetForwardVector().Z);
    return FPose{Feet + Aside, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X))),
        static_cast<float>(FMath::Clamp(Eye / StandingEye, (StandingEye - DeepestDrop) / StandingEye, 1.15))};
}

void UFrontRoomsPlayerBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    const auto* Player = Cast<AFrontRoomsSliceCharacter>(GetOwner());
    const auto* Controller = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
    TOptional<FPose> Next;
    // Another view (the title, a terminal's screen) is not the player's eye, and would see the body itself.
    if (CVarBody.GetValueOnGameThread() && Controller && Controller->IsLocalController() && Controller->PlayerCameraManager &&
        Controller->GetViewTarget() == Player)
    {
        const auto& Capsule = *Player->GetCapsuleComponent();
        const FVector Feet = Capsule.GetComponentLocation() - FVector::UpVector * Capsule.GetScaledCapsuleHalfHeight();
        const FVector Eye = Player->FrontRoomsCamera->GetComponentLocation();
        const auto& View = Controller->PlayerCameraManager->GetCameraCacheView();
        Next = Pose(Feet, Eye.Z - Feet.Z, View.Location - Eye, View.Rotation.Quaternion());
    }

    if (Next.IsSet() != IsVisible()) SetVisibility(Next.IsSet());
    const bool bShadow = CVarBodyShadow.GetValueOnGameThread() != 0;
    if (CastShadow != bShadow)
    {
        SetCastShadow(bShadow);
        SetCastHiddenShadow(bShadow);
    }
    if (!Next)
    {
        Shown.Reset();
        return;
    }
    // A player who stands still leaves the traced scene alone.
    if (Shown && Shown->Feet.Equals(Next->Feet, .2) && FMath::Abs(FMath::FindDeltaAngleDegrees(Shown->Yaw, Next->Yaw)) < .2f &&
        FMath::Abs(Shown->Height - Next->Height) < .002f) return;
    Shown = Next;
    SetWorldTransform(FTransform(FRotator(0., Next->Yaw, 0.), Next->Feet, FVector(1., 1., Next->Height)));
}
