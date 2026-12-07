#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "Engine/World.h"

void AFrontRoomsCampaignController::UpdateRotation(float DeltaSeconds)
{
    const FVector2D Touch = KeyTouchLook;
    KeyTouchLook = FVector2D::ZeroVector;
    const double PlayerPitch = RotationInput.Pitch;
    float Assist = 0.f;
    if (auto* World = GetWorld(); World && !World->IsPaused() && !IsLookInputIgnored() &&
        GetPawn() && GetViewTarget() == GetPawn())
    {
        const auto* Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
        if (auto* Map = Mode && !Mode->IsCampaignPaused() ? Mode->GetRuntimeWorld() : nullptr)
        {
            auto* Gate = Map->GetReception();
            auto* Exit = Map->GetExitInteraction();
            const auto* Station = Map->GetOpeningStation();
            const auto* Tv = Station ? Station->Television.Get() : nullptr;
            if (!Map->IsRelayCaught() && !Gate->IsCloseUpOpen() && (!Tv || !Tv->IsWatching()))
            {
                const float LookDegrees = static_cast<float>(FMath::Abs(RotationInput.Yaw + Touch.X) +
                    FMath::Abs(PlayerPitch + Touch.Y));
                Assist = Gate->IsDoorKeyPresenting() ? Gate->StepKeyAim(DeltaSeconds, LookDegrees)
                    : Exit->StepKeyAim(DeltaSeconds, LookDegrees);
            }
        }
    }
    if (Assist == 0.f)
    {
        Super::UpdateRotation(DeltaSeconds);
        return;
    }
    RotationInput.Pitch = PlayerPitch + Assist;
    Super::UpdateRotation(DeltaSeconds);
    RotationInput.Pitch = PlayerPitch;
}
