#pragma once

#include "FrontRoomsStructuresSP5Scene.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontRoomsStructuresSP5Mode.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsStructuresSP5Session : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    FrontRoomsStructuresSP5::Source::State SavedState;
    int32 SavedStop = 0;
    bool bSavedToday = false;
};

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP5Walker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    void SetStartingStop(int32 Index) { StopIndex = Index; }
    int32 GetStop() const { return StopIndex; }
    void ReturnToGalleryEntry() { GoToStop(0); }
    bool IsRelayBody() const { return bRelay; }
    FVector GetFeet() const;
    FrontRoomsStructuresSP5::Source::GoalPrompt DescribeGoal() const;
    void SetRelayBody(bool bEnabled);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float Seconds) override;

private:
    void GoToStop(int32 Index);
    void RepeatStop();
    void PreviousStop();
    void NextStop();
    void ToggleRelayBody();
    void TogglePower();
    void UseGoal();

    int32 StopIndex = 0;
    bool bRelay = false;
};

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresSP5Mode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP5Mode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void RestartPlayer(AController* Player) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

    const FrontRoomsStructuresSP5::FScene& GetScene() const { return Scene; }
    FrontRoomsStructuresSP5::FScene& GetScene() { return Scene; }
    void RememberStop(int32 Index);
    bool RebuildDryAssets(AFrontRoomsStructuresSP5Walker& Walker, bool bToday);

private:
    UFrontRoomsStructuresSP5Session* GallerySession() const;
    FrontRoomsStructuresSP5::FScene Scene;
    bool bTodayAssets = false;
    bool bAuthoredLights = false;
    int32 FirstShadowOrdinal = 40;
};