#pragma once
#include "Engine/TextureCube.h"
#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresWalker.h"
#include "GameFramework/GameModeBase.h"
#include "UObject/StrongObjectPtr.h"
#include "FrontRoomsStructuresSP3Mode.generated.h"
UCLASS()
class AFrontRoomsSP3Walker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsSP3Walker();
    bool SetRelayBody(bool bEnabled);

protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    void Navigate(FKey Key);
    void ToggleBody();
    uint64 LastNavigationFrame=MAX_uint64;
};

UCLASS()
class AFrontRoomsStructuresSP3Mode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP3Mode();
    void InitGame(const FString& Map, const FString& Options, FString& Error) override;
    void RestartPlayer(AController* Player) override;
    void Tick(float DeltaSeconds) override;

    void Step(AFrontRoomsSP3Walker& Walker, int32 Direction);
    void ToggleBody(AFrontRoomsSP3Walker& Walker);
    bool SetRelayBody(AFrontRoomsSP3Walker& Walker,bool bEnabled);
    const FrontRoomsStructuresSP3::FPlate& GetDistrict() const { return Plate; }
    int32 GetStop() const { return Stop; }
    bool UsesRelayBody() const { return bRelayBody; }

#if WITH_DEV_AUTOMATION_TESTS
    struct FAuthoredPlacement
    {
        int32 Index = INDEX_NONE;
        FVector SourceFeet = FVector::ZeroVector;
        FVector PlacedFeet = FVector::ZeroVector;
        FVector PlacedEye = FVector::ZeroVector;
        bool bInitialOverlap = false;
    };
    const FAuthoredPlacement& GetAuthoredPlacement() const { return AuthoredPlacement; }
    const class UMaterialInstanceDynamic* GetAuthoredBackground() const { return Background.Get(); }
#endif

private:
    void Jump(AFrontRoomsSP3Walker& Walker, int32 Index);
    void BindAuthoredBackground(USceneComponent& Root);
    void ApplyAuthoredBackground(const AFrontRoomsSP3Walker& Walker);

    TWeakObjectPtr<class UMaterialInstanceDynamic> Background;
    TStrongObjectPtr<UTextureCube> Level0Background,TallBackground;
    bool bTallBackground=false;
#if WITH_DEV_AUTOMATION_TESTS
    FAuthoredPlacement AuthoredPlacement;
#endif

    FrontRoomsStructuresSP3::FPlate Plate;
    UPROPERTY(Transient)
    TObjectPtr<AActor> District;
    int32 Stop = 0;
    bool bRelayBody = false;
};
