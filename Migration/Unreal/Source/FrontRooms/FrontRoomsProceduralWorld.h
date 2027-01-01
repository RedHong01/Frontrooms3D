#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsChunkRoomMarkers.h"
#include "FrontRoomsGameRules.h"
#include "FrontRoomsGrade.h"
#include "FrontRoomsWallRows.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsProceduralWallFixtures.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsSliceCharacter.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStreamedWindow.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "../../../UnrealCore/FrontRoomsLockedDoorCamera.hpp"
#include "../../../UnrealCore/FrontRoomsCampaignRunStats.hpp"
#include "FrontRoomsDoorPeek.h"
#include "FrontRoomsWindowGlassShot.h"
#include "FrontRoomsProceduralWorld.generated.h"

class APlayerStart;
class UStaticMeshComponent;
class UTexture;
struct FFrontRoomsModuleCatalog;
struct FFrontRoomsOpeningState;
struct FFrontRoomsHallScene;
struct FFrontRoomsStationEnvironment;
struct FFrontRoomsStationBeaconPath;
class UFrontRoomsReceptionComponent;
class UFrontRoomsExitInteractionComponent;
class UFrontRoomsPlayerPhoneComponent;
struct FFrontRoomsPhoneDockPose;
class UFrontRoomsOfficeTerminalComponent;
struct FFrontRoomsPhoneMapCell;
namespace frontrooms::migration::terminal { class Deck; }
namespace frontrooms::migration::first_room { class Desk; struct Place; }
class AFrontRoomsRelayActor;
namespace frontrooms::migration::hall_scene { struct Input; class Scene; }
namespace frontrooms::migration { class TriggerDeviceBudget; struct MapCarveArch; }
namespace frontrooms::migration::lamps { struct LampNow; }
namespace frontrooms::migration::way_cue { class WarnSquares; }
namespace frontrooms::migration::warn_look { class WarnLook; }
namespace frontrooms::migration::run_records
{
    enum class Rule : std::uint8_t;
    class RunRecords;
}
class UFrontRoomsPhoneVisualsComponent;
class UFrontRoomsPhoneChargerShotComponent;
class UFrontRoomsRelayRuntimeComponent;
class UFrontRoomsLostHelpComponent;
struct FFrontRoomsLostHelpCallbacks;
struct FFrontRoomsReadableSheet;
struct FFrontRoomsStreamClock;
struct FFrontRoomsStreamedChunk;
class FFrontRoomsStreamWork;
struct FFrontRoomsTouchUsePresentation;
struct FFrontRoomsLandingTranscript;
namespace frontrooms::migration::relay
{
    enum class WithdrawSelection;
    struct AcousticPassage;
    struct PerceptionFrame;
    struct PerceptionMap;
    struct Call;
    struct PlacementQueries;
    class RelayWay;
    class RunGuard;
    class Traces;
    struct TraceEvent;
    struct SweepMap;
    enum class DeviceRedirect;
    enum class NoiseKind : std::uint8_t;
}
struct FFrontRoomsRelayNoise;
enum class EFrontRoomsPhonePage : uint8;
struct FFrontRoomsExitEnvironment;
struct FFrontRoomsWalkableStairScene;
struct FHitResult;
enum class EFrontRoomsRelayRigState : uint8;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;

enum class EFrontRoomsCaughtVenue : uint8
{
    FrontRooms,
    Maze,
    LowRooms,
    TallHalls,
    Office
};

namespace frontrooms::migration
{
    class MapGenerator;
    struct ChunkSnapshot;
    struct GridCoord;
    struct ReplanProposal;
    enum class EdgeKind : std::uint8_t;
    enum class ModuleLamp : std::uint8_t;
}

USTRUCT()
struct FFrontRoomsProceduralChunkShell
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> ModuleProps;
    TArray<TObjectPtr<UStaticMeshComponent>> FurnishedProps;

    UPROPERTY(Transient)
    TObjectPtr<UFrontRoomsOfficeTerminalComponent> OfficeTerminal;
    uint64 TerminalSequence = 0;
    bool bTerminalFailureLogged = false;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UPrimitiveComponent>> OfficeTransitionParts;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UFrontRoomsGradeVolume>> OfficeGrades;

    TSharedPtr<const frontrooms::migration::ChunkSnapshot> Snapshot;
    int32 AuthoredRooms = 0;
    FrontRoomsProceduralLighting::FChunk Lighting;
    TArray<FrontRoomsWallRows::FCell> WallRowCells;
    TArray<FVector> RelayEntries;
    FChunkRoomMarkers RoomMarkers;
    FFrontRoomsWallDevices WallDevices;

    // Canonical east/north edges belong to the adjoining chunk on the other
    // two sides. These meshes only provide continuity on the streamed perimeter.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> WestPerimeter;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> SouthPerimeter;

    UPROPERTY(Transient)
    TArray<FFrontRoomsDoorEdgeKey> DoorEdges;

    UPROPERTY(Transient)
    TArray<FFrontRoomsDoorEdgeKey> WindowEdges;
};

struct FFrontRoomsLoadedLighting
{
    int32 Fixtures = 0;
    int32 MeshInstances = 0;
    int32 MissingModels = 0;
    int32 ActiveLights = 0;
};

/** Streamed Level 0 grid, authored room stamps and unlocked doors used by the runtime preview. */
UCLASS(BlueprintType)
class FRONTROOMS_API AFrontRoomsProceduralWorld : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsProceduralWorld();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    int32 Seed = 20261001;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural", meta = (ClampMin = "0"))
    int32 Revision = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural", meta = (ClampMin = "0"))
    int32 Tier = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural", meta = (ClampMin = "0", ClampMax = "3"))
    int32 ChunkRadius = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FrontRooms|Procedural")
    bool bFollowPlayer = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    bool bUseAuthoredModules = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    bool bUseReceptionOpening = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    bool bUseExitSequence = false;

    UFrontRoomsExitInteractionComponent* GetExitInteraction() const { return ExitInteraction; }
    const FFrontRoomsExitEnvironment* GetExitEnvironment() const;
    FFrontRoomsDoorEdgeKey GetExitDoorEdge() const;
    const FFrontRoomsWalkableStairScene* GetWalkableStair() const;
    const FFrontRoomsWalkableStairScene* GetOutgoingStair() const;
    bool IsVestibuleMovementHeld() const;
    UFrontRoomsOfficeTerminalComponent* AimOfficeTerminal(APlayerController& Player, FVector Eye, FVector Forward) const;
    void TickOfficeTerminals(APlayerController& Player);
    bool TryReadOfficeTerminal(APlayerController& Player, FVector Eye, FVector Forward);
    UFrontRoomsOfficeTerminalComponent* GetReadTerminal() const;

    /** The guard's desk on floor 1, while its terminal opens the door: null with a door key, and below floor 1. */
    const frontrooms::migration::first_room::Desk* GetDesk() const;
    UFrontRoomsOfficeTerminalComponent* GetDeskTerminal() const;
    bool AimDeskPhone(FVector Eye, FVector Forward, const APawn* Viewer) const;
    bool TakeDeskPhone();
    /** The Relay's body while it plays the scene behind the reception's glass. The hunt knows nothing of it. */
    AFrontRoomsRelayActor* GetStagedRelay() const;
    const frontrooms::migration::hall_scene::Scene* GetHallScene() const;
    const FFrontRoomsHallScene* GetHall() const;
    bool IsFirstRoomCell(FIntPoint Cell) const;
    /** What Use does at this terminal, in the words of the language tables. */
    const TCHAR* DescribeTerminalUse(const UFrontRoomsOfficeTerminalComponent& Terminal) const;
    int32 GetOpeningFloor() const;
    int32 GetOpeningFloorSeed() const;
    void UpdateWalkableStair(APawn& Player, float DeltaSeconds);
    bool AreTitleWarmDoorsReady() const;
    void ConfigureTitleHandoff(FVector Eye, float DoorNorth, float RearNorth, FVector Parking = FVector::ZeroVector);
    bool AdvanceTitlePrebuild();
    bool ActivateTitlePrebuild(FVector Eye, float DoorNorth, float RearNorth);
    bool PrepareOpening();
    UFrontRoomsReceptionComponent* GetReception() const { return Reception; }
    UFrontRoomsPlayerPhoneComponent* GetPhone() const { return Phone; }
    UTexture* AimLandingPrint(FVector Eye, FVector Forward, const AActor* Reader, FTransform* Mount = nullptr) const;
    void ReadLandingPlacard(float Seconds, FVector Reader);
    TSharedPtr<const FFrontRoomsLandingTranscript> LandingTranscript(FVector Probe) const;
    void FileLandingPlacard();
    bool MayRaiseLandingPlan() const;
    UFrontRoomsRelayRuntimeComponent* GetRelay() const { return RelayLayer; }
    bool IsRelayCaught() const;
    frontrooms::migration::campaign_stats::Summary GetCaughtRunStats() const { return CampaignRunStats.Read(); }
    EFrontRoomsCaughtVenue GetCaughtVenue(FVector WorldPosition) const;
    bool RelayInterruptsWatch() const;
    bool ShouldDeferExitSeal() const;
    int32 GetLiveTier() const;
    FFrontRoomsDoorEdgeKey GetReceptionEdge(int32 Which) const;
    FVector GetEntranceWorldLocation() const;
    void UpdateOpeningEntrance(FVector WorldFeet, float DeltaSeconds);
    bool IsEntrancePassable() const;
    bool IsEntranceLightGateOpen() const;
    bool IsEntranceSealed() const;
    bool IsTitleStartAreaBuilt() const;
    void ReturnTitleStartArea();
    TOptional<int32> FindTitleEntranceLeaf(FVector Eye, FVector Forward, double Reach) const;
    bool RattleTitleEntranceLeaf(int32 Leaf, FVector From);
    bool IsRunSideDoorHit(const UPrimitiveComponent* Hit) const;
    bool TryRunSideDoorUse(const UPrimitiveComponent* Hit);
    void TickTitleEntranceContact(FVector Feet, FVector Move, bool bPress, bool bSlow);
    float ResolveBodyDoorStep(FFrontRoomsBodyDoorInput Input);
    void ResetBodyDoorStep();
    const FFrontRoomsStationEnvironment* GetOpeningStation() const;
    void RefreshStationPaperDateStamp(FDateTime Clock);
    uint64 GetOpeningPlanHash() const;

    /** Match the checked-in Level 0 profile's body-contact free doors. Disable for the legacy E path. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Doors")
    bool bBodyDoors = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Windows")
    bool bSashPry = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Windows")
    bool bUseFoiledWindows = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    bool bUseRunRooms = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    FFrontRoomsGameRules Rules;

    void ReportWindowEvents(const AFrontRoomsStreamedWindow& Window, const FFrontRoomsWindowAdvance& Work);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Lost Help")
    bool bLostSheet = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Lost Help")
    bool bLostReplan = true;

    UFrontRoomsLostHelpComponent* GetLostHelp() const { return LostHelp; }
    TOptional<FFrontRoomsReadableSheet> AimLostSheet(FVector Eye, FVector Forward);
    void TickLostHelpForPlayer(APlayerController* Player, FVector Feet, FVector Eye, FVector Forward,
        FVector Velocity, float Seconds, float RealSeconds, bool bInspecting, bool bGlass, bool bClimb);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Shell")
    TObjectPtr<UMaterialInterface> FloorSurface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Shell")
    TObjectPtr<UMaterialInterface> WallSurface;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Shell")
    TObjectPtr<UMaterialInterface> CeilingSurface;

    /** Build the neighborhood immediately. Also usable by an automation world without a player. */
    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Procedural")
    bool RefreshAtWorldLocation(FVector WorldLocation);

    /** Moves on from a place nearby. False when rooms next to the new place are missing; the far ones follow in Tick. */
    bool ContinueAt(FVector WorldLocation);

    /** All rooms around the last place stand, and all others are gone. */
    bool IsStreamSettled() const;

    UFUNCTION(BlueprintCallable, Category = "FrontRooms|Procedural")
    bool SetMapSeed(int32 InSeed);

    /** The native Unity cell axes are used: X=east, Y=north; in UE, east is +Y and north is +X. */
    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural")
    FIntPoint GetActiveChunk() const { return ActiveChunk; }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural")
    bool IsChunkLoaded(FIntPoint Chunk) const { return Chunks.Contains(Chunk); }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural")
    int32 GetLoadedChunkCount() const { return Chunks.Num(); }

    int32 GetLoadedAuthoredRoomCount() const;
    int32 GetLoadedModulePropCount() const;
    const FFrontRoomsWallDevices* GetWallDevices(FIntPoint Coord) const
    {
        const auto* Chunk = Chunks.Find(Coord);
        return Chunk ? &Chunk->WallDevices : nullptr;
    }
    TOptional<frontrooms::migration::EdgeKind> TryRuntimeEdge(FIntPoint CellA, FIntPoint CellB) const;
    FFrontRoomsLoadedLighting GetLoadedLighting() const;
    /** The lamp over a cell now: the kind it was dealt, what it tells the player and how bright it is (LampMeaning::None: none is loaded there). */
    frontrooms::migration::lamps::LampNow GetLampNow(FIntPoint Cell) const;
    /**
     * The Relay's own way to a cell in metres, infinite while it is away or the cell is out of its reach. bAhead leans it
     * ahead of a walking Relay, as the lamps and the black and white squares take it.
     */
    float RelayWayMetres(FIntPoint Cell, bool bAhead = true) const;
    /** The same way whole (FrontRoomsRelayWay.hpp), null while the Relay is away. */
    const frontrooms::migration::relay::RelayWay* ReadRelayWay() const;
    /** The squares round the Relay whose wall arrows point at it (FrontRoomsWayCueToward.hpp): none while it is away, null where no wallpaper is drawn. */
    const frontrooms::migration::way_cue::WarnSquares* GetWarnSquares() const;
    /** The black and white look of this run (FrontRoomsWarnLook.hpp), whether anything of it is to be seen or not; null without the rule and before a run. */
    const frontrooms::migration::warn_look::WarnLook* ReadWarnLook() const;
    /** Where the Relay has lingered on this floor and whether it is near in the player's own open space (FrontRoomsRelayTraces.hpp); null by the older rules. */
    const frontrooms::migration::relay::Traces* GetRelayTraces() const;
    /** A trace left, aged or removed, and the walls beginning to change near the Relay: once each, for what draws and sounds them. */
    TMulticastDelegate<void(const frontrooms::migration::relay::TraceEvent&)> OnRelayTrace;
    /** What the player keeps from run to run: the deepest floor and the rules lived through (FrontRoomsRunRecords.hpp); null by the older rules. */
    const frontrooms::migration::run_records::RunRecords* GetRunRecords() const;
    /** The player has just lived through a rule: kept at once, named at the next landing or on the caught card. */
    void LearnRule(frontrooms::migration::run_records::Rule Rule);
    /** The rule the caught card names. */
    TOptional<frontrooms::migration::run_records::Rule> GetCaughtRule() const;
    TArray<FFrontRoomsRoomMarkerPlacement> GetLoadedRoomMarkers() const;
    void SetTitleRoomToneMask(const frontrooms::migration::TitleLightGate& Gate);
    void SetTitleAirFrame(TSharedPtr<const FrontRoomsAirAnalytic::FTitleFrame> Frame) { Air.SetTitleAirFrame(MoveTemp(Frame)); }
    const FrontRoomsProceduralAir::FReport& GetAirReport() const { return Air.GetReport(); }

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural|Doors")
    int32 GetLoadedDoorCount() const { return LoadedDoors.Num(); }

    int32 GetLoadedWindowCount() const { return LoadedWindows.Num(); }
    AFrontRoomsStreamedWindow* FindLoadedWindow(FFrontRoomsDoorEdgeKey Key) const;
    bool IsWindowOpen(FFrontRoomsDoorEdgeKey Key) const;
    TOptional<FFrontRoomsWindowVault> FindWindowVault(FVector Feet, FVector Input) const;

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural|Doors")
    AFrontRoomsStreamedDoor* FindLoadedDoor(FFrontRoomsDoorEdgeKey Key) const;

    bool CanPeekDoor(const AFrontRoomsStreamedDoor& Door) const;
    AFrontRoomsStreamedDoor* FindDoorPeek(FVector Eye,FVector Forward,double MaxDistance,
        const AFrontRoomsStreamedDoor* StickyDoor,FrontRoomsDoorPeek::FFrame* OutFrame=nullptr) const;

    AFrontRoomsStreamedDoor* TryBodyOpenDoor(FVector Feet, FVector Move, FVector ViewForward, float DeltaSeconds,
        bool bBarge, float RawTilt);

    UFUNCTION(BlueprintPure, Category = "FrontRooms|Procedural")
    FVector GetPreviewSpawnWorldLocation() const;

protected:
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ShellCube;

    // The card of the far phone's red glow, held here so that a packaged game has it.
    UPROPERTY()
    TObjectPtr<UStaticMesh> GlowCard;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsReceptionComponent> Reception;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsExitInteractionComponent> ExitInteraction;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsPlayerPhoneComponent> Phone;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsRelayRuntimeComponent> RelayLayer;
    friend struct FFrontRoomsLandingLightTestAccess;
    friend class FFrontRoomsRelayCampaignTest;
    friend class FFrontRoomsRelayWithdrawTest;
    friend struct FFrontRoomsExitSmokeAccess;
    friend class FFrontRoomsRunRoomsGenerationTest;
    friend class FFrontRoomsLostReplanLiveTest;
    friend class FFrontRoomsStreamedMapTest;
    friend class FFrontRoomsPhoneCampaignLightingTest;
    friend class FFrontRoomsPhoneRelayNoiseTest;
    friend class FFrontRoomsWarnMap;
    friend class FFrontRoomsWarnLookOfAWorldTest;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsLostHelpComponent> LostHelp;

    struct FRuntimeLostHelp;
    TSharedPtr<FRuntimeLostHelp> LostState;
    void ResetLostHelp();
    int32 LostChunkRevision(FIntPoint Chunk, int32 Fallback);
    frontrooms::migration::ModuleLamp RetiredLampFor(frontrooms::migration::GridCoord Cell, int32 Revision) const;
    void RecordLostChunk(FIntPoint Chunk, const frontrooms::migration::ChunkSnapshot* Snapshot, bool bStands = true);
    FFrontRoomsLostHelpCallbacks LostBindings();
    frontrooms::migration::ReplanProposal PrepareLostReplan(frontrooms::migration::GridCoord Player, int32 Count, float Metres);
    bool FinishLostReplan(frontrooms::migration::ReplanProposal& Proposal, frontrooms::migration::GridCoord Player);

    struct FRuntimeRelay;
    TSharedPtr<FRuntimeRelay> RelayRun;
    frontrooms::migration::campaign_stats::Run CampaignRunStats;
    void BindRelay();
    void BeginRelayRun();
    void ResetRelay(bool bNewRun);
    void TickRelay(APawn& Pawn, float DeltaSeconds);
    void ReportRelayStationTake(FVector At);
    void AdvanceRelayArrival(float DeltaSeconds);
    void AdvanceReleasedRelay(float DeltaSeconds);
    void BeginRelayPursuit(float DeltaSeconds, FIntPoint At);
    bool FinishRelayPursuit();
    void RelayPlayerStep(float DeltaSeconds, const APawn& Pawn);
    void OnRelayNoiseReported(const FFrontRoomsRelayNoise& Noise);
    void OnStreamedDoorCue(const AFrontRoomsStreamedDoor& Door, const FFrontRoomsDoorCue& Cue);
    void NotifyPlayerDoorLocked(FVector LockPoint, bool bRattle);
    void RecordPhoneLockedDoor(FVector At);
    void ApplyRelaySense(FIntPoint At);
    frontrooms::migration::relay::PerceptionFrame ReadRelaySenseFrame() const;
    frontrooms::migration::relay::PerceptionMap MakeRelaySenseMap();
    int32 RelayAudioZone(FVector Feet, bool bIncludeRun = true) const;
    void UpdateRelayWarningLights(float DeltaSeconds);
    TArray<EFrontRoomsRelayRigState, TInlineAllocator<4>> PendingWallpaperRelayStates;
    TArray<EFrontRoomsRelayRigState, TInlineAllocator<4>> TakeWallpaperRelayStates();
    void SetRelayRigState(EFrontRoomsRelayRigState State);
    FVector RelayCrossingPoint(FIntPoint A, FIntPoint B, double* OutArchWidth = nullptr) const;
    bool PlanRelayRoute(FVector Goal, bool bUseLicenses);
    bool FollowRelayRoute(float SpeedCm, float Seconds);
    friend class AFrontRoomsStreamedDoor;
    bool IsRelayStairSanctuary(FVector PlayerFeet) const;
    void ReportRelayDoorBodyContact(AFrontRoomsStreamedDoor& Door, FVector PlayerFeet, bool bThrowStopped);
    bool CommitRelayCatch();
    void BeginRelayDoorBreak(AFrontRoomsStreamedDoor& Door, FVector Crossing, bool bBraced = false);
    void AdvanceRelayDoorBreak();
    void EndRelayDoorBreak();
    void SettleRelayDoor();
    bool StepRelayToward(FVector Target, float SpeedCm, float Seconds);
    void LicenseRelayArrival();
    void BeginRelaySearch(FIntPoint Around, bool bCautious);
    void BeginRelayWithdraw();
    bool SelectRelayWithdrawRoute(frontrooms::migration::relay::WithdrawSelection Selection);
    void TickRelayWithdraw(float Seconds, float SpeedCm);
    void BeginRelayPatrol();
    bool TryRelayArrival(bool bRelaxed, bool bRepick, const frontrooms::migration::relay::Call* Handoff = nullptr);
    frontrooms::migration::relay::DeviceRedirect ClassifyRelayDevice(FVector Position) const;
    void RedirectRelayToDevice(const frontrooms::migration::relay::Call& Call);
    frontrooms::migration::relay::PlacementQueries RelayDeviceGraph() const;
    frontrooms::migration::relay::SweepMap RelaySweepGraph(const frontrooms::migration::relay::PlacementQueries& Graph) const;
    bool PlanRelaySweepLeg(FIntPoint Goal, bool bOpenLicenses, bool bStartLeg);
    bool NextRelaySweepLeg(bool bFirst);
    bool RelayCellLoaded(FIntPoint Cell) const;
    float RelayLampLevel(FIntPoint Cell) const;
    bool RelaySanctuary(FIntPoint Cell) const;
    float RelayCeiling(FIntPoint Cell) const;
    frontrooms::migration::relay::AcousticPassage RelayPassage(FIntPoint A, FIntPoint B) const;
    /** Two walking cells out of floor 1's reception, or cut off from it. */
    bool IsOutOfFirstRoom(FIntPoint Cell) const;
    // The Relay's body on this floor, null while it is away.
    AFrontRoomsRelayActor* GetRelayOnFloor(bool* bOutWalks = nullptr) const;
    // With Rules.bSteadyLamps: what deals the floor's lamps (null without it), what the Relay's way does to those near it,
    // how much of a lamp's light that leaves (1 where it does nothing), whether a cell is dark because of it and whether any lamp shows it.
    frontrooms::migration::lamps::SteadyDealer* LampDealer();
    void TickLampsNearRelay(float DeltaSeconds);
    float LampShareNearRelay(FIntPoint Cell) const;
    bool IsDarkFromRelay(FIntPoint Cell) const;
    bool IsRelayInLamps() const;
    // With Rules.bWarnLook: the look is told once the Relay has moved, and shown once the lamps have their levels.
    void TickWarnLook(const struct FFrontRoomsWayfindingFrame& Frame, FVector PlayerFeet, float DeltaSeconds, bool bReduceMotion);
    void ShowWarnLook(float DeltaSeconds);
    void ResetWarnLook(bool bNewRun);
    bool CanSeeRelayPoint(const struct FFrontRoomsRelayPlayerFrame& Player, FVector Target) const;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> StationWallSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> StationFloorSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> StationCeilingSurface;

    struct FTitleEntrance
    {
        FVector Eye;
        float DoorNorth;
        float RearNorth;
        FVector Parking;
    };
    TOptional<FTitleEntrance> TitleEntrance;
    bool bPreparingTitleSlot = false;
    TSharedPtr<FFrontRoomsOpeningState> Opening;
    TSharedPtr<frontrooms::migration::terminal::Deck> OfficeTerminalDeck;
    uint64 OfficeTerminalSequence = 0;

    UPROPERTY(Transient)
    TMap<FIntPoint, FFrontRoomsProceduralChunkShell> Chunks;

    UPROPERTY(Transient)
    TMap<FFrontRoomsDoorEdgeKey, TObjectPtr<AFrontRoomsStreamedDoor>> LoadedDoors;

    UPROPERTY(Transient)
    TMap<FFrontRoomsDoorEdgeKey, TObjectPtr<AFrontRoomsStreamedWindow>> LoadedWindows;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> DoorSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> OfficeFloorSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> OfficeWallSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> OfficeCeilingSurface;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> ColumnCoveSurface;

    TMap<FFrontRoomsDoorEdgeKey, FFrontRoomsStreamedDoorRest> DoorRest;
    TMap<FFrontRoomsDoorEdgeKey, FFrontRoomsWindowRest> WindowRest;
    struct FRuntimeFoil;
    TSharedPtr<FRuntimeFoil> FoilRun;
    TSharedPtr<struct FFrontRoomsProceduralRun> RuntimeRunRooms;
    bool bLoadedRunRooms = false;
    bool WantsRunRooms() const;
    void PrepareRunRooms(bool bReady);
    bool RunRoomBlocked(frontrooms::migration::GridCoord Cell) const;
    TSharedPtr<frontrooms::migration::TriggerDeviceBudget> RunRoomBudget() const;
    void MeetRunChunk(frontrooms::migration::GridCoord Coord, int32 TierValue);
    int32 MeetRunZone(frontrooms::migration::GridCoord Zone, int32 TierValue);
    void InstallRunBorders(frontrooms::migration::MapGenerator& Generator) const;
    void ApplyRunChunk(frontrooms::migration::MapGenerator& Generator, frontrooms::migration::ChunkSnapshot& Chunk) const;
    bool RunRoomArch(frontrooms::migration::GridCoord A, frontrooms::migration::GridCoord B,
        frontrooms::migration::MapCarveArch& Span) const;
    bool RunRoomCalmTouches(frontrooms::migration::GridCoord A, frontrooms::migration::GridCoord B) const;
    bool RunRoomExcludesRelayEntry(frontrooms::migration::GridCoord Cell) const;
    frontrooms::migration::relay::RunGuard RelayRunGuard(frontrooms::migration::GridCoord Target) const;
    void LatchRunRoomFirstSend(bool bSent);
    void MarkRunRoomMet(frontrooms::migration::GridCoord Cell);
    bool IsRunRoomBuilt() const;
    bool IsRunRoomCell(frontrooms::migration::GridCoord Cell) const;
    bool IsRunGoalEdge(const FFrontRoomsDoorEdgeKey& Edge) const;
    void SyncRunRoomRig();
    void SyncRunRoomArt();
    void WarnRunRoom(frontrooms::migration::GridCoord Player, int32 Stage, bool bReduceFlashing);
    void TickRunSideDoorContact(FVector Feet, FVector Step, bool bDeliberate, bool bSlow);
    void RattleRunSideDoor(struct FFrontRoomsRunSideLock& Door);
    void TickRunRoomAlarm(FVector PlayerFeet);
    void AdvanceRunRoomAlarm(float DeltaSeconds);
    void ResetRunRoomAlarm();
    bool DecidedFoilTouches(frontrooms::migration::GridCoord Zone) const;
    void PlanRunWindowFoil(const FFrontRoomsDoorEdgeKey& Key);
    bool bLoadedFoil = false;
    bool bLoadedSquareLamps = false;
    bool bLoadedSashPry = false;
    void PrepareFoil();
    void RecordFoilZones(const frontrooms::migration::ChunkSnapshot& Chunk);
    bool IsFoiledWindow(const FFrontRoomsDoorEdgeKey& Key);
    bool FoilWalled(frontrooms::migration::GridCoord Cell) const;
    bool FoilBlocked(frontrooms::migration::GridCoord Cell) const;
    double BodyDoorClock = 0.0;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> ActiveBodyDoor;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> BodyShutDoor;
    FIntPoint ActiveChunk = FIntPoint::ZeroValue;
    FVector LastFocus = FVector::ZeroVector;
    FVector LastLightingFocus = FVector::ZeroVector;
    /** The way of lighting that the lamps were last made for. */
    bool bLampsTraced = false;
    bool bRelitInPause = false;
    FrontRoomsProceduralAir::FState Air;
    FrontRoomsProceduralLighting::FDirectState DirectLighting;
    FrontRoomsWallRows::FState WallRows;
    bool bHasActiveChunk = false;
    bool bResolvedShellSurfaces = false;
    bool bCheckedModuleCatalog = false;
    bool bLoadedAuthoredModules = false;
    bool bLoadedReceptionOpening = false;
    TSharedPtr<const FFrontRoomsModuleCatalog> ModuleCatalog;
    int32 LoadedSeed = 0;
    int32 LoadedFloor = 1;
    int32 LoadedRevision = 0;
    int32 LoadedTier = 0;
    int32 LoadedRadius = 0;
    TMap<FIntPoint, int32> ChunkGenerationTiers;
    TSharedPtr<struct FFrontRoomsSteadyLamps> SteadyLamps;
    TSharedPtr<struct FFrontRoomsWorldWarnLook> WarnLook;
    TSharedPtr<struct FFrontRoomsRunRecords> RunRecords;
    void BeginRunRecords();
    void TickRunRecords(float DeltaSeconds, bool bRelayTookNoise);
    void CatchRunRecords(bool bCalledByNoise);
    TSharedPtr<struct FFrontRoomsRelayTraces> RelayTraces;
    void TickRelayTraces(FVector PlayerFeet, float DeltaSeconds);

    TSharedPtr<struct FFrontRoomsProceduralWayfinding> WayfindingState;
    const struct FFrontRoomsWayfindingFrame* RefreshWayfinding(FVector PlayerFeet);
    /** The arrows' field as last refreshed, while it is this floor's. */
    const FFrontRoomsWayfindingFrame* ReadWayfinding() const;
    bool ReadStationBeacon(FVector Listener, FFrontRoomsStationBeaconPath& Result) const;
    void ResetWayfinding();
    TSharedPtr<struct FFrontRoomsCampaignWallpaper> Wallpaper;
    UMaterialInterface* ResolveWallpaper(UMaterialInterface* Surface, bool bWallPlate = false);
    void TickWallpaper(FVector PlayerFeet, float DeltaSeconds);
    TConstArrayView<FColor> GetWallArrows() const;
    void UpdatePausedWallpaper();
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FFrontRoomsRelayBraceTestAccess;
#endif
    const AFrontRoomsStreamedDoor* GetRelayBreakingDoor() const;
    bool EnsureModuleCatalog();
    bool RefreshStream(FVector WorldLocation, int32 ChunkBudget);
    void ResetOpening();
    void OpenDesk();
    void CloseDesk();
    void TickDesk(APlayerController& Player, float DeltaSeconds);
    /** Where the player stands and looks from, whatever a close-up shows. */
    FTransform GetStandingEye(const APlayerController& Player) const;
    void OpenDeskPage(int32 Memo);
    void ApplyDeskNews();
    void ShowDeskWords();
    /** True when this use of the desk's terminal only asks for the phone to be held up to it. */
    bool UseDeskTerminal(const UFrontRoomsOfficeTerminalComponent& Terminal);
    frontrooms::migration::first_room::Place DeskPlace(FVector World) const;
    void OpenHall();
    void CloseHall();
    void TickHall(APlayerController& Player, float DeltaSeconds);
    void CallHall(const APlayerController& Player);
    void PlayHall(const APlayerController& Player, float DeltaSeconds);
    void ShowRinging(const APlayerController& Player, float DeltaSeconds);
    frontrooms::migration::hall_scene::Input ReadHall(const APlayerController& Player, float DeltaSeconds) const;
    /** Nothing between the two but the sealed pane, which hides nobody. */
    bool IsClearButForGlass(FVector From, FVector To, const AActor* Viewer) const;
    /** The body of the scene behind the glass has a clear line to the player. */
    bool IsStagedRelayInSight() const;
    bool IsPlayerInFirstRoom() const;
    bool IsHallWarning() const;
    /** The run's first visit has begun, or the Relay is out. */
    bool HasRelayCome() const;
    void SyncReceptionDoors();
    void SyncExitDoor(bool bLocked);
    void ChangeFloorFromStair(APawn& Player);
    void ChangeFloorFromVestibule(APawn& Player);
    void BeginNextFloor(APawn& Player, int32 FloorSeed, int32 SeedTries, FVector Rebase);
    FVector WalkableStairStreamFocus(FVector PlayerLocation) const;
    void UpdateVestibules(APawn& Player, FVector Feet, float DeltaSeconds);
    void UpdateStairwellAudio(const APlayerController& Player);
    bool BuildOutgoingVestibule(FFrontRoomsOpeningState& State, frontrooms::migration::GridCoord ExitCell, const FTransform& Threshold);
    void PrepareLowerFloorExit();
    void PhoneStairKeyTaken(FVector);
    void FileReadStationPlan();
    void TrackPhoneLocation(FVector Focus, float WorldSeconds);
    // Poll the physical EXIT from the player's view while the handset is present.
    void TrackPhoneExitSight(float WorldSeconds);
    int32 PhoneExitSightFloor = INDEX_NONE;
    float PhoneExitSightSeconds = 0.f;
    void UpdatePhoneRoomLighting(FVector HeldAt, float WorldSeconds, bool bForce = false);
    void TickPhoneRelayNoise(float WorldSeconds);
    void PhoneDockedRelayNoise(const FFrontRoomsPhoneDockPose&);
    void PhoneLowRelayNoise();
    void EmitPhoneRelayNoise(FVector At, frontrooms::migration::relay::NoiseKind Kind);
    void PhoneDockedLighting(const FFrontRoomsPhoneDockPose&);
    void PhoneUndockedLighting(bool);
    frontrooms::migration::ModuleLamp PhoneLampModeAt(FIntPoint Cell) const;
    struct
    {
        TOptional<FIntPoint> Anchor;
        TOptional<FIntPoint> Room;
        TArray<FIntPoint> Cells;
        FIntPoint MapIdentity = FIntPoint::ZeroValue;
        int32 Revision = INDEX_NONE;
        float SecondsToPoll = 0.f;
        bool bDocked = false;
    } PhoneLampSurvey;
    FFrontRoomsPhoneMapCell DescribePhoneMapCell(FIntPoint At, FIntPoint Room) const;
    const frontrooms::migration::ChunkSnapshot* LoadedChunkSnapshot(FIntPoint Cell) const;
    TOptional<FIntPoint> LastPhoneCell;
    int32 LastPhoneRevision = INDEX_NONE;
    void CrackOpeningDoor(FFrontRoomsDoorEdgeKey Edge, FVector Feet, bool bBodyMode);
    FVector PlayerWorldLocation(FVector Fallback) const;
    struct FStreamQueue;
    TSharedPtr<FStreamQueue> Stream;
    FStreamQueue& StreamQueue();
    /** The chunk stands or is on its way in. */
    bool HoldsChunk(FIntPoint Coord) const;
    bool BuildChunk(FIntPoint Coord, frontrooms::migration::MapGenerator& Generator);
    FFrontRoomsStreamWork BuildChunkInSteps(FFrontRoomsStreamedChunk& Into, frontrooms::migration::MapGenerator& Generator,
        const FFrontRoomsStreamClock& Clock);
    void JoinChunk(FFrontRoomsStreamedChunk& Built);
    UInstancedStaticMeshComponent* AddShellPart(FVector Offset, const TArray<FTransform>& Instances, UMaterialInterface* Material, bool bCollides = true);
    void RemoveChunk(FIntPoint Coord);
    FFrontRoomsStreamWork TakeDownChunk(FFrontRoomsProceduralChunkShell& Chunk, const FFrontRoomsStreamClock& Clock);
    void ClearChunks();
    void RefreshAround(frontrooms::migration::MapGenerator& Generator, FVector WorldLocation);
    void RefreshPerimeters();
    void RefreshWallDevices(bool bRecheckOcclusion);
    bool TransitionExcluded(frontrooms::migration::GridCoord Cell) const;
    EFrontRoomsDoorFinish DoorFinishForEdge(const FFrontRoomsDoorEdgeKey& Key, frontrooms::migration::MapGenerator* Generator) const;
    void RefreshDoors(frontrooms::migration::MapGenerator* Generator = nullptr);
    AFrontRoomsStreamedDoor* SpawnDoor(const FFrontRoomsDoorEdgeKey& Key, frontrooms::migration::MapGenerator* Generator);
    void RefreshWindows(frontrooms::migration::MapGenerator* Generator = nullptr);
    AFrontRoomsStreamedWindow* SpawnWindow(const FFrontRoomsDoorEdgeKey& Key, frontrooms::migration::MapGenerator& Generator);
    bool NeedsLighting(FVector WorldLocation) const;
    void RefreshLighting(FVector WorldLocation);
    TOptional<FIntPoint> WalkableExitShadowCell() const;
    void RefreshWallRows();
    void RetireDoor(FFrontRoomsDoorEdgeKey Key);
};

/** Free-look addition to the existing movement character, used only by the blank-stage preview. */
UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsProceduralPreviewCharacter : public AFrontRoomsSliceCharacter
{
    GENERATED_BODY()

public:
    AFrontRoomsProceduralPreviewCharacter();
    void ApplyControlPreferences(float Scale, bool bInvert, bool bTapToBreak);
    bool CanRecallPhoneFromTouchCloseUp() const;
    bool HasLandingRead() const;
    bool IsLandingFullView() const;
    bool ToggleLandingFullView();
    bool OffersLandingTranscript() const;
    bool ToggleLandingTranscript();
    TSharedPtr<const FFrontRoomsLandingTranscript> VisibleLandingTranscript() const;
    void SendPhoneTouchButton(bool bPressed);
    bool CanPressUseWithTouch() const;
    void SendUseTouch(bool bPressed);
    bool IsReadingTerminal() const;
    void TouchTerminal(FVector2D Share, int32 Pages);
    void AddTouchLook(FVector2D Degrees);
    void TurnWithStick();
    bool TryTouchWorld(FVector2D Viewport, FVector2D ScreenPoints);
    FFrontRoomsTouchUsePresentation QueryTouchHudUse() const;
    void NotifyDoorLocked(FVector LockPoint, bool bRattle);
    TOptional<FVector> GetDoorPeekEye() const;
    float GetDoorPeekWeight() const { return DoorPeek.Weight(); }
    float GetWindowGlassWeight() const { return WindowGlassShot.Weight(); }
    void CalcCamera(float DeltaSeconds, FMinimalViewInfo& OutView) override;
    void MoveForward(float Value) override;
    void MoveRight(float Value) override;
    bool IsLookPitchInverted() const { return bInvertPitch; }
protected:
    void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    float AdjustAuthoredMove(const frontrooms::migration::PlayerMoveFrame& Frame, float DeltaSeconds, bool bHeld) override;

private:
    void TurnPreview(float Value);
    void LookPreview(float Value);
    void UsePreviewDoor(FKey Key);
    void DispatchPreviewUse(bool bPhysicalPhoneInput, FKey Key = {});
    bool BeginDoorPeek(AFrontRoomsProceduralWorld& Runtime,FVector AimOrigin,FVector AimForward,const FHitResult& Solid);
    AFrontRoomsStreamedDoor* AimDoorPeek(const AFrontRoomsProceduralWorld& Runtime,FVector Eye,FVector Forward,
        const FHitResult& Solid,FrontRoomsDoorPeek::FFrame* OutFrame=nullptr) const;
    void ReleasePreviewUse();
    void ClearWindowUse();
    FText UpdateWindowUse(AFrontRoomsStreamedWindow* Aimed, const FHitResult& Hit, FVector Eye, float Seconds);
    bool BeginWindowUse(AFrontRoomsStreamedWindow& Window, const FHitResult& Hit, FVector Eye, FVector Forward);
    void TickWindowVault(float Seconds);
    void TickWindowGlassShot(AFrontRoomsProceduralWorld& Runtime,float Seconds);
    void BeginPaneGlassShot(AFrontRoomsStreamedWindow& Window,FVector Eye);
    struct FLostReadView;
    TSharedPtr<FLostReadView> LostRead;
    struct FLandingReadReturn;
    TSharedPtr<FLandingReadReturn> LandingReadReturn;
    double LandingReadCooldown = 0.;
    bool ShowLostSheet(AFrontRoomsProceduralWorld& Runtime, FVector Eye, FVector Forward);
    bool CloseLostSheet(bool bForce = false);
    void ApplyLandingReadCamera(FMinimalViewInfo& OutView) const;
    void PressLandingFullView();
    void PressKeyboardCloseUpZoom(FKey Key);
    void PressAndroidLandingBack();
    bool TryPhoneFromLostSheet(AFrontRoomsProceduralWorld& Runtime);
    void TickLostSheetRead(float RealSeconds, AFrontRoomsProceduralWorld& Runtime);
    void CancelReceptionWithBack(FKey Key);
    void ReleaseReceptionBack();
    void CloseReceptionCloseUp();
    bool PresentPickedUpCharger(const FTransform& DeskPose);
    void SyncReadingPause(APlayerController* Player, bool bNeedsPause);
    void TickDoorCamera(float MapSeconds, float RigSeconds, bool bTickMap, bool bTickRig, bool bPlaying);
    bool IsReadingCharger() const;
    void PressPhoneInput(FKey Key);
    void ReleasePhoneInput(FKey Key);
    void ApplyPhysicalPhoneButton(FKey Key, bool bPressed, UFrontRoomsPlayerPhoneComponent& Phone);
    void ShowPhoneMap();
    void ShowPhoneNotes();
    void ShowPhoneDocuments();
    void HandlePhoneNavigation(FKey Key);
    void PressPhonePointer(FKey Key);
    void ReleasePhonePointer(FKey Key);
    void ShowPhonePage(EFrontRoomsPhonePage Page);
    void RefreshPhoneGait(const UFrontRoomsPlayerPhoneComponent* Phone);
    AFrontRoomsProceduralWorld* RuntimeForPlayer() const;
    float PreviewLookScale() const;
    AFrontRoomsStreamedDoor* AimDoor(FVector Eye, FVector Forward, FHitResult& Hit) const;

    FrontRoomsDoorPeek::FShot DoorPeek;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> AimedPeek;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> PullDoor;
    float PullLookSeconds = 0.0f;
    float PullBackSeconds = 0.0f;
    float SinceSprint = 1000.0f;
    frontrooms::locked_door_camera::State DoorCamera;
    double LockedNoticeEnds = -1.;
    float PhoneStillSeconds = 0.0f;
    bool bPhoneBackLatched = false;
    TWeakObjectPtr<APlayerController> ReadingPauseOwner;
    TWeakObjectPtr<AFrontRoomsStreamedWindow> AimingWindow;
    EFrontRoomsWindowTarget HeldWindowTarget = EFrontRoomsWindowTarget::None;
    frontrooms::migration::WindowInput WindowInput;
    FFrontRoomsWindowGlassShot WindowGlassShot;
    TOptional<FFrontRoomsWindowVault> ActiveVault;
    FVector CameraBeforeVault = FVector::ZeroVector;
    float VaultElapsed = 0.f;
    float VisibleWindowProgress = 0.f;
    bool bTapWindows = false;
    float LookPreference = 1.f;
    bool bInvertPitch = false;
    bool bUseWindowHeld = false;
    bool bUseWindowPressed = false;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpotLightComponent> PreviewLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsPhoneVisualsComponent> PhoneVisuals;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsPhoneChargerShotComponent> ChargerShot;
};

/** Select on a blank level or via ?game=/Script/FrontRooms.FrontRoomsProceduralPreviewMode. */
UCLASS(BlueprintType)
class FRONTROOMS_API AFrontRoomsProceduralPreviewMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFrontRoomsProceduralPreviewMode();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FrontRooms|Procedural")
    int32 PreviewSeed = 20261001;

    AFrontRoomsProceduralWorld* GetRuntimeWorld() const { return RuntimeWorld; }

protected:
    bool bReceptionPreview = false;
    bool bExitPreview = false;

    virtual bool CanCreateRuntimeWorld() const { return true; }
    virtual void ConfigureRuntimeWorld(AFrontRoomsProceduralWorld& Runtime) {}
    bool EnsureRuntimeWorld();
    void AdoptPreparedTitleWorld(AFrontRoomsProceduralWorld& World);
    void DiscardUnstartedRuntime();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void StartPlay() override;
    AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<AFrontRoomsProceduralWorld> RuntimeWorld;

    UPROPERTY(Transient)
    TObjectPtr<APlayerStart> RuntimeStart;

    bool bHasSeedOverride = false;


};

/** Native opening from the title threshold through Floor 1's reception. */
UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsReceptionPreviewMode : public AFrontRoomsProceduralPreviewMode
{
    GENERATED_BODY()

public:
    AFrontRoomsReceptionPreviewMode();
};

/** Floor 1 opening and reception with the stair key and EXIT available. */
UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsExitPreviewMode : public AFrontRoomsReceptionPreviewMode
{
    GENERATED_BODY()

public:
    AFrontRoomsExitPreviewMode();
};
