#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP6DomeBFixtures.hpp"

class ULocalLightComponent;
class USceneComponent;
class UStaticMeshComponent;
namespace FrontRoomsStructuresSP6DryFixtures { class FState; }
namespace FrontRoomsStructuresSP6PoolFixtures { class FState; }

namespace FrontRoomsStructuresSP6DomeBFixtures
{
    namespace Source=frontrooms::migration::sp6_dome_b;
    namespace Policy=frontrooms::migration::structures_sp3::lighting;

    inline const FName ATag(TEXT("FrontRooms.SP6.Dome.A.Swapped"));
    inline const FName AArtTag(TEXT("FrontRooms.SP6.Dome.A.SwappedHardware"));
    inline const FName SharedTag(TEXT("FrontRooms.SP6.Dome.Shared"));
    inline const FName SharedOculusTag(TEXT("FrontRooms.SP6.Dome.Shared.Oculus"));
    inline const FName BTag(TEXT("FrontRooms.SP6.Dome.B.Light"));
    inline const FName SouthernTag(TEXT("FrontRooms.SP6.Dome.B.South"));
    inline const FName HardwareTag(TEXT("FrontRooms.SP6.Dome.B.Hardware"));
    inline const FName DiffuserTag(TEXT("FrontRooms.SP6.Dome.B.Diffuser"));

    struct FFixture
    {
        Source::Lamp SourceLamp{};
        int32 ShadowOrdinal=INDEX_NONE;
        float PeakCandela=0.f;
        TWeakObjectPtr<ULocalLightComponent> Light;
        TWeakObjectPtr<UStaticMeshComponent> Housing,Lens;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal=40);
        bool HandleKey(FKey Key, FrontRoomsStructuresSP6DryFixtures::FState& Dry,
            FrontRoomsStructuresSP6PoolFixtures::FState& Pool, FVector Eye, bool bCurrent=true, bool bForceCapture=false);
        void Tick(float DeltaSeconds,FVector Eye,bool bCurrent=true,bool bForceCapture=false);
        // Reset the two A hosts with this owning scene. To turn B off while the scene stays alive, use HandleKey.
        void Reset();

        bool IsBEnabled() const { return bEnabled; }
        TConstArrayView<FFixture> Fixtures() const { return MakeArrayView(Lamps); }
        TConstArrayView<TWeakObjectPtr<UStaticMeshComponent>> Arms() const { return MakeArrayView(WallArms); }
        UStaticMeshComponent* Diffuser() const { return OculusPanel.Get(); }
        const FString& GetError() const { return Error; }

    private:
        TArray<FFixture> Lamps;
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Hardware,WallArms;
        TWeakObjectPtr<UStaticMeshComponent> OculusPanel;
        Policy::Clock Clock;
        bool bEnabled=false,bLastCurrent=false,bLastForce=false;
        FString Error;
    };
}
