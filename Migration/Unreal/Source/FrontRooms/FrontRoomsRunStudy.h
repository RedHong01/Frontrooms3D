#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsSliceCharacter.h"
#include "FrontRoomsRunStudy.generated.h"

class AFrontRoomsRecedingRun;
class UBoxComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class FRONTROOMS_API AFrontRoomsRunStudyWalker : public AFrontRoomsSliceCharacter
{
    GENERATED_BODY()

protected:
    void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
    void TryGoal();
};

UCLASS()
class FRONTROOMS_API AFrontRoomsRunStudyMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsRunStudyMode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void RestartPlayer(AController* NewPlayer) override;
    void Tick(float DeltaSeconds) override;
    void TryGoal(AFrontRoomsRunStudyWalker& Walker);
    const AFrontRoomsRecedingRun* GetMechanism() const { return Mechanism.Get(); }

private:
    bool BuildStudy(bool bPhoneStrips);
    struct FStrip
    {
        TWeakObjectPtr<UStaticMeshComponent> Housing, White, Red;
        TWeakObjectPtr<USpotLightComponent> Light;
        float StrikeAt = -1.f;
    };
    TArray<FStrip> Strips;
    float LightClock = -1.f;
    float FinalSeatAt = -1.f;
    bool bGoalOpen = false;

    UPROPERTY(Transient)
    TObjectPtr<AFrontRoomsRecedingRun> Mechanism;

    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> GoalCollider;
};
