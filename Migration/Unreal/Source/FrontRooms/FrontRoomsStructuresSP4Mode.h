#pragma once

#include "FrontRoomsStructuresSP4.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresSP4Mode.generated.h"

namespace FrontRoomsStructuresSP4
{
    inline constexpr TCHAR DryMapPath[]=TEXT("/Game/FrontRooms/Structures/SP4/Scene4_SP4_OfficeDry");
}

UCLASS()
class AFrontRoomsSP4Walker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsSP4Walker();
    void CalcCamera(float DeltaSeconds,FMinimalViewInfo& OutResult) override;
    bool IsRelayBody() const;
    bool SetRelayBody(bool bEnabled);

protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    void PreviousStop();
    void NextStop();
    void RepeatStop();
    void ToggleBody();
};

UCLASS()
class AFrontRoomsStructuresSP4Mode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP4Mode();
    void InitGame(const FString& Map,const FString& Options,FString& Error) override;
    void RestartPlayer(AController* Player) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

    void Step(AFrontRoomsSP4Walker& Walker,int32 Direction);
    void Repeat(AFrontRoomsSP4Walker& Walker);
    int32 GetStop() const { return StopIndex; }
    FString GetStopName() const;
    const FrontRoomsStructuresSP4::FScene& GetScene() const { return Scene; }

#if WITH_DEV_AUTOMATION_TESTS
    struct FAuthoredPlacement
    {
        FVector Feet=FVector::ZeroVector;
        FVector Eye=FVector::ZeroVector;
        FRotator Control=FRotator::ZeroRotator;
        int32 Stop=INDEX_NONE;
        bool bInitialOverlap=false;
    };
    const FAuthoredPlacement& GetAuthoredPlacement() const { return LastPlacement; }
#endif

private:
    void Visit(AFrontRoomsSP4Walker& Walker,int32 Index);

    UPROPERTY(Transient)
    TObjectPtr<AActor> District;
    FrontRoomsStructuresSP4::FScene Scene;
    int32 StopIndex=0;
#if WITH_DEV_AUTOMATION_TESTS
    FAuthoredPlacement LastPlacement;
#endif
};
