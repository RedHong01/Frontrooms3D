#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "../../../UnrealCore/FrontRoomsPhoneHints.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneTouchCues.hpp"
#include "../../../UnrealCore/FrontRoomsStickHints.hpp"
#include "FrontRoomsPhoneHintOverlaySubsystem.generated.h"

class AFrontRoomsCampaignController;
class FFrontRoomsStoredPlanPresenter;
struct FFrontRoomsStoredPlanPromptSample;
class APawn;
class SFrontRoomsPhoneHintOverlay;
class UFrontRoomsPhoneVisualsComponent;
class UFrontRoomsPlayerPhoneComponent;
class UGameViewportClient;

// UI ownership follows the local player, so the learned masks survive campaign level travel.
UCLASS()
class UFrontRoomsPhoneHintOverlaySubsystem final : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;
    void PlayerControllerChanged(APlayerController* NewController) override;

    bool PhoneHintsOn() const;
    void SetPhoneHintsEnabled(bool bEnabled);
    /** The map's legend for this frame's picture: INDEX_NONE, one row, or LegendRows for all of it. */
    int32 StepMapLegend(bool bMapUp, bool bDrawn, float Delta, int32 TypeScale);
    frontrooms::migration::phone_touch_cues::Chrome StepTouchPhoneCues(
        frontrooms::migration::phone_touch_cues::State& State,
        const frontrooms::migration::phone_touch_cues::Frame& Frame);
    void TouchPhoneStrokeCommitted(frontrooms::migration::phone_touch_cues::Stroke Stroke);
    bool StickHintsOn() const;
    void SetStickHintsEnabled(bool bEnabled);
    frontrooms::migration::stick_hints::Output StepStickHints(frontrooms::migration::stick_hints::State& State,
        const frontrooms::migration::stick_hints::Input& Input);
    void SetStoredPlanRead(bool bReading, bool bFullView = false, bool bCanGetCloser = false, bool bPhoneOffered = false);
#if WITH_DEV_AUTOMATION_TESTS
    const FFrontRoomsStoredPlanPromptSample* StoredPlanPromptForTest() const;
    /** What the line for the lowered phone says from left to right, and where it was painted, in pixels from the bottom left. Empty while none shows. */
    FString BackLineForTest(float& OutAlpha, FBox2D& OutPixels) const;
#endif

private:
    using FHints = frontrooms::migration::phone_hints::State;
    using FLearning = frontrooms::migration::phone_hints::Learning;
    using FStoredMasks = frontrooms::migration::phone_hints::LearnedMasks;
    using FBackState = frontrooms::migration::phone_hints::BackState;
    using FBackLearning = frontrooms::migration::phone_hints::BackLearning;
    using EDevice = frontrooms::migration::phone_hints::Device;
    using EHint = frontrooms::migration::phone_hints::Hint;

    void TickWorld(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    void BindPawn(APawn* Pawn);
    void BindPhone(UFrontRoomsPlayerPhoneComponent* Phone);
    void DetachOverlay();
    void SaveIfPending();
    void SaveTouchLearningToCache();
    void SaveStickLearningToCache();
    void SaveBackLearningToCache();
    void SaveMapLegendToCache();
    void CountOwnRaise(const AFrontRoomsCampaignController& Player);
    bool HasUnlearnedHardwareHints(bool bTouchMode) const;
    void HintUsed(EDevice Device, EHint Hint);
    void PhoneScreenChanged();
    void PhoneReaderChanged(bool bReaderOpen);
    EDevice PollDevice(const AFrontRoomsCampaignController& Player);

    TWeakObjectPtr<AFrontRoomsCampaignController> Controller;
    TWeakObjectPtr<UFrontRoomsPhoneVisualsComponent> Visuals;
    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> Phone;
    TWeakObjectPtr<UGameViewportClient> OverlayViewport;
    TSharedPtr<SFrontRoomsPhoneHintOverlay> Overlay;
    TSharedPtr<FFrontRoomsStoredPlanPresenter> StoredPlanPrompt;
    FDelegateHandle WorldTickHandle, BackgroundHandle, PawnHandle, ObserverHandle, ScreenHandle, ReaderHandle;
    FHints HintState;
    FLearning Learning;
    FStoredMasks Saved;
    TMap<FKey, double> PressAt;
    frontrooms::migration::phone_touch_cues::Learning TouchLearning;
    frontrooms::migration::phone_touch_cues::Flags CachedTouchLearning;
    frontrooms::migration::stick_hints::Learning StickLearning;
    frontrooms::migration::stick_hints::Flags CachedStickLearning;
    FBackState BackState;
    FBackLearning BackLearning;
    frontrooms::migration::phone_hints::BackCounts CachedBackLearning;
    frontrooms::migration::phone_hints::MapLegend MapLegend;
    float CachedMapLegend = 0.f;
    frontrooms::migration::phone_hints::MouseTravel Mouse;
    bool bTouchLearningNeedsFlush = false;
    EDevice LastDevice = EDevice::None;
    EDevice SemanticDevice = EDevice::None;
    double InputClock = 0.;
    uint32 SeenMapRequest = 0;
    bool bWasRaised = false;
    bool bScreenEdge = false;
    bool bWasSettingsPaused = false;
};
