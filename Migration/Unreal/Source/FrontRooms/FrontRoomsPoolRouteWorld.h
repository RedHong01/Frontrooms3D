#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsSliceCharacter.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsPoolRouteWorld.generated.h"

class APlayerController;
class UDynamicMeshComponent;
class USceneComponent;

namespace frontrooms::migration::pool_rings { class RouteState; }
namespace FrontRoomsPoolRouteWater { class FRingFrame; }
namespace FrontRoomsPoolReflection { class FBinding; }
namespace FrontRoomsPoolPlanarRoute { class FState; }
namespace FrontRoomsPoolFixtureScene { class FState; }
namespace FrontRoomsPoolNicheScene { class FState; }
namespace FrontRoomsPoolNicheThrow { class FState; }
namespace FrontRoomsPoolValanceScene { class FState; }
namespace FrontRoomsPoolWallBoxScene { class FState; }

/** The opt-in Structures district. Variants are authored pool plans, built as native meshes on load. */
UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsPoolRouteWorld : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsPoolRouteWorld();

    bool SetPlans(FString InVariantA, FString InVariantB, FString& Error);
    bool SetNativeSources(FString InLibrary, FString InCatalog, int32 Requested, FString& Error);
    bool VerifyNativeFixtures(const FrontRoomsPoolRoute::FPlan& A, const FrontRoomsPoolRoute::FPlan& B, FString& Error) const;
    bool PrepareNativeSeed(TOptional<int32> Requested, FString& Error);
    bool BuildVariant(int32 Variant, FString& Error, TOptional<int32> RequiredSeed = {});
    bool StandAt(APlayerController& Controller, int32 FocusIndex);
    void ChangeStop(APlayerController& Controller, int32 Delta);
    void ChangeVariant(APlayerController& Controller);
    void UseDoor(APlayerController& Controller) const;
    FTransform FocusTransform() const;
    const FrontRoomsPoolRoute::FPlan* CurrentPlan() const { return Plan.Get(); }
    const FrontRoomsPoolValanceScene::FState* CurrentValances() const { return Valances.Get(); }
    const FrontRoomsPoolFixtureScene::FState* CurrentFixtures() const { return Fixtures.Get(); }
    const FrontRoomsPoolNicheScene::FState* CurrentNiches() const { return Niches.Get(); }
    const frontrooms::migration::pool_rings::RouteState* CurrentWaterRipples() const { return WaterRipples.Get(); }
#if WITH_DEV_AUTOMATION_TESTS
    const FrontRoomsPoolPlanarRoute::FState* CurrentPlanarReflection() const { return PlanarRoute.Get(); }
#endif

protected:
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ClearWallBoxes();
    void BuildWallBoxes(const FrontRoomsPoolRoute::FPlan& Next);
    void TickWaterRipples(const APlayerController& Controller, const ACharacter& Character, float DeltaSeconds, bool bReduceMotion);
    void TickPlanarReflections(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> RouteRoot;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDynamicMeshComponent> SurfaceMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDynamicMeshComponent> WaterMesh;

    UPROPERTY(Transient)
    TObjectPtr<UDynamicMeshComponent> PlanarReceiverMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDynamicMeshComponent> CollisionMesh;

    UPROPERTY()
    FString VariantA;

    UPROPERTY()
    FString VariantB;

    UPROPERTY()
    FString NativeModuleLibrary;

    UPROPERTY()
    FString NativeMapCatalog;

    UPROPERTY()
    int32 DefaultNativeSeed = 0;

    TOptional<int32> BuiltNativeRequest;
    TSharedPtr<FrontRoomsPoolRoute::FPlan> NativeVariants[2];
    TSharedPtr<FrontRoomsPoolRoute::FPlan> Plan;
    TArray<TWeakObjectPtr<AActor>> RouteActors;
    TArray<TWeakObjectPtr<USceneComponent>> RouteLights;
    TArray<TWeakObjectPtr<USceneComponent>> WallBoxRoots;
    TArray<TSharedPtr<FrontRoomsPoolWallBoxScene::FState>> WallBoxes;
    TSharedPtr<FrontRoomsPoolValanceScene::FState> Valances;
    TSharedPtr<FrontRoomsPoolFixtureScene::FState> Fixtures;
    TSharedPtr<FrontRoomsPoolNicheScene::FState> Niches;
    TSharedPtr<FrontRoomsPoolNicheThrow::FState> NicheThrow;
    TSharedPtr<frontrooms::migration::pool_rings::RouteState> WaterRipples;
    TSharedPtr<FrontRoomsPoolRouteWater::FRingFrame> WaterRingFrame;
    TSharedPtr<FrontRoomsPoolReflection::FBinding> ExperimentalProbes;
    TSharedPtr<FrontRoomsPoolPlanarRoute::FState> PlanarRoute;
    FDelegateHandle PlanarTickHandle;
    int32 CurrentFocus = INDEX_NONE;
};

UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsPoolRouteWalker : public AFrontRoomsSliceCharacter
{
    GENERATED_BODY()

public:
    explicit AFrontRoomsPoolRouteWalker(const FObjectInitializer& ObjectInitializer);

protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float DeltaSeconds) override;

private:
    void TurnRoute(float Amount);
    void LookRoute(float Amount);
    void NextStop();
    void PreviousStop();
    void ToggleVariant();
    void InteractRoute();
};

UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsPoolRouteGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsPoolRouteGameMode();

    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void RestartPlayer(AController* NewPlayer) override;
    AFrontRoomsPoolRouteWorld* GetRoute() const { return Route.Get(); }

private:
    TWeakObjectPtr<AFrontRoomsPoolRouteWorld> Route;
};
