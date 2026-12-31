#include "FrontRoomsCameraJolts.h"

#include "Camera/CameraTypes.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "SceneViewExtension.h"

// The engine asks for the view point once more before it draws. Turning it there leaves the camera itself still.
class UFrontRoomsCameraJolts::FPicture final : public FWorldSceneViewExtension
{
public:
    FPicture(const FAutoRegister& Register, UWorld* World, UFrontRoomsCameraJolts* InJolts)
        : FWorldSceneViewExtension(Register, World), Jolts(InJolts) {}

    void SetupViewPoint(APlayerController* Player, FMinimalViewInfo& View) override
    {
        if (!Jolts.IsValid() || !Player || Player->GetWorld() != Jolts->GetWorld()) return;
        const FRotator Turn = Jolts->Read();
        if (!Turn.IsZero()) View.Rotation = (View.Rotation.Quaternion() * Turn.Quaternion()).Rotator();
    }

protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override
    {
        return Jolts.IsValid() && !Jolts->Read().IsZero() && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
    }

private:
    TWeakObjectPtr<UFrontRoomsCameraJolts> Jolts;
};

UFrontRoomsCameraJolts* UFrontRoomsCameraJolts::Near(const UWorld* World, FVector At, float RangeCm)
{
    const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    if (!Pawn || FVector::DistSquared2D(Pawn->GetActorLocation(), At) > FMath::Square(double(RangeCm))) return nullptr;
    return World->GetSubsystem<UFrontRoomsCameraJolts>();
}

void UFrontRoomsCameraJolts::Shake(const UWorld* World, FVector At, float RangeCm, float Degrees, float Seconds)
{
    if (auto* Self = Near(World, At, RangeCm))
    {
        Self->Jolts.Shake(Degrees, Seconds);
        Self->Show();
    }
}

void UFrontRoomsCameraJolts::Kick(const UWorld* World, FVector At, float RangeCm, float Degrees, float Seconds)
{
    if (auto* Self = Near(World, At, RangeCm))
    {
        Self->Jolts.Kick(Degrees, Seconds);
        Self->Show();
    }
}

void UFrontRoomsCameraJolts::Show()
{
    if (!Picture && GEngine) Picture = FSceneViewExtensions::NewExtension<FPicture>(GetWorld(), this);
}

FRotator UFrontRoomsCameraJolts::Read() const
{
    // A close-up that holds the world still is read without a tilt.
    if (Jolts.IsStill() || GetWorld()->IsPaused()) return FRotator::ZeroRotator;
    static const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const float Scale = Motion ? FMath::Clamp(Motion->GetFloat(), 0.f, 1.f) : 1.f;
    return Scale > 0.f ? FRotator(-Now.down * Scale, Now.right * Scale, Now.roll * Scale) : FRotator::ZeroRotator;
}

void UFrontRoomsCameraJolts::Tick(float DeltaSeconds)
{
    if (Jolts.IsStill())
    {
        Now = {};
        return;
    }
    // Unity's noise reaches a third further than the engine's.
    Now = Jolts.Tick(DeltaSeconds, [](float X, float Y)
    {
        return FMath::Clamp(1.35f * FMath::PerlinNoise2D(FVector2D(X, Y)), -1.f, 1.f);
    });
}

TStatId UFrontRoomsCameraJolts::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsCameraJolts, STATGROUP_Tickables);
}

void UFrontRoomsCameraJolts::Deinitialize()
{
    Picture.Reset();
    Jolts.Reset();
    Super::Deinitialize();
}

bool UFrontRoomsCameraJolts::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}
