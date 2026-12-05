#pragma once

#include "Blueprint/UserWidget.h"
#include "FrontRoomsOpeningEntrance.h"
#include "FrontRoomsCaptions.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsTitleVignetteArt.h"
#include "FrontRoomsTitleWallFixtures.h"
#include "FrontRoomsTitleAir.h"
#include "FrontRoomsTitleDoor.h"
#include "../../../UnrealCore/FrontRoomsTitleLampTiming.hpp"
#include "../../../UnrealCore/FrontRoomsTitleStream.hpp"
#include "../../../UnrealCore/FrontRoomsTitleLightGate.hpp"
#include "../../../UnrealCore/FrontRoomsTitleWarmup.hpp"
#include "../../../UnrealCore/FrontRoomsTitleStartStrip.hpp"
#include "GameFramework/PlayerController.h"
#include "FrontRoomsCampaign.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTexture2D;
class AFrontRoomsTitleCamera;
class FFrontRoomsPhoneTouchInput;
class SFrontRoomsTouchHud;

UCLASS()
class AFrontRoomsCampaignController : public APlayerController
{
    GENERATED_BODY()

public:
    AFrontRoomsCampaignController();
    bool InputKey(const FInputKeyEventArgs& Params) override;
    bool InputTouch(const FTouchId Id, const ETouchType::Type Type, const FVector2D& Location,
        const float Force, const uint64 Timestamp) override;
    void FlushPressedKeys() override;
    void SubmitGameplayTouchFrame(AFrontRoomsProceduralPreviewCharacter& ControlledCharacter);
    bool UsesTouchActionPrompt() const;
#if WITH_DEV_AUTOMATION_TESTS
    const SFrontRoomsTouchHud* GetTouchHudForTest() const;
#endif

protected:
    void SetupInputComponent() override;
    void PlayerTick(float DeltaSeconds) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    TSharedPtr<FFrontRoomsPhoneTouchInput> PhoneTouchInput;

    UFUNCTION(Exec)
    void StartCampaign();
    void RetryCampaign();
};

UCLASS()
class UFrontRoomsTitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Bind(AFrontRoomsTitleCamera& Stream);

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    TWeakObjectPtr<AFrontRoomsTitleCamera> Title;

    UPROPERTY()
    TObjectPtr<UTexture2D> Logo;
};

/** The title room pool remains in place when the player takes over. */
UCLASS(NotBlueprintable)
class AFrontRoomsTitleCamera : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsTitleCamera();
    bool InitializeStream();
    void ShowOn(APlayerController& Player);
    std::optional<frontrooms::migration::TitleHandoff> FindHandoff() const { return Stream.TryHandoff(); }
    void FinishTitle(AFrontRoomsProceduralWorld& World);
    float GetLogoOpacity() const;
    float GetCurtainOpacity() const { return Warmup.CurtainAlpha(); }
    bool ShouldShowStartPrompt() const { return Warmup.ShowPrompt(); }
    bool CanAcceptStart() const;
    void ConfigureWarmup(int32 Seed, bool bRetry);
    void StopWarmupForStart();
    FVector GetCrawlEye() const;
    void Tick(float DeltaSeconds) override;

protected:
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FFrontRoomsTitleTrofferFixtureTest;
    friend class FFrontRoomsTitleAirTest;
    friend class FFrontRoomsTitleWaterRippleTest;

    struct FSlotTroffer
    {
        TWeakObjectPtr<UStaticMeshComponent> Housing, Lens, Soil;
        FrontRoomsTitleLensDrive::FBinding LensDrive;
    };

    struct FRoom
    {
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UStaticMeshComponent> RearSeal;
        TWeakObjectPtr<UStaticMeshComponent> Returns[2];
        TWeakObjectPtr<UStaticMeshComponent> Floor, Ceiling, Header;
        TWeakObjectPtr<UStaticMeshComponent> SideWalls[2], Baseboards[2];
        TArray<FSlotTroffer> Fixtures;
        FrontRoomsTitleVignetteArt::FInstance Art;
        FrontRoomsTitleWallFixtures::FSlot WallFixtures;
        frontrooms::migration::TitleFamily Family = frontrooms::migration::TitleFamily::Level0;
        bool bDoorBuilt = false, bHasLightGate = false;
        TArray<TWeakObjectPtr<USpotLightComponent>> Lights;
        TArray<frontrooms::migration::TitleLampTiming> LampClocks;
        FFrontRoomsOpeningEntrance Door;
        FrontRoomsTitleDoor::FInstance AuthoredDoor;
        frontrooms::migration::TitleDoorLook DoorLook;
        float LampPortalGain = 1.f;
        bool bLampProfileValid = false, bLampsCued = false;
        bool bLampsDimmed = false;
        bool bDoorWasOpen = false;
        int32 Sequence = INDEX_NONE;
    };

    frontrooms::migration::TitleStream Stream;
    frontrooms::migration::TitleWarmup Warmup;
    frontrooms::migration::TitleLightGate LightGate;
    FrontRoomsTitleAir::FState TitleAir;
    TWeakObjectPtr<UMaterialInstanceDynamic> AmbientTone;
    TSharedPtr<FrontRoomsTitleVignetteArt::FCatalog> Vignettes;
    TSharedPtr<FrontRoomsTitleDoor::FCatalog> TitleDoors;
    TWeakObjectPtr<AFrontRoomsProceduralWorld> WarmSlot;
    TWeakObjectPtr<USceneCaptureComponent2D> WarmCapture;
    bool bWarmPrebuildFinished = false;
    bool bWarmAttempted = false;
    bool bWarmReadback = false;
    int32 WarmViews = 0;
    int32 WarmDrawFrames = 0;
    std::array<FRoom, frontrooms::migration::TitleStream::RoomCount> Rooms;
    TWeakObjectPtr<AFrontRoomsProceduralWorld> Runtime;
    TWeakObjectPtr<APlayerController> Viewer;
    int32 Terminal = INDEX_NONE;
    double TitleWaterSeconds = 0.;
    frontrooms::title_start_strip::Retirement StartStripRetirement;
    bool bRetiringLights = false;
    TMap<TWeakObjectPtr<ULocalLightComponent>, float> RetiringLights;
    bool bInitialized = false;
    bool bCrawlBeforeHandoff = true;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(Transient)
    TObjectPtr<UFrontRoomsTitleWidget> Overlay;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> Cube;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> TrofferHousingL0;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> TrofferHousingL1;

    void TickWarmup(float DeltaSeconds);
    void BuildWarmupSlot();
    bool DrawWarmupSlot();
    void DiscardWarmupSlot();
    bool MakeRoom(FRoom& Room, int32 InitialSequence);
    void ShowRoom(FRoom& Room, bool bShow);
    void UpdateSlotTrofferDetail(FRoom& Room, bool bReleased);
    void ApplySlotTrofferShadows(FRoom& Room);
    void UpdateRooms(float DeltaSeconds);
    void UpdateWaterRipples(float DeltaSeconds);
    void SelectProgramme();
    void ApplyVignette(FRoom& Room, const frontrooms::migration::TitleRoom& Slot);
    void UpdateRoomDoor(FRoom& Room, const frontrooms::migration::TitleRoom& Slot);
    void ResetRoomLamps(FRoom& Room, const frontrooms::migration::TitleRoom& Slot, bool bPoolDoorReveal);
    void CaptureRetiringLights();
    bool DisposeOneRetainedRoom();
    UStaticMeshComponent* Box(USceneComponent& Parent, FVector Location, FVector Size,
        UMaterialInterface* Material, bool bSolid);
};

UCLASS(NotBlueprintable)
class AFrontRoomsCampaignMode : public AFrontRoomsExitPreviewMode
{
    GENERATED_BODY()

public:
    AFrontRoomsCampaignMode();
    bool StartFromTitle(APlayerController& Player);
    void ShowCaught(APlayerController& Player, int32 Floor, int32 Explored);
    bool TryAgain(APlayerController& Player, bool bDelayedInput);
    void ToggleCampaignPause(APlayerController& Player);
    void EndCampaignFromPause(APlayerController& Player);
    bool IsCampaignPaused() const { return bCampaignPaused; }
    void SetSoundCaptions(bool bEnabled);
    bool AreSoundCaptionsEnabled() const { return bSoundCaptions; }
    void PostSoundCaption(const TCHAR* Text, TOptional<FVector> Source, float Seconds, float RangeCm);
    const FrontRoomsCaptions::FQueue& GetSoundCaptions() const { return SoundCaptions; }

protected:
    void Tick(float DeltaSeconds) override;
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void StartPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
    bool CanCreateRuntimeWorld() const override { return PendingHandoff.has_value() || bStarted; }
    void ConfigureRuntimeWorld(AFrontRoomsProceduralWorld& Runtime) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<AFrontRoomsTitleCamera> Title;
    std::optional<frontrooms::migration::TitleHandoff> PendingHandoff;
    bool bStarted = false;
    bool bHasFixedSeed = false;
    bool bCaught = false;
    bool bRetryAfterStartup = false;
    double CaughtAt = 0.0;
    TSharedPtr<SWidget> CaughtOverlay;
    TSharedPtr<SWidget> PauseOverlay;
    TSharedPtr<SWidget> RelayReadout;
    TSharedPtr<SWidget> CaptionOverlay;
    FrontRoomsCaptions::FQueue SoundCaptions;
    bool bSoundCaptions = false;
    bool bCampaignPaused = false;
    int32 PauseTab = 0;

    void LoadPlayerPreferences();
    void ShowPauseOverlay(APlayerController& Player, int32 Tab);
    void RemovePauseOverlay();
    void UpdateRelayReadout();
};
