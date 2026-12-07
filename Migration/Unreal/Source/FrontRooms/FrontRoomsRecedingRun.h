#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontRoomsRunRecedeArt.h"
#include "FrontRoomsRunLookBackHardware.h"
#include "FrontRoomsRunRestack.h"
#include "FrontRoomsRunLightLeavesBody.h"
#include "FrontRoomsRunLightLeavesLiving.h"
#include "../../../UnrealCore/FrontRoomsRunLookBackLifecycle.hpp"
#include "../../../UnrealCore/FrontRoomsRunLightLeaves.hpp"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesHaul.hpp"
#include "../../../UnrealCore/FrontRoomsRunStudyLength.hpp"
#include "../../../UnrealCore/FrontRoomsRunLightLeavesSparks.hpp"
#include "FrontRoomsRecedingRun.generated.h"

class ACharacter;
class UBoxComponent;
class USceneComponent;

// The optional Run! mechanism. Attach a goal leaf to the head instead of moving the entire corridor.
UCLASS()
class FRONTROOMS_API AFrontRoomsRecedingRun : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsRecedingRun();
    bool Build();
    bool IsReducingFlashes() const;
    void SeedStudyArrival(const ACharacter& Walker);
    void RebaseStudyFeet(float Feet);
    void SetStudyFrameChoices(bool bBodyT2,bool bTodayLook);
    const auto& GetStudyAlarm() const { return LookBackAlarm; }
    void SetStudyLength(frontrooms::migration::run_study::LengthVariant Variant);
    bool IsStaticStudy() const { return bStaticStudy; }
    void SetStudyDoorEntrance(bool bDoor) { LookBackAlarm.SetDoorEntrance(bDoor); }
    float GetStudyRestLine() const { return FirstLineMeters; }
    float GetStudyFinalLine() const { return FinalLineMeters; }
    void UseFarShore() { if (!Assembly.IsReady()) bUseFarShore=true; }
    void UseDreamRun() { if (!Assembly.IsReady()) bUseDreamRun=true; }
    run_recede_art::FAssembly& GetFarShoreAssembly() { return Assembly; }
    void UsePhoneStrips(bool bEnabled) { if (!Motion && !LookBack) bPhoneStrips = bEnabled; }

    void UseLookBack(bool bEnabled,bool bSettleOnStep)
    {
        if (Motion || LookBack) return;
        bUseLookBack=bEnabled;
        bLookBackAtStep=bSettleOnStep;
    }
    const frontrooms::migration::run_recede::look_back::Motion* GetLookBack() const
    {
        return LookBack ? &*LookBack : nullptr;
    }
    float GetLookBackClock() const
    {
        return LookBackAlarm.Current()==frontrooms::migration::run_recede::look_back::Phase::Armed?-1.f:LookBackAlarm.Clock();
    }
    const frontrooms::migration::run_recede::look_back::AlarmCycle& GetLookBackAlarm() const { return LookBackAlarm; }
    void UseLightLeaves(int32 StartingRow, bool bShortRun, bool bToday);
    const frontrooms::migration::run_recede::light_leaves::End* GetLightLeaves() const
    { return LightLeaves ? &*LightLeaves : nullptr; }
    const frontrooms::migration::run_recede::look_back::AlarmCycle& GetLightLeavesAlarm() const { return LookBackAlarm; }
    int32 GetLightLeavesShown() const { return LightLeavesShown; }
    int32 GetLightLeavesOpen() const { return LightLeavesOpen; }
    float GetLightLeavesReveal(int32 Cell) const { return LightLeavesReveal[Cell]; }
    int32 GetLightLeavesRailCount() const { return LightLeavesRails.Num(); }
    TConstArrayView<TWeakObjectPtr<UStaticMeshComponent>> GetLightLeavesRails() const { return LightLeavesRails; }
    const auto& GetLightLeavesRailSparks() const { return LightLeavesRailSparks; }
    const FrontRoomsRunLightLeavesBody::FState& GetLightLeavesBody() const { return LightLeavesBody; }
    const FrontRoomsRunLightLeavesLiving::FState& GetLightLeavesLivingHead() const { return LightLeavesLiving; }
    float GetLightLeavesFinalLine() const { return FinalLineMeters; }
    float GetLightLeavesFeet() const { return LightLeavesFeet; }
    void OnLightLeavesBeforeMotion(TFunction<void(float,float)> Callback) { LightLeavesBeforeMotion=MoveTemp(Callback); }
    FSimpleMulticastDelegate OnLightLeavesTrip;
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnLightLeavesSignal,const frontrooms::migration::run_recede::light_leaves::Signal&);
    FOnLightLeavesSignal OnLightLeavesSignal;
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnLightLeavesRailSpark,
        const frontrooms::migration::run_recede::light_leaves::RailSparkEmission&);
    FOnLightLeavesRailSpark OnLightLeavesRailSpark;
    void CycleLightLeaves(bool bReverse);
    void PressLookBackAlarm();
    void ResetLookBack(APlayerController& Player);
    bool IsLookBackGhostVisible(int32 Metre) const;
    int32 CountLookBackMagnets(float Metre) const;
    FSimpleMulticastDelegate OnLookBackReset;
    float GetLookBackGritClock() const { return LookBackGritClock; }
    void SetLookBackGoalOpen(bool bOpen) { bLookBackGoalOpen=bOpen; }
    void ToggleLookBackTailTiming()
    {
        if (LookBack) LookBack->SetAtStep(!LookBack->AtStep());
    }
    int32 LookBackBrickCount() const { return LookBackBricks.Num(); }
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnLookBackSignal,const frontrooms::migration::run_recede::look_back::Signal&);
    FOnLookBackSignal OnLookBackSignal;

    const frontrooms::migration::run_recede::Motion* GetMotion() const
    {
        return Motion ? &*Motion : nullptr;
    }
    frontrooms::migration::run_recede::Record SaveMotion() const;
    void RestoreMotion(frontrooms::migration::run_recede::Record Save);

    DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCue, frontrooms::migration::run_recede::Cue, int32, FVector);
    FOnCue OnCue;

    USceneComponent* GetGoalMount() const { return Assembly.DoorMount(); }
    USceneComponent* GetLampMount() const { return Assembly.LampMount(); }
    bool IsRestackVisible() const { return Restack.IsVisible(); }
    int32 RestackPieceCount() const { return Restack.NumPieces(); }

protected:
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> CorridorRoot;

    UPROPERTY(EditAnywhere, Category = "Run")
    float FirstLineMeters = 27.f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float FinalLineMeters = 42.f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float HalfWidthMeters = 1.42f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float HeightMeters = 2.9f;

    UPROPERTY(EditAnywhere, Category = "Run")
    bool bRestackTiming = true;
    bool bStudyFrameChoices=false,bStudyTravelRestack=false,bStaticStudy=false;
    int32 StudyTravelStep=INDEX_NONE;
    void ResetStudyStockMotion();

    UPROPERTY(EditAnywhere, Category = "Run")
    bool bPhoneStrips = false;

    // The project's Run! B default has a 1 m goal opening with a 2.10 m head.
    static constexpr float DoorHalfCm = 50.f;
    static constexpr float DoorHeadCm = 210.f;
    static constexpr float WallHalfCm = 8.f;

    void AddWallCollision(FVector Center, FVector Extent);
    void ApplyMotion(TOptional<FVector> Eye = {});

    bool BuildLookBack();
    void TickLookBack(float DeltaSeconds);
    void ApplyLookBack();
    bool BuildLightLeaves();
    void TickLightLeaves(float DeltaSeconds);
    void ApplyLightLeaves(bool bSweepMoving);
    void CycleLightLeavesMagnets();
    void StartLightLeaves(float Feet);
    void HandleLightLeaves(const frontrooms::migration::run_recede::light_leaves::Signal& Signal);
    FrontRoomsRunLightLeavesBody::FState LightLeavesBody;
    FrontRoomsRunLightLeavesLiving::FState LightLeavesLiving;
    frontrooms::migration::run_recede::light_leaves::RailSparks LightLeavesRailSparks;
    std::optional<frontrooms::migration::run_recede::light_leaves::End> LightLeaves;
    std::optional<frontrooms::migration::run_recede::light_leaves::Haul> LightLeavesHaul;
    bool bStudyTodayLook=false;
    TStaticArray<float,14> LightLeavesReveal{ForceInit};
    TArray<TWeakObjectPtr<UStaticMeshComponent>> LightLeavesRails;
    TArray<float> LightLeavesMagnets;
    TMap<int32,TArray<TWeakObjectPtr<UStaticMeshComponent>>> LightLeavesGhosts;
    TMap<int32,TArray<TWeakObjectPtr<UStaticMeshComponent>>> LightLeavesMagnetMeshes;
    TFunction<void(float,float)> LightLeavesBeforeMotion;
    int32 LightLeavesRow=INDEX_NONE;
    int32 LightLeavesShown=9,LightLeavesOpen=9;
    float LightLeavesFeet=-2.f;
    bool bLightLeavesSweepMoving=false;
    bool bLightLeavesHaulMoving=false;

    std::optional<frontrooms::migration::run_recede::look_back::Motion> LookBack;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> LookBackBricks;
    FrontRoomsRunLookBackHardware::FSweeps LookBackSweeps;
    frontrooms::migration::run_recede::look_back::AlarmCycle LookBackAlarm;
    TArray<float> LookBackMagnetLines;
    TMap<int32,TArray<TWeakObjectPtr<UStaticMeshComponent>>> LookBackGhostBands;
    float LookBackGritClock=0.f;
    bool bUseFarShore=false;
    bool bUseDreamRun=false;
    bool bUseLookBack=false;
    bool bLookBackAtStep=false;
    bool bLookBackGoalOpen=false;

    run_recede_art::FAssembly Assembly;
    FFrontRoomsRunRestack Restack;
    std::optional<frontrooms::migration::run_recede::Motion> Motion;
    TOptional<float> StudyPreviousFeet;
};
