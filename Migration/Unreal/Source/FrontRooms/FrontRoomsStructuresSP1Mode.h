#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStructuresSP1Scene.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresSP1Mode.generated.h"

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP1Walker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP1Walker();
    void GoToStop(int32 Index);
    void UseSlide();
    void ToggleRelayBody();
    const FrontRoomsStructuresSP1::Source::Ride& Slide() const { return Ride; }
    int32 GetStop() const { return StopIndex; }
    bool IsRelay() const { return bRelay; }
    FVector GetSlideFeet() const;
    void SetRelayBody(bool bEnabled);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    bool RouteStructuresLook(float, float) override;
    bool IsStructuresMotionOwned() const override { return Ride.IsRiding(); }

private:
    void RepeatStop();
    void PreviousStop();
    void NextStop();
    void Apply(const FrontRoomsStructuresSP1::Source::Pose& Pose);
    void SetPose(const FVector& Feet, const FRotator& Rotation);

    FrontRoomsStructuresSP1::Source::Ride Ride;
    int32 StopIndex = 0;
    bool bRelay = false;
    uint8 CollisionBeforeRide = 0;
    uint64 LastRideMouseFrame = TNumericLimits<uint64>::Max();
};

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP1Mode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP1Mode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void RestartPlayer(AController* Player) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

    float ReadPoolMains() const;
    const FrontRoomsStructuresSP1::Source::Path& GetPath() const { return Path; }
    const FrontRoomsStructuresSP1::FScene& GetScene() const { return Scene; }
    void UpdateSlideView(const AFrontRoomsStructuresSP1Walker& Walker, bool bRed, float DeltaSeconds);
    void SetRelayBody(bool bRelay) { Scene.SetRelayBody(bRelay); }

private:
    FrontRoomsStructuresSP1::Source::Path Path;
    FrontRoomsStructuresSP1::FScene Scene;
    TWeakObjectPtr<UFrontRoomsStructuresDryHidSession> DryHid;
};
