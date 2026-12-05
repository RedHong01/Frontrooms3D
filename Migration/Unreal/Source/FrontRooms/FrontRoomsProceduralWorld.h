#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsChunkRoomMarkers.h"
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
#include "FrontRoomsProceduralWorld.generated.h"

class APlayerStart;
class UStaticMeshComponent;
struct FFrontRoomsModuleCatalog;
struct FFrontRoomsOpeningState;
struct FFrontRoomsStationEnvironment;
struct FFrontRoomsStationBeaconPath;
class UFrontRoomsReceptionComponent;
class UFrontRoomsExitInteractionComponent;
class UFrontRoomsPlayerPhoneComponent;
struct FFrontRoomsPhoneDockPose;
class UFrontRoomsOfficeTerminalComponent;
struct FFrontRoomsPhoneMapCell;
namespace frontrooms::migration::terminal { class Deck; }
class UFrontRoomsPhoneVisualsComponent;
class UFrontRoomsPhoneChargerShotComponent;
class UFrontRoomsRelayRuntimeComponent;
class UFrontRoomsLostHelpComponent;
struct FFrontRoomsLostHelpCallbacks;
struct FFrontRoomsReadableSheet;
struct FFrontRoomsTouchUsePresentation;
namespace frontrooms::migration::relay
{
    struct AcousticPassage;
    struct PerceptionFrame;
    struct PerceptionMap;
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
    int32 GetOpeningFloor() const;
    int32 GetOpeningFloorSeed() const;
    void UpdateWalkableStair(APawn& Player, float DeltaSeconds);

    void ConfigureTitleHandoff(FVector Eye, float DoorNorth, float RearNorth);
    bool PrepareOpening();
    UFrontRoomsReceptionComponent* GetReception() const { return Reception; }
    UFrontRoomsPlayerPhoneComponent* GetPhone() const { return Phone; }
    UFrontRoomsRelayRuntimeComponent* GetRelay() const { return RelayLayer; }
    bool IsRelayCaught() const;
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
    void TickTitleEntranceContact(FVector Feet, FVector Move, bool bPress, bool bSlow);
    float ResolveBodyDoorStep(FFrontRoomsBodyDoorInput Input);
    void ResetBodyDoorStep();
    const FFrontRoomsStationEnvironment* GetOpeningStation() const;
    uint64 GetOpeningPlanHash() const;

    /** Match the checked-in Level 0 profile's body-contact free doors. Disable for the legacy E path. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Doors")
    bool bBodyDoors = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Windows")
    bool bSashPry = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Procedural|Windows")
    bool bUseFoiledWindows = false;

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

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsReceptionComponent> Reception;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsExitInteractionComponent> ExitInteraction;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsPlayerPhoneComponent> Phone;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsRelayRuntimeComponent> RelayLayer;

    friend class FFrontRoomsRelayCampaignTest;
    friend struct FFrontRoomsExitSmokeAccess;
    friend class FFrontRoomsLostReplanLiveTest;
    friend class FFrontRoomsPhoneCampaignLightingTest;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UFrontRoomsLostHelpComponent> LostHelp;

    struct FRuntimeLostHelp;
    TSharedPtr<FRuntimeLostHelp> LostState;
    void ResetLostHelp();
    int32 LostChunkRevision(FIntPoint Chunk, int32 Fallback);
    frontrooms::migration::ModuleLamp RetiredLampFor(frontrooms::migration::GridCoord Cell, int32 Revision) const;
    void RecordLostChunk(FIntPoint Chunk, const frontrooms::migration::ChunkSnapshot* Snapshot);
    FFrontRoomsLostHelpCallbacks LostBindings();
    frontrooms::migration::ReplanProposal PrepareLostReplan(frontrooms::migration::GridCoord Player, int32 Count, float Metres);
    bool FinishLostReplan(frontrooms::migration::ReplanProposal& Proposal, frontrooms::migration::GridCoord Player);

    struct FRuntimeRelay;
    TSharedPtr<FRuntimeRelay> RelayRun;
    void BindRelay();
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
    void ApplyRelaySense(FIntPoint At);
    frontrooms::migration::relay::PerceptionFrame ReadRelaySenseFrame() const;
    frontrooms::migration::relay::PerceptionMap MakeRelaySenseMap();
    int32 RelayAudioZone(FVector Feet) const;
    void UpdateRelayWarningLights(float DeltaSeconds);
    TArray<EFrontRoomsRelayRigState, TInlineAllocator<4>> PendingWallpaperRelayStates;
    TArray<EFrontRoomsRelayRigState, TInlineAllocator<4>> TakeWallpaperRelayStates();
    void SetRelayRigState(EFrontRoomsRelayRigState State);
    FVector RelayCrossingPoint(FIntPoint A, FIntPoint B) const;
    bool PlanRelayRoute(FVector Goal, bool bUseLicenses);
    bool FollowRelayRoute(float SpeedCm, float Seconds);
    void BeginRelayDoorBreak(AFrontRoomsStreamedDoor& Door, FVector Crossing);
    void AdvanceRelayDoorBreak();
    void EndRelayDoorBreak();
    void SettleRelayDoor();
    bool StepRelayToward(FVector Target, float SpeedCm, float Seconds);
    void LicenseRelayArrival();
    void BeginRelaySearch(FIntPoint Around, bool bCautious);
    void BeginRelayWithdraw();
    void BeginRelayPatrol();
    bool TryRelayArrival(bool bRelaxed, bool bRepick);
    bool RelayCellLoaded(FIntPoint Cell) const;
    float RelayLampLevel(FIntPoint Cell) const;
    bool RelaySanctuary(FIntPoint Cell) const;
    float RelayCeiling(FIntPoint Cell) const;
    frontrooms::migration::relay::AcousticPassage RelayPassage(FIntPoint A, FIntPoint B) const;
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
    };
    TOptional<FTitleEntrance> TitleEntrance;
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
    bool bLoadedFoil = false;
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

    TSharedPtr<struct FFrontRoomsProceduralWayfinding> WayfindingState;
    const struct FFrontRoomsWayfindingFrame* RefreshWayfinding(FVector PlayerFeet);
    bool ReadStationBeacon(FVector Listener, FFrontRoomsStationBeaconPath& Result) const;
    void ResetWayfinding();
    TSharedPtr<struct FFrontRoomsCampaignWallpaper> Wallpaper;
    UMaterialInterface* ResolveWallpaper(UMaterialInterface* Surface, bool bWallPlate = false);
    void TickWallpaper(FVector PlayerFeet, float DeltaSeconds);
    void UpdatePausedWallpaper();
    const AFrontRoomsStreamedDoor* GetRelayBreakingDoor() const;
    bool EnsureModuleCatalog();
    bool RefreshStream(FVector WorldLocation, int32 ChunkBudget);
    void ResetOpening();
    void SyncReceptionDoors();
    void SyncExitDoor(bool bLocked);
    void ChangeFloorFromStair(APawn& Player);
    void ChangeFloorFromVestibule(APawn& Player);
    void BeginNextFloor(APawn& Player, int32 FloorSeed, int32 SeedTries, FVector Rebase);
    void UpdateVestibules(APawn& Player, FVector Feet, float DeltaSeconds);
    void UpdateStairwellAudio(const APlayerController& Player);
    bool BuildOutgoingVestibule(FFrontRoomsOpeningState& State, frontrooms::migration::GridCoord ExitCell, const FTransform& Threshold);
    void PrepareLowerFloorExit();
    void PhoneStairKeyTaken(FVector);
    void FileReadStationPlan();
    void TrackPhoneLocation(FVector Focus, float WorldSeconds);
    void UpdatePhoneRoomLighting(FVector HeldAt, float WorldSeconds, bool bForce = false);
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
    bool BuildChunk(FIntPoint Coord, frontrooms::migration::MapGenerator& Generator);
    UInstancedStaticMeshComponent* AddShellPart(FVector Offset, const TArray<FTransform>& Instances, UMaterialInterface* Material, bool bCollides = true);
    void RemoveChunk(FIntPoint Coord);
    void ClearChunks();
    void RefreshPerimeters();
    void RefreshWallDevices(bool bRecheckOcclusion);
    bool TransitionExcluded(frontrooms::migration::GridCoord Cell) const;
    EFrontRoomsDoorFinish DoorFinishForEdge(const FFrontRoomsDoorEdgeKey& Key, frontrooms::migration::MapGenerator* Generator) const;
    void RefreshDoors(frontrooms::migration::MapGenerator* Generator = nullptr);
    void RefreshWindows(frontrooms::migration::MapGenerator* Generator = nullptr);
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
    void SendPhoneTouchButton(bool bPressed);
    bool CanPressUseWithTouch() const;
    void SendUseTouch(bool bPressed);
    void AddTouchLook(FVector2D Degrees);
    bool TryTouchWorld(FVector2D Viewport, FVector2D ScreenPoints);
    FFrontRoomsTouchUsePresentation QueryTouchHudUse() const;
    void NotifyDoorLocked(FVector LockPoint, bool bRattle);
    void CalcCamera(float DeltaSeconds, FMinimalViewInfo& OutView) override;
    void MoveForward(float Value) override;
    void MoveRight(float Value) override;

protected:
    void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    void Tick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    float AdjustAuthoredMove(const frontrooms::migration::PlayerMoveFrame& Frame, float DeltaSeconds, bool bHeld) override;

private:
    void TurnPreview(float Value);
    void LookPreview(float Value);
    void UsePreviewDoor();
    void ReleasePreviewUse();
    void ClearWindowUse();
    FText UpdateWindowUse(AFrontRoomsStreamedWindow* Aimed, const FHitResult& Hit, FVector Eye, float Seconds);
    bool BeginWindowUse(AFrontRoomsStreamedWindow& Window, const FHitResult& Hit, FVector Eye, FVector Forward);
    void TickWindowVault(float Seconds);
    struct FLostReadView;
    TSharedPtr<FLostReadView> LostRead;
    bool ShowLostSheet(AFrontRoomsProceduralWorld& Runtime, FVector Eye, FVector Forward);
    bool CloseLostSheet(bool bForce = false);
    bool TryPhoneFromLostSheet(AFrontRoomsProceduralWorld& Runtime);
    void TickLostSheetRead(float RealSeconds, AFrontRoomsProceduralWorld& Runtime);
    void CancelReceptionWithBack();
    void ReleaseReceptionBack();
    void CloseReceptionCloseUp();
    bool PresentPickedUpCharger(const FTransform& DeskPose);
    void SyncReadingPause(APlayerController* Player, bool bNeedsPause);
    void TickDoorCamera(float MapSeconds, float RigSeconds, bool bTickMap, bool bTickRig, bool bPlaying);
    bool IsReadingCharger() const;
    void PressPhoneInput();
    void ReleasePhoneInput();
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
