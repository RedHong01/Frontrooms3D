#include "FrontRoomsStructuresGalleryWalkerBody.h"

#include "FrontRoomsSliceCharacter.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

namespace FrontRoomsStructuresGalleryWalkerBody
{
    namespace
    {
        bool SetRelayBody(AFrontRoomsSliceCharacter& Walker,bool bRelay)
        {
            auto* Camera=Walker.FrontRoomsCamera.Get();
            if (!Camera) return false;
            auto& Capsule=*Walker.GetCapsuleComponent();
            // Unity changes the capsule about the same feet and keeps the Scene 4 camera at the player's eye.
            const float Half=bRelay?102.5f:87.5f;
            const float Shift=(Half-Capsule.GetUnscaledCapsuleHalfHeight())*Capsule.GetShapeScale();
            Walker.SetActorLocation(Walker.GetActorLocation()+FVector::UpVector*Shift,false,nullptr,ETeleportType::TeleportPhysics);
            Capsule.SetCapsuleHalfHeight(Half,true);
            auto Eye=Camera->GetRelativeLocation();
            Eye.Z=162.f-Half;
            Camera->SetRelativeLocation(Eye);
            return true;
        }
    }

    void Bind(UInputComponent& Input,AFrontRoomsSliceCharacter& Walker)
    {
        const auto* World=Walker.GetWorld();
        if (!World || !World->URL.HasOption(TEXT("StructuresGallery"))) return;
        FInputKeyBinding Toggle(FInputChord(EKeys::C),IE_Pressed);
        Toggle.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(&Walker,[&Walker]
        {
            SetRelayBody(Walker,!FrontRoomsStructuresGallery::IsRelayBody(Walker));
        });
        Input.KeyBindings.Add(MoveTemp(Toggle));
    }

    void Restore(AFrontRoomsSliceCharacter& Walker)
    {
        FrontRoomsStructuresGallery::RestoreRelayArrival(Walker,[&]{return SetRelayBody(Walker,true);});
    }
}
