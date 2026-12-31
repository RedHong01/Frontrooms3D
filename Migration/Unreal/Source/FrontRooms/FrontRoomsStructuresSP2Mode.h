#pragma once

#include "FrontRoomsStructuresWalker.h"
#include "FrontRoomsStructuresWellCollision.h"
#include "FrontRoomsStructuresWellUpperFixtures.h"
#include "FrontRoomsStructuresWellLowerFixtures.h"
#include "FrontRoomsStructuresWellSpiralFixtures.h"
#include "FrontRoomsStructuresWellSpiralArt.h"
#include "FrontRoomsStructuresWellF3Pavers.h"
#include "FrontRoomsStructuresWellDeckDrains.h"
#include "FrontRoomsStructuresWellOffice.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresSP2Mode.generated.h"

class UFrontRoomsStructuresDryHidSession;

namespace FrontRoomsStructuresSP2
{
    inline constexpr TCHAR DryMapPath[]=TEXT("/Game/FrontRooms/UnityMapped/Structures_SP2_WellDry");
}

UCLASS()
class AFrontRoomsSP2Walker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()

public:
    AFrontRoomsSP2Walker();
    void CalcCamera(float DeltaSeconds,FMinimalViewInfo& View) override;
    bool IsRelayBody() const;
    bool SetRelayBody(bool bRelay);
    bool ToggleSpiralAssets(bool bToday);
protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
    template<int32 Offset> void ChooseStop();
    void ToggleBody();
    void DipPoolLine();
    uint64 LastNavigationFrame=MAX_uint64;
};

UCLASS()
class AFrontRoomsStructuresSP2Mode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresSP2Mode();
    void InitGame(const FString& MapName,const FString& Options,FString& Error) override;
    void RestartPlayer(AController* Player) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;

    void Step(AFrontRoomsSP2Walker& Walker,int32 Offset);
    void DipPoolLine(bool bShift);
    float ReadPoolMains() const;
    bool SetSpiralAssets(AFrontRoomsSP2Walker& Walker,bool bToday);
    void SetRelayRestriction(bool bRelay) { Collision.SetRelayBody(bRelay); }
    int32 GetStop() const { return StopIndex; }
    FString GetStopName() const;
    const FrontRoomsStructuresWellCollision::FParts& GetCollision() const { return Collision; }

#if WITH_DEV_AUTOMATION_TESTS
    struct FReportedPose
    {
        FVector Feet=FVector::ZeroVector;
        FVector Eye=FVector::ZeroVector;
        FRotator View=FRotator::ZeroRotator;
        int32 Index=INDEX_NONE;
    };
    const FReportedPose& GetAuthoredPose() const { return Last; }
    const auto& GetUpperFixtures() const { return UpperFixtures; }
    const auto& GetLowerFixtures() const { return LowerFixtures; }
    const auto& GetSpiralFixtures() const { return SpiralFixtures; }
    const auto& GetSpiralArt() const { return Spiral; }
    const auto& GetF3Glass() const { return Glass; }
    const auto& GetDeckDrains() const { return DeckDrains; }
    const auto& GetOfficeDressing() const { return OfficeDressing; }
#endif

private:
    void Visit(AFrontRoomsSP2Walker& Walker,int32 Index);

    UPROPERTY(Transient)
    TObjectPtr<AActor> District;
    TWeakObjectPtr<UFrontRoomsGradeVolume> PoolLook;
    FrontRoomsStructuresWellCollision::FParts Collision;
    FrontRoomsStructuresWellUpperFixtures::FState UpperFixtures;
    FrontRoomsStructuresWellLowerFixtures::FState LowerFixtures;
    frontrooms::migration::structures_well::PoolLampLine PoolLine;
    TWeakObjectPtr<UFrontRoomsStructuresDryHidSession> DryHid;
    FrontRoomsStructuresWellSpiralFixtures::FState SpiralFixtures;
    FrontRoomsStructuresWellSpiralArt::FParts Spiral;
    FrontRoomsStructuresWellF3Pavers::FParts Glass;
    FrontRoomsStructuresWellDeckDrains::FState DeckDrains;
    FrontRoomsStructuresWellOffice::FCounts OfficeDressing;
    int32 StopIndex=0;
#if WITH_DEV_AUTOMATION_TESTS
    FReportedPose Last;
#endif
};
