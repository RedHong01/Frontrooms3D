#pragma once

#include "../../../UnrealCore/FrontRoomsStructuresHub.hpp"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresHubMode.generated.h"

class UBoxComponent;
class UGameViewportClient;
class UInputComponent;
class STextBlock;
class SWidget;

UCLASS()
class AFrontRoomsStructuresHubWalker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresHubWalker();
    bool SetRelayBody(bool bEnabled);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    void UsePad();
    void ResetToSpawn();
};

UCLASS()
class AFrontRoomsStructuresHubMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresHubMode();
    void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
    void RestartPlayer(AController* Player) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Select(int32 Key,bool bNumberedEntry=false);
    void Use(AFrontRoomsStructuresHubWalker& Player);
    void RestartAtGallerySpawn(AFrontRoomsStructuresHubWalker& Pawn);
    const AActor* GetHall() const { return Hall; }

private:
    int32 CurrentPad(AFrontRoomsStructuresHubWalker& Pawn) const;
    void SetPrompt(const FString& Value);
    bool Build();

    UPROPERTY(Transient)
    TObjectPtr<AActor> Hall;
    TStaticArray<TWeakObjectPtr<UBoxComponent>,9> Pads;
    TSharedPtr<SWidget> PromptRoot;
    TSharedPtr<STextBlock> Prompt;
    TWeakObjectPtr<UGameViewportClient> PromptViewport;
    FString Notice;
    double NoticeUntil=0.;
    FrontRoomsStructuresSP3::FLighting Lighting{0, {frontrooms::migration::structures_hub::Site.x, frontrooms::migration::structures_hub::Site.y, frontrooms::migration::structures_hub::Site.z}, 0};
};
