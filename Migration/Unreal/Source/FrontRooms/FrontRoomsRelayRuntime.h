#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "../../../UnrealCore/FrontRoomsRelayAcoustics.hpp"
#include "../../../UnrealCore/FrontRoomsRelayDeviceDispatch.hpp"
#include "../../../UnrealCore/FrontRoomsRelayEncounterTiming.hpp"
#include "../../../UnrealCore/FrontRoomsRelayPace.hpp"
#include "FrontRoomsRelayRuntime.generated.h"

class AActor;
struct FHitResult;

enum class EFrontRoomsRelayRigState : uint8
{
    Dormant, Listen, Hunt, Search, Chase, BreakDoor, Wander, Away, Arrive, Withdraw
};

struct FFrontRoomsRelayRigFrame
{
    FVector Feet = FVector::ZeroVector;
    FVector HeadForward = FVector::ForwardVector;
    FVector BodyForward = FVector::ForwardVector;
    EFrontRoomsRelayRigState State = EFrontRoomsRelayRigState::Arrive;
    int32 WarnStage = 0;
    float Spotting = 0.f;
    bool bLockedOn = false;
    bool bLockingOn = false;
    bool bFading = false;
    bool bCautiousLookUsed = false;
    bool bEnableBodyCollision = true;
};

struct FFrontRoomsRelayPlayerFrame
{
    TWeakObjectPtr<AActor> Actor;
    FVector Feet = FVector::ZeroVector;
    FVector Eye = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
    TOptional<FVector> PeekEye;
    float ReferenceFarCm = 0.f;
    bool bInSanctuary = false;
};

struct FFrontRoomsRelayExitLine
{
    FIntPoint ApproachCell = FIntPoint::ZeroValue;
    FVector Threshold = FVector::ZeroVector;
    FVector IntoStair = FVector::ForwardVector;
};

struct FFrontRoomsRelayMapQueries
{
    TFunction<bool(FIntPoint)> IsLoaded;
    // Costs are metres. Supply the live door/window state (0 open, 4 ajar, 9 shut) and infinity for reserved edges.
    TFunction<frontrooms::migration::relay::AcousticPassage(FIntPoint, FIntPoint)> Passage;
    TFunction<FVector(FIntPoint, FIntPoint)> CrossingPoint;
    TFunction<TOptional<FFrontRoomsRelayExitLine>(FIntPoint)> ExitLine;
    TFunction<float(FIntPoint)> LampLevel;
    TFunction<bool(const FHitResult&)> IsNonPhysicalCollider;
    TFunction<bool(const FHitResult&)> IsPlayerSightLite;
    TFunction<bool(FVector, FVector)> RelaySightBlockedByLeaf;
    TFunction<frontrooms::migration::relay::DeviceRedirect(FVector)> DeviceRedirect;
    TFunction<bool(const frontrooms::migration::relay::Call&)> HandoffDevice;
    TFunction<void(const frontrooms::migration::relay::Call&)> WalkToDevice;
};

struct FFrontRoomsRelaySight
{
    bool bRelaySeesPlayer = false;
    bool bPlayerSeesRelay = false;
    bool bRelayLit = false;

    bool IsPerceived() const { return bPlayerSeesRelay && bRelayLit; }
};

struct FFrontRoomsRelayNoise
{
    FVector Position = FVector::ZeroVector;
    frontrooms::migration::relay::HearingResult Hearing;
    bool bDeferDuringBreak = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsRelayPolicyEvent, const frontrooms::migration::relay::Event&);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsRelayNoiseHeard, const FFrontRoomsRelayNoise&);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsRelayRigParked, AActor*);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsRelayRedispatched, const frontrooms::migration::relay::Call&);

/** Native director and perception adapter. The map owns placement and the rig owns locomotion and spotting. */
UCLASS()
class FRONTROOMS_API UFrontRoomsRelayRuntimeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsRelayRuntimeComponent();

    void BindMap(AActor* MapOrigin, FFrontRoomsRelayMapQueries Queries);
    /** A new run, before its first floor is armed. Without it the Relay keeps the pace of the old rules. */
    void BeginRun(frontrooms::migration::relay::PaceRules Rules);
    /** Every frame of play, armed or not: the learning window counts the time between floors too. */
    void AdvanceRun(float GameDelta);
    void ArmFloor(int32 Tier, bool bHoldFirstCall);
    void HoldFirstCall(bool bHold);
    void Park();
    void Advance(float GameDelta, int32 Tier, const FFrontRoomsRelayPlayerFrame& Player);

    bool CommitPlacement(AActor* Rig, const FFrontRoomsRelayRigFrame& Frame, TOptional<FVector> Estimate = {},
        int32 EstimateErrorCells = 0);
    bool UpdateRig(const FFrontRoomsRelayRigFrame& Frame);
    void NotifyAway(frontrooms::migration::relay::AwayReason Reason);
    void NotifyTargetAcquired();
    void NotifyWayOutLook();
    void NotifyGaveUp();
    /** The lamps of the player's room browned out: they noticed this visit. */
    void NotifyBrownout();

    void ReportDisturbance(frontrooms::migration::relay::Disturbance Kind, FVector Point,
        frontrooms::migration::relay::Source Source = frontrooms::migration::relay::Source::Player,
        TOptional<bool> PlayerInSanctuary = {});
    bool ReportDevice(FVector Point, const FString& Id);
    bool ForceCall(FVector Point, int32 ErrorCells, frontrooms::migration::relay::Cause Cause, bool bExplicit);
    FFrontRoomsRelayNoise ReportNoise(FVector Position, frontrooms::migration::relay::NoiseKind Kind);
    FFrontRoomsRelayNoise ReportNoise(FVector Position, float LoudnessMetres);

    const frontrooms::migration::relay::DirectorState& ReadDirector() const { return Director.Read(); }
    const frontrooms::migration::relay::EncounterTiming& ReadEncounterTiming() const { return EncounterTiming; }
    const frontrooms::migration::relay::RunPace& ReadPace() const { return Pace; }
    frontrooms::migration::relay::SweepRules ReadSweepRules() const { return Pace.Sweep(Director); }
    const FFrontRoomsRelaySight& ReadSight() const { return Sight; }
    const FFrontRoomsRelayRigFrame& ReadRigFrame() const { return RigFrame; }
    bool IsReleased() const;
    TOptional<FVector> WorldPoint(frontrooms::migration::relay::Point Estimate) const;

    FFrontRoomsRelayPolicyEvent OnPolicyEvent;
    FFrontRoomsRelayRedispatched OnRedispatched;
    FFrontRoomsRelayNoiseHeard OnNoiseHeard;
    FFrontRoomsRelayNoiseHeard OnNoiseReported;
    FFrontRoomsRelayRigParked OnRigParked;
    FSimpleMulticastDelegate OnWentAway;

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(EditDefaultsOnly, Category = "FrontRooms|Relay")
    float CalmRangeCm = 1200.f;

    UPROPERTY(EditDefaultsOnly, Category = "FrontRooms|Relay")
    TEnumAsByte<ECollisionChannel> SightChannel = ECC_Visibility;

    frontrooms::migration::relay::Director Director;
    frontrooms::migration::relay::RunPace Pace;
    frontrooms::migration::relay::EncounterTiming EncounterTiming;
    frontrooms::migration::relay::PathField SourceField;
    FFrontRoomsRelayMapQueries Map;
    TWeakObjectPtr<AActor> MapOrigin;
    TWeakObjectPtr<AActor> Rig;
    FFrontRoomsRelayRigFrame RigFrame;
    FFrontRoomsRelayPlayerFrame PlayerFrame;
    FFrontRoomsRelaySight Sight;
    bool bBoundRig = false;
    float PlayerSightTime = 0.f;
    float QueuedRetryAge = 0.f;

    FIntPoint CellOf(FVector Position) const;
    frontrooms::migration::relay::Point PolicyPoint(FVector Position) const;
    frontrooms::migration::relay::PaceFrame ReadPaceFrame() const;
    FVector CrossingPoint(FIntPoint A, FIntPoint B) const;
    void ReleaseRig();
    void UpdateRigVisibility();
    bool RelaySeesPlayer() const;
    bool PlayerSeesRelay() const;
    bool IsClearSight(FVector Start, FVector Target, bool bPlayerViewer) const;
    void RefreshPlayerSight();
};
