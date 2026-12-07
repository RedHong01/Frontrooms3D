#pragma once

#include "FrontRoomsStructuresKitRow.h"
#include "FrontRoomsStructuresKitLights.h"
#include "FrontRoomsStructuresKitPresentation.h"
#include "FrontRoomsStructuresKitTileFinish.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresKitRowMode.generated.h"

UCLASS()
class AFrontRoomsStructuresKitRowWalker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresKitRowWalker();
    void CalcCamera(float DeltaSeconds,FMinimalViewInfo& View) override;
    void GoToStop(int32 Index);
    int32 GetStop() const { return Stop; }
    bool IsRelayBody() const;
    FString GetStopName() const;
    bool SetRelayBody(bool bEnabled);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float DeltaSeconds) override;

private:
    template<int32 Offset> void ChangeStop();
    void ToggleBody();
    int32 Stop=0;
};

UCLASS()
class AFrontRoomsStructuresKitRowMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresKitRowMode();
    void InitGame(const FString& MapName,const FString& Options,FString& Error) override;
    void RestartPlayer(AController* Player) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

    const FrontRoomsStructuresKitRow::FScene& GetScene() const { return Scene; }
    const auto& GetLights() const { return Lights; }
    const auto& GetPresentation() const { return Presentation; }
    const auto& GetTileFinish() const { return TileFinish; }

private:
    FrontRoomsStructuresKitRow::FScene Scene;
    FrontRoomsStructuresKitLights::FState Lights;
    FrontRoomsStructuresKitPresentation::FState Presentation;
    FrontRoomsStructuresKitTileFinish::FState TileFinish;
};
