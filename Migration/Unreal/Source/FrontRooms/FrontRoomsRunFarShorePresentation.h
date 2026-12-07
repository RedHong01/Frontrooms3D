#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreOptics.hpp"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPostProcessComponent;
class USceneComponent;
class USpotLightComponent;

namespace FrontRoomsRunFarShore
{
    namespace Source=frontrooms::migration::run_recede::far_shore;

    inline constexpr TCHAR MaterialRoot[]=TEXT("/Game/FrontRooms/RuntimeMaterials/RunFarShore");
    inline constexpr TCHAR MacroScale[]=TEXT("FarShoreToneDirtScale");
    inline constexpr TCHAR ProjectOffset[]=TEXT("FarShoreWorldDatumCm");

    FString MaterialPath(const TCHAR* Name);
    UMaterialInterface* LoadFinish(const FString& SourceName,const TCHAR* Mode);

    class FPresentation
    {
    public:
        bool Build(AActor& Owner,USceneComponent& Corridor);
        void Tick(float Delta,const Source::Cycle& Cycle,const Source::Events& Events,bool bReduce);
        void Reset(const Source::Cycle& Cycle);
        void Shutdown();

    private:
        struct FLamp
        {
            TWeakObjectPtr<USceneComponent> Root;
            TWeakObjectPtr<USceneComponent> Pivot;
            TWeakObjectPtr<USpotLightComponent> Spot;
        };

        void Drive(const Source::Cycle& Cycle);
        Source::WorkLights Dynamics;
        float Time=0.f;
        FLamp Work[Source::LampCount];
        TWeakObjectPtr<USpotLightComponent> Bounce[Source::BounceCount];
        TWeakObjectPtr<UPostProcessComponent> Ambient;
        TArray<TWeakObjectPtr<USceneComponent>> Owned;
    };

#if WITH_EDITOR
    bool BakeOptics();
#endif
}
