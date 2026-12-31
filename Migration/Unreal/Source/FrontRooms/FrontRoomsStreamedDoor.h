#pragma once
#include "CoreMinimal.h"
#include "FrontRoomsDoorAudio.h"
#include "FrontRoomsDoorBreakFrame.h"
#include "FrontRoomsDoorDebris.h"
#include "FrontRoomsDoorDust.h"
#include "GameFramework/Actor.h"
#include "../../../UnrealCore/FrontRoomsLockedBodyContact.hpp"
#include "../../../UnrealCore/FrontRoomsReceptionDoor.hpp"
#include "../../../UnrealCore/FrontRoomsRelayDoorBodyContact.hpp"
#include "../../../UnrealCore/FrontRoomsStairFarDoor.hpp"
#include "FrontRoomsStreamedDoor.generated.h"

class AFrontRoomsStreamedDoor;
class UBoxComponent;
struct FFrontRoomsExitEnvironment;
class UMaterialInterface;
class UPrimitiveComponent;
namespace frontrooms::migration { enum class PlayerGait : uint8; }

class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** The canonical west/south cell and edge orientation, independent of the loaded chunk owner. */
USTRUCT(BlueprintType)
struct FFrontRoomsDoorEdgeKey
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    FIntPoint Cell = FIntPoint::ZeroValue;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    bool bNorth = false;

    bool operator==(const FFrontRoomsDoorEdgeKey& Other) const { return Cell == Other.Cell && bNorth == Other.bNorth; }
    friend uint32 GetTypeHash(const FFrontRoomsDoorEdgeKey& Key)
    {
        return HashCombine(HashCombine(::GetTypeHash(Key.Cell.X), ::GetTypeHash(Key.Cell.Y)), ::GetTypeHash(static_cast<uint8>(Key.bNorth)));
    }
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FFrontRoomsDoorCued, const AFrontRoomsStreamedDoor&, const FFrontRoomsDoorCue&);

UENUM(BlueprintType)
enum class EFrontRoomsDoorMotion : uint8
{
    Rest,
    Lever,
    Swing,
    Settle,
    ReturnToStop,
    Shut,
    Through,
    RelayAjar,
    RelayPush,
    RelaySettle,
    BreakThrow,
    BreakBounce,
    BodyFollow
};

/** Unity remembers the selected side and open/rest intent per edge, not a moving scene object. */
struct FFrontRoomsStreamedDoorRest
{
    float Angle = 0.0f;
    float SwingDirection = 1.0f;
    bool bRelayAjar = false;
    bool bBroken = false;
    int32 RelayDamage = -1;
    int32 KeptRelayBlows = 0;
    float FarLampLevel = 0.f;
    float DamageSourceSide = 0.f;
    bool bBodyRest = false;
};

enum class EFrontRoomsDoorFinish : uint8
{
    Lobby,
    Office,
    BackOfHouse,
    Reception,
    RunGoal
};

enum class EFrontRoomsBodyDoorAction : uint8
{
    OrdinaryOpen,
    SqueezeOpen,
    SqueezeShut,
    Locked
};

/** Full proposed movement for this frame, before a door scales it. Positions are in world centimetres. */
struct FFrontRoomsBodyDoorInput
{
    FVector Feet = FVector::ZeroVector;
    FVector PredictedFeet = FVector::ZeroVector;
    FVector ViewForward = FVector::ForwardVector;
    TOptional<FVector> RelayFeet;
    float DeltaSeconds = 0.f;
    float RawTilt = 0.f;
    double ClockSeconds = 0.;
    frontrooms::migration::PlayerGait Gait{};
    bool bBarge = false;
    bool bAllowShut = true;
};

struct FFrontRoomsBodyDoorContact
{
    float DistanceCm = 0.f;
    EFrontRoomsBodyDoorAction Action = EFrontRoomsBodyDoorAction::OrdinaryOpen;
};

/** An ordinary procedural door. Authored gates configure their own lock and hardware. */
UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsStreamedDoor : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsStreamedDoor();

    static constexpr float Reach = 240.0f;
    static constexpr float PassableDegrees = 70.0f;
    static constexpr float StopDegrees = 95.0f;
    static constexpr float UnlockDegrees = 10.0f;

    void SetOpeningLock(bool bLocked, bool bReceptionDoor = false);
    float GetOpeningTopCm() const { return OpeningTopCm; }
    bool GetReceptionKeyhole(FTransform& Out) const;
    void SetReceptionLockPose(float PlugDegrees, float BoltDrawn);
    bool PassesReceptionPlayerSight(FVector WorldPoint) const;
    bool IsVisionLiteLeaf(const UPrimitiveComponent* Hit) const;
    bool PassesPlayerVisionLite(const UPrimitiveComponent* Hit, FVector WorldPoint) const;
    bool GetOrdinaryPeekLeaf(FTransform& Out) const;
    bool UsesSteelBreakFamily() const;
    bool IsRunGoal() const { return DoorFinish == EFrontRoomsDoorFinish::RunGoal; }
    void SetRunGoalLiteReady(bool bReady);
    void CrackAfterKeyTurn(FVector Feet, bool bBodyDoors);
    bool IsOpeningLocked() const { return bOpeningLocked; }
    void SealForTransition();
    void UseVestibuleNorthAudio() { bVestibuleNorthAudio = true; }
    void ReportLockedAttempt(FVector Feet, bool bBodyRattle = false);
    void ReportBrokenTouchAttempt();
    bool IsBrokenTouchFeedbackActive() const;
    FFrontRoomsDoorCued OnDoorCue;
    bool UseExitAppearance(FFrontRoomsExitEnvironment& Art);
    bool UseFarStairAppearance(FFrontRoomsExitEnvironment& Art);
    /** The one-cell vestibule's north door in steel. Only the looks change: it keeps its lock, clock and collision. */
    bool UseVestibuleNorthAppearance(FFrontRoomsExitEnvironment& Art);
    USceneComponent* GetLeafHinge() const { return Hinge; }
    void AttachAuthoredStairDoorPlates(bool bWalkableStair);
    void AttachAuthoredExitDestinationPlate(int32 DepartingFloor, FVector WorldInsideNormal);
    void HoldWalkableStairFarDoor();
    void OpenWalkableStairFarDoor();
    void CloseWalkableStairFarDoor();
    bool IsWalkableStairFarDoorLatched() const { return WalkableStairFarDoor.IsLatched(); }

    void InitializeDoor(const FFrontRoomsDoorEdgeKey& Key, UMaterialInterface* Material,
        const FFrontRoomsStreamedDoorRest& Rest, EFrontRoomsDoorFinish Finish = EFrontRoomsDoorFinish::Lobby,
        float InOpeningTopCm = frontrooms::migration::reception_door::RegularTopCm,
        frontrooms::migration::reception_door::Face InReceptionFace = frontrooms::migration::reception_door::Face::None);
    FFrontRoomsStreamedDoorRest CaptureStreamedRest() const;
    bool HasAuthoredAppearance() const { return bHasAuthoredAppearance; }
    FVector GetVisualPivotWorldLocation() const;

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Door")
    FFrontRoomsDoorEdgeKey GetEdgeKey() const { return EdgeKey; }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Door")
    float GetDoorOpenAngle() const { return Angle; }
    float GetLeafSwingDirection() const { return SwingDirection; }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Door")
    bool IsPassable() const { return Angle >= PassableDegrees; }

    // Unity's door.open controls screen sound sight. The Relay's push leaves
    // the leaf logically ajar even while bodies can fit through its opening.
    bool IsLogicallyOpen() const { return bBroken || (!bRelayAjar && (bTargetOpen || (bBodyRest && IsPassable()))); }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Door")
    EFrontRoomsDoorMotion GetDoorMotion() const { return Motion; }

    bool HasRestChange() const { return bMoved; }

    bool RelayMayOpen() const;
    bool RelayMayBreak() const { return !bRelayProtected && !bBroken; }
    bool IsBracedAgainstRelay() const { return RelayBodyContact.IsBraced(); }
#if WITH_DEV_AUTOMATION_TESTS
    bool WasRelayThrowStoppedByPlayer() const { return RelayBodyContact.WasThrowStopped(); }
#endif
    bool OpenAjarForRelay(FVector Feet);
    bool PushAjarForRelay(FVector Feet);
    bool SettleAjarForRelay();
    bool BreakForRelay(FVector Feet);
    void AlignRelaySwing(FVector Feet);
    FVector RelayBreachLampPosition(const FFrontRoomsStreamedDoorRest& Rest) const;
    bool StrikeForRelay(int32 BlowIndex, int32 BlowCount, float SourceLamp = 1.f);
    bool IsRelayAjar() const { return bRelayAjar; }
    bool IsBroken() const { return bBroken; }
    int32 GetKeptRelayBlows() const { return KeptRelayBlows; }
    int32 GetRelayDamageStage() const { return RelayDamage; }

    TOptional<FFrontRoomsBodyDoorContact> ProbeBodyContact(const FFrontRoomsBodyDoorInput& Input) const;
    void RefreshLockedBodyApproach(const FFrontRoomsBodyDoorInput& Input, bool bNearActor);
    // Returns the scale the walker must now apply to its same proposed step.
    float ApplyBodyContact(const FFrontRoomsBodyDoorInput& Input, const FFrontRoomsBodyDoorContact& Contact,
        bool bMayRattle = false);
    void ReleaseBodyContact(bool bResetEpisode = false);
    // Refresh the last body-shut leaf each input frame, even outside its touch reach.
    void UpdateBodyShutHold(const FFrontRoomsBodyDoorInput& Input);
    bool IsFollowingBody() const { return Motion == EFrontRoomsDoorMotion::BodyFollow; }

    // Legacy walk and barge entry points retain their existing motion.
    TOptional<float> BodyOpenContact(FVector Feet, FVector Move, float DeltaSeconds, bool bBarge, float RawTilt) const;
    bool TryBodyOpen(FVector Feet, FVector Move, float DeltaSeconds, bool bBarge, float RawTilt);
    bool PressBodyOpen(FVector Feet, FVector Move, FVector ViewForward, float DeltaSeconds, bool bBarge,
        float RawTilt, double BodyClock);
    bool CanAimBodyPull(FVector Feet, FVector Eye, FVector Hit) const;
    bool TryBodyPull(FVector Feet, FVector Eye, FVector Hit);
    bool TryLegacyUse(FVector Feet, bool bFast);

    /** Testable with no live player. BlockingFeet is the optional single player body for this slice. */
    void AdvanceMotion(float DeltaSeconds, TOptional<FVector> BlockingFeet = {});

protected:
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void AdvanceWalkableStairFarDoor(float DeltaSeconds);
    void PoseWalkableStairFarDoor();

    frontrooms::migration::StairFarDoor WalkableStairFarDoor;
    TWeakObjectPtr<UStaticMeshComponent> StairPullLever;
    bool bWalkableStairFarDoor = false;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBoxComponent> LeafCollision;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> FrameMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> VisualHinge;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> VisualLeafMotion;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> LeafMesh;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> LouvreMesh;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> BrokenBody;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> BrokenCassette;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> BrokenArmor;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> RunWardArmor;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RunGoalGlassMaterial;
    bool bRunGoalReady = false, bRunGoalReadinessSet = false;
    float RunGoalLive = 0.f;
    void ApplyRunGoalGlass();
    void AdvanceRunGoalGlass(float DeltaSeconds);
    bool InitializeRunGoalDetails();
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> BrokenDoorLeak;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BrokenDoorLeakMaterial;
    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> RelayBreachLight;

    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> RoseMeshes;

    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> LeverMeshes;

    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> KickPlateMeshes;

    UPROPERTY()
    TObjectPtr<UStaticMesh> VeneerLeafAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> BackOfHouseLeafAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> LouvreAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> WoodFrameAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SteelFrameAsset;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMesh>> FreeDoorHardware;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> DoorFrameFinish;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> OfficeVeneerFinish;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> SatinChromeFinish;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> LouvreFinish;

    FFrontRoomsDoorEdgeKey EdgeKey;
    EFrontRoomsDoorMotion Motion = EFrontRoomsDoorMotion::Rest;
    float Angle = 0.0f;
    float SwingDirection = 1.0f;
    bool bRelayAjar = false;
    frontrooms::migration::relay_door_contact::State RelayBodyContact;
    bool bBroken = false;
    int32 RelayDamage = -1;
    int32 KeptRelayBlows = 0;
    float From = 0.0f;
    float Clock = 0.0f;
    float Duration = 0.0f;
    float SettleSpeed = 0.0f;
    float OpenPushDuration = 0.0f;
    float OpenLeanSeconds = 0.0f;
    double LastOpenPress = -TNumericLimits<double>::Max();
    double LastLockedCue = -TNumericLimits<double>::Max();
    frontrooms::migration::locked_body::Approach LockedBodyApproach;
    float LockedBodyRattleAge = -1.f;
    double LastBrokenTouchAttempt = -TNumericLimits<double>::Max();
    double SuppressHingeUntil = -TNumericLimits<double>::Max();
    FFrontRoomsDoorAudio DoorAudio;
    bool bVestibuleNorthAudio = false;
    float LatchContactSpeed = 0.f;
    bool bLeanHandleCue = false;
    bool bPlayerDoorAction = false;
    bool bBodyRest = false;
    bool bBodyFollowShut = false;
    double BodyShutStarted = -TNumericLimits<double>::Max();
    double BodyShutPressed = -TNumericLimits<double>::Max();
    bool bPendingOpenCue = false;
    bool bPendingUnlatchCue = false;
    bool bSteelDoorAudio = false;
    bool bFastSwing = false;
    bool bTargetOpen = false;
    bool bSwingLocked = false;
    bool bMoved = false;
    bool bHasAuthoredAppearance = false;
    bool bOpeningLocked = false;
    bool bCanPushCracked = false;
    bool bRelayProtected = false;
    EFrontRoomsDoorFinish DoorFinish = EFrontRoomsDoorFinish::Lobby;
    float OpeningTopCm = frontrooms::migration::reception_door::RegularTopCm;
    frontrooms::migration::reception_door::Face ReceptionFace = frontrooms::migration::reception_door::Face::None;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> ReceptionPlug;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> ReceptionDeadbolt;
    FQuat ReceptionPlugRest = FQuat::Identity;
    FVector ReceptionBoltAt = FVector::ZeroVector;
    float Crooked = 0.f;
    float FarLampLevel = 0.f;
    float DoorLeakPulse = 0.f;
    float DamageSourceSide = 0.f;
    FFrontRoomsDoorBreakFrame BreakFrame;
    FFrontRoomsDoorDebris DoorDebris;
    FFrontRoomsDoorDust DoorDust;
    uint64 BreakEdge() const;
    static uint32 BreakRoll(uint64 Edge, uint64 Salt);
    void PrepareBreak() const;
    bool ShedsDust() const;
    FFrontRoomsDoorDust::FDoor DustDoor() const;
    void RestoreDust();
    float RelayJoltClock = -1.f;
    float RelayJoltCentimeters = 0.f;
    TOptional<float> RelayBreachAge;
    int32 RelayBreachClosedStage = 0;
    void BeginRelayMotion(EFrontRoomsDoorMotion Next, float Seconds);
    void ApplyRelayDamage(bool bRestoring = false);
    bool HasRelayVisualMotion() const;
    void UpdateDoorLeak(float DeltaSeconds);
    void EnsureRelayBreachLight();
    void UpdateRelayBreachLight(float DeltaSeconds);
    bool IsRelayBreachFading() const;

    TOptional<float> BodyShutLeafContact(FVector Feet, FVector Move, float DeltaSeconds, bool bBarge, float RawTilt) const;
    FVector2D DoorPlan(FVector Point) const;
    void PoseLeaf();
    void InitializeAppearance(UMaterialInterface* FallbackMaterial);
    bool InitializeReceptionAppearance();
    void HideOrdinaryHardware();
    void BeginOpen(FVector Feet, bool bFast, bool bLatchDrawn, bool bHandleAlreadySounded = false,
        bool bAfterKey = false, bool bFromBody = false);
    void BeginShut(bool bFast, bool bPlayerAction = true, bool bAnnounce = true);
    FVector DoorHandleWorld(FVector Feet) const;
    FVector DoorCenterWorld() const;
    void EmitDoorCue(EFrontRoomsDoorCue Kind, FVector Position, float AngularSpeed = 0.f, float DeltaSeconds = 0.f);
    void SampleDoorMotion(EFrontRoomsDoorMotion PreviousMotion, float PreviousAngle, float DeltaSeconds);
    void QuietDoor();
    void StartSwing(float Elapsed = 0.0f, bool bReturnToStop = false);
    float LimitByBody(float Target, FVector Feet) const;
    float SwingSeconds() const;
    bool IsRestingOnStop() const;

    struct FLeafBreakLod;
    struct FDeleteLeafBreakLod
    {
        void operator()(FLeafBreakLod* State) const;
    };
    TUniquePtr<FLeafBreakLod, FDeleteLeafBreakLod> LeafBreakLod;
    void InstallLeafBreakLod(const TCHAR* Family, const FString& Motif, const TCHAR* Stage);
    void UpdateLeafBreakLod(float GameSeconds);
    bool HasRelayLeakVisual() const;
    bool WasBreakLeafRecentlyRendered() const;
};
