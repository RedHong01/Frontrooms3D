#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsAirAnalytic.h"

class AActor;
class ULocalLightComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

namespace FrontRoomsTitleAir
{
    class FState final
    {
    public:
        void SetAmbientTone(UPostProcessComponent& Presentation, UMaterialInstanceDynamic* Material);
        void BeginFrame(const frontrooms::migration::TitleLightGate& Gate);
        void AddLamp(AActor& Owner, ULocalLightComponent* Light, UPrimitiveComponent* Lens, bool bTroffer, float UnityIntensity);
        void FinishFrame(USceneComponent& Root, FVector Eye, bool bUseMapView);
        void Reset(AActor& Owner);
        const TSharedPtr<FrontRoomsAirAnalytic::FTitleFrame>& Frame() const { return Air; }
        int32 LampCount() const { return View ? View->LampCount() : 0; }
        int32 WorldMoteCount() const { return View ? View->WorldMoteCount() : 0; }
        int32 LitShaftCount() const { return LitShafts; }

    private:
        struct FShaft
        {
            TWeakObjectPtr<UStaticMeshComponent> Volume;
            double Seen = 0.;
            bool bLit = false;
        };

        TSharedPtr<FrontRoomsAirAnalytic::FTitleFrame> Air;
        TSharedPtr<FrontRoomsAirAnalytic::FView> View;
        TMap<TWeakObjectPtr<USpotLightComponent>, FShaft> Shafts;
        int32 LitShafts = 0;
    };
}
