#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStructuresWalker.h"
#include "FrontRoomsStructuresSP6DryFixtures.h"
#include "FrontRoomsStructuresSP6PoolFixtures.h"
#include "FrontRoomsStructuresSP6DomeBFixtures.h"
#include "FrontRoomsStructuresSP6DomeVault.h"
#include "FrontRoomsStructuresSP6B4M.h"
#include "GameFramework/GameModeBase.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6Dome.hpp"
#include "FrontRoomsStructuresSP6DomeMode.generated.h"

class UBoxComponent;
class UFrontRoomsStructuresDryHidSession;

namespace FrontRoomsStructuresSP6
{
    namespace Source = frontrooms::migration::sp6_dome;
    inline constexpr auto MapPackage = TEXT("/Game/FrontRooms/UnityMapped/Structures_SP6_Dome");
    FVector ToWorld(Source::Vec3 Point);
    Source::Vec3 ToLocal(const FVector& Position);

    struct FScene
    {
        bool Build(UWorld& World, bool bWithApproach, int32 FirstShadowOrdinal);
        void SetRelay(bool bEnabled);
        void SetAssetsToday(bool bToday);
        void Reset();
        TWeakObjectPtr<AActor> Owner;
        TArray<TWeakObjectPtr<UBoxComponent>> RelayBlockers;
        FrontRoomsStructuresSP6DryFixtures::FState DryFixtures;
        FrontRoomsStructuresSP6PoolFixtures::FState PoolFixtures;
        FrontRoomsStructuresSP6DomeBFixtures::FState DomeB;
        FrontRoomsStructuresSP6B4M::FParts Spiral;
        FrontRoomsStructuresSP6DomeVault::FParts Vault;
    };
}

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP6DomeWalker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP6DomeWalker();
    FVector Feet() const;
    int32 SourceStop() const { return Index; }
    void ReturnToGalleryEntry() { StopAt(0); }
    void SetArrivalStop(int32 Initial) { Index=Initial; }
    bool IsRelay() const { return bRelay; }
    void SetRelayBody(bool bEnabled);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float Seconds) override;

private:
    void StopAt(int32 Stop);
    void Repeat();
    void Previous();
    void Next();
    void ToggleRelay();
    void ToggleDomeLighting();

    int32 Index = 7;
    bool bRelay = false;
};

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP6DomeMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP6DomeMode();
    void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    void RestartPlayer(AController* Player) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    int32 FirstSourceStop() const { return bWithApproach ? 0 : 5; }
    bool HasApproach() const { return bWithApproach; }
    void ToggleDomeLighting();
    void ApplyRelay(bool bRelay) { Scene.SetRelay(bRelay); }
    const FrontRoomsStructuresSP6::FScene& GetDome() const { return Scene; }

private:
    bool bWithApproach = false;
    bool bPoolAssetsToday = false;
    float PoolDipUntil = 0.f;
    TWeakObjectPtr<UFrontRoomsStructuresDryHidSession> DryHid;
    FrontRoomsStructuresSP6::FScene Scene;
};