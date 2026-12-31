#pragma once
#include "FrontRoomsRunFarShoreScene.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FrontRoomsStructuresWalker.h"
#include "FrontRoomsRunStudyEmergency.h"
#include "FrontRoomsRunLookBackGrit.h"
#include "FrontRoomsRunStudyLite.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesLamps.hpp"
#include "../../../UnrealCore/FrontRoomsRunLookBackLamps.hpp"
#include "../../../UnrealCore/FrontRoomsRunLookBackLifecycle.hpp"
#include "FrontRoomsRunDreamRunScene.h"
#include "FrontRoomsRunDreamRunOptics.h"
#include "FrontRoomsRunLivingSideTrial.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesCameraBreath.hpp"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesCameraWarp.hpp"
#include "../../../UnrealCore/FrontRoomsRunStudyTreatment.hpp"
#include "../../../UnrealCore/FrontRoomsRunStudyFrameChoices.hpp"
#include "FrontRoomsRunStudyEntrance.h"
#include "FrontRoomsRunStudy.generated.h"
class UBoxComponent;
class USpotLightComponent;
class UPointLightComponent;
class UStaticMesh;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
UCLASS()
class FRONTROOMS_API AFrontRoomsRunStudyWalker : public AFrontRoomsStructuresWalker
{
    GENERATED_BODY()
public:
    void CalcCamera(float DeltaSeconds,FMinimalViewInfo& OutResult) override;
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
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void TryGoal(AFrontRoomsRunStudyWalker& Walker);
    void PressLookBackAlarm();
    void ToggleLocalReduceFlashing();
    void ResetLookBackRoom(AFrontRoomsRunStudyWalker& Walker);
    void ToggleLookBackTailTiming(bool bReverse=false);
    void CycleRunTreatment(AFrontRoomsRunStudyWalker& Walker,bool bReverse);
    void ProcessStudyInput();
    void QueueGalleryDigit(int32 Digit) { PendingGalleryDigit=Digit; }
    bool IsStudyArmed() const;
    int32 GetStudyStop() const { return StudyStop; }
    const auto& GetFrameChoices() const { return FrameChoices; }
    frontrooms::migration::run_study::Treatment GetSelectedTreatment() const { return StudyPreferences.treatment; }
    frontrooms::migration::run_study::Preferences ReadStudyPreferences() const;
    float GetLightLeavesWindowDrive() const { return LightLeavesWindow; }
    bool IsLightLeavesBlindVisible() const;
    bool CanUseStudyGoal() const;
    const USpotLightComponent* GetLightLeavesStripLight(int32 Cell) const;
    const FFrontRoomsRunLivingSideTrial& GetLivingSideTrial() const { return LivingSideTrial; }
    float GetLightLeavesCameraWidening(float CameraMotion) const
    {
        return LightLeavesBreath.Widening(CameraMotion)+LightLeavesWarp.Widening(CameraMotion);
    }
    const FFrontRoomsRunLookBackGrit* GetLookBackGrit() const { return LookBackGrit.Get(); }
    float GetShortRoomLightLevel() const { return ShortRoomLevel; }
    bool IsShortRoomVisible() const { return ShortRoomRoot.IsValid() && ShortRoomRoot->GetVisibleFlag(); }
    const FrontRoomsRunFarShore::FState& GetFarShore() const { return FarShore; }
    const FrontRoomsRunDreamRun::FScene& GetDreamRun() const { return DreamRun; }
    const AFrontRoomsRecedingRun* GetMechanism() const { return Mechanism.Get(); }
    const FrontRoomsRunStudyEmergency::FState& GetEmergencyLights() const { return Emergency; }

private:
    bool BuildSelectedStudy();
    void QueueStudyInput(FKey Key);
    float StudyStopReviewLine() const;
    void GoToStudyStop(AFrontRoomsRunStudyWalker& Walker,int32 Index);
    void ShiftStudyStop(AFrontRoomsRunStudyWalker& Walker,int32 By);
    void TryStudyHallReturn(AFrontRoomsRunStudyWalker& Walker);
    int32 StudyStop=0;
    void ApplyFrameChoices();
    void ApplyEntranceChoice();
    void RearmFrameChoices();
    friend class AFrontRoomsRunStudyWalker;
    void ReleaseTreatment();
    void DiscardStudy(AFrontRoomsRunStudyWalker& Walker);
    void BindDreamWalker(AFrontRoomsRunStudyWalker& Walker);
    using Treatment=frontrooms::migration::run_study::Treatment;
    frontrooms::migration::run_study::Preferences StudyPreferences;
    frontrooms::migration::run_study::FrameChoices FrameChoices;
    uint16 PendingStudyInput=0;
    int32 PendingGalleryDigit=INDEX_NONE;
    bool bReverseRow=false,bReverseTreatment=false;
    TSet<Treatment> FailedTreatments;
    bool BuildStudy(bool bPhoneStrips,bool bLookBack,bool bTailAtStep,bool bFarShore,bool bDreamRun,
        FrontRoomsRunFarShore::Source::Look FarLook,int32 LightLeavesRow,
        frontrooms::migration::run_study::LengthVariant InVariant,bool bLivingSideTrial);
    void CycleRunLength(AFrontRoomsRunStudyWalker& Walker);
    FrontRoomsRunFarShore::FState FarShore;
    FFrontRoomsRunLivingSideTrial LivingSideTrial;
    frontrooms::migration::run_recede::light_leaves::CameraWarp LightLeavesWarp;
    frontrooms::migration::run_recede::light_leaves::CameraBreath LightLeavesBreath;
    double LightLeavesCameraEpoch=0.;
    FrontRoomsRunDreamRun::FScene DreamRun;
    FrontRoomsRunDreamRun::FOptics DreamOptics;
    bool IsReducingFlashes() const;
    void BindLightLeaves();
    void BindLightLeavesCameraBreath();
    void UpdateLightLeavesCameraBreath(bool bReduce);
    void RefreshLightLeavesLamps(float Feet,float Pace);
    void RenderLightLeaves(float DeltaSeconds,bool bReduce);
    FrontRoomsRunStudyLite::FLite GoalLite;
    frontrooms::migration::run_recede::light_leaves::Chase LightLeavesChase;
    frontrooms::migration::run_recede::look_back::PulseEase LightLeavesPulse;
    float LightLeavesWindow=1.f,LightLeavesWindowFrom=1.f,LightLeavesFeet=0.f;
    frontrooms::migration::run_recede::look_back::Phase LightLeavesPreviousPhase=
        frontrooms::migration::run_recede::look_back::Phase::Armed;
    struct FLightLeavesLens
    {
        TWeakObjectPtr<UMaterialInstanceDynamic> White,Red;
    };
    TArray<FLightLeavesLens> LightLeavesLenses;
    TArray<frontrooms::migration::run_recede::light_leaves::Strip> LightLeavesLastStrips;
    float LightLeavesStutterClock=0.f;
    TStaticArray<TArray<TWeakObjectPtr<UStaticMeshComponent>>,5> LightLeavesReserve;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> LightLeavesBlind;

    bool BuildShortRoom(UStaticMesh& Cube,UStaticMesh& Housing,UStaticMesh& Lens,bool bDreamRun=false);
    void UpdateShortRoom(float DeltaSeconds,bool bReduceFlashing);
    void SetGoalOpen(bool bOpen);
    void UpdateLookBackKnock();
    void UpdateLookBackGrit(const FTransform& Corridor);
    void UpdateAmbient() const;
    frontrooms::migration::run_recede::look_back::PulseEase LookBackPulse;
    TWeakObjectPtr<USceneComponent> ShortRoomRoot,GoalCabinet;
    TWeakObjectPtr<UStaticMeshComponent> LookBackPanicBar;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> ShortRoomCollision;
    TWeakObjectPtr<UStaticMeshComponent> ShortRoomLens;
    TWeakObjectPtr<UMaterialInstanceDynamic> ShortRoomLensDrive;
    TWeakObjectPtr<USpotLightComponent> ShortRoomSpot;
    TWeakObjectPtr<UPointLightComponent> ShortRoomFill;
    FTransform GoalCabinetHome=FTransform::Identity;
    float ShortRoomLevel=0.f;
    bool bLookBackKnocked=false;
    frontrooms::migration::run_recede::look_back::Phase LookBackLightPhase=frontrooms::migration::run_recede::look_back::Phase::Armed;
    struct FStrip
    {
        TWeakObjectPtr<UStaticMeshComponent> Housing, White, Red;
        TWeakObjectPtr<USpotLightComponent> Light;
        float StrikeAt = -1.f;
        TWeakObjectPtr<UMaterialInstanceDynamic> WhiteDrive,RedDrive;
    };
    TArray<FStrip> Strips;
    TArray<TWeakObjectPtr<USpotLightComponent>> LookBackHallLights;
    TUniquePtr<FFrontRoomsRunLookBackGrit> LookBackGrit;
    FrontRoomsRunStudyEmergency::FState Emergency;
    float LightClock = -1.f;
    float FinalSeatAt = -1.f;
    bool bGoalOpen = false;

    UPROPERTY(Transient)
    TObjectPtr<AFrontRoomsRecedingRun> Mechanism;

    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> GoalCollider;
    FrontRoomsRunStudyEntrance::FState Entrance;
};
