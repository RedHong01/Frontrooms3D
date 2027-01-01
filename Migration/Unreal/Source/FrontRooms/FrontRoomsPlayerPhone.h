#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsPhoneRecords.h"
#include "../../../UnrealCore/FrontRoomsPhoneEvents.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneTouch.hpp"
#include "FrontRoomsPlayerPhone.generated.h"

class APawn;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;

UENUM(BlueprintType)
enum class EFrontRoomsPhoneRoomLamp : uint8 { Reserved, Off, Dead, Lit };
enum class EFrontRoomsPhoneScreenTone : uint8 { Auto, Light, Dark };

enum class EFrontRoomsPhonePose : uint8
{
    Away,
    Raising,
    Up,
    Docked
};

UENUM(BlueprintType)
enum class EFrontRoomsPhoneTarget : uint8
{
    None,
    Outlet,
    DockedPhone,
    Charger,
    NoCharger
};

enum class EFrontRoomsPhoneOutletKind : uint8
{
    Plate,
    HandyBox,
    FloorBox
};

enum class EFrontRoomsPhoneChargeLamp : uint8
{
    Off,
    Red,
    Green
};

struct FFrontRoomsPhoneAim
{
    EFrontRoomsPhoneTarget Target = EFrontRoomsPhoneTarget::None;
    FVector Point = FVector::ZeroVector;
    FVector Normal = FVector::ZeroVector;
    FName OutletKey;
    bool bStairLighting = false;
    FTransform PlugPose = FTransform::Identity;

    FText GetPrompt() const;
};

struct FFrontRoomsPhoneDockPose
{
    FVector Point = FVector::ZeroVector;
    FVector Normal = FVector::ForwardVector;
    FTransform Transformer = FTransform::Identity;
    FTransform Cradle = FTransform::Identity;
    TOptional<FTransform> Handset;
    bool bStairLighting = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsPhoneDocked, const FFrontRoomsPhoneDockPose&);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsPhoneUndocked, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsPhoneReaderChanged, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsPhoneSegmentLost, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(FFrontRoomsPhoneChargerCollected, FVector);

/** The player's phone and charger persist through streamed rooms and floor changes within a run. */
UCLASS()
class FRONTROOMS_API UFrontRoomsPlayerPhoneComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsPlayerPhoneComponent();

    static constexpr float FullSeconds = 240.0f;
    static constexpr float StartSeconds = 105.0f;
    static constexpr float Reach = 240.0f;
    static constexpr float ScreenOffSeconds = .10f;
    static constexpr int32 SegmentCount = 8;

    void StartPhoneRun(bool bEnabled = true, bool bHoldToRaise = false);
    void SetHoldToRaise(bool bHold) { bHoldToRaise = bHold; }
    void EndPhoneRun();
    /** The run's phone is not in the hand yet: it lies somewhere in the world, and until it is taken the player has none. */
    void LeaveLying();
    bool TakeLying();
    void TickPhone(TOptional<FVector> PlayerFeet, float WorldSeconds, float RealSeconds, bool bLive,
        bool bReaderOpen = false);

    /** Tab, Right Shoulder and Gamepad Select use toggle by default. HOLD callers also supply the held/release state. */
    bool HandlePhoneInput(bool bPressed, bool bHeld);
    /** Let go under the settings, which stop the phone's frames: the next live frame follows it. */
    void NoteInputReleased() { bInputHeld = false; }
    /** The settings end a raise by the game: after them HOLD wants the input held. */
    void EndMapCall() { bRaisedByMapCall = false; }
    bool UpdateSprintInput(bool bSprintHeld, bool bWinded, bool bCanUse);
    void PutAwayForCatch();
    bool RaiseOnMap(int32 Floor);
    int32 GetRequestedMapFloor() const { return RequestedMapFloor; }
    uint32 GetMapRequestRevision() const { return MapRequestRevision; }
    bool HandleUse(const APawn* Player, FVector Eye, FVector Forward);
    FFrontRoomsPhoneAim FindAim(const APawn* Player, FVector Eye, FVector Forward) const;

    void SetChargerPickup(USceneComponent* Presentation, FVector AimPoint, UPrimitiveComponent* AimProxy = nullptr);
    void FinalizeChargerCard();
    void RegisterOutlet(FName Key, EFrontRoomsPhoneOutletKind Kind, FTransform KitPose,
        TOptional<FTransform> PlugPose = {}, USceneComponent* Lifetime = nullptr,
        bool bStairLighting = false);
    void UnregisterOutlet(FName Key);
    static TOptional<EFrontRoomsPhoneOutletKind> OutletKindForKit(FName Kit);

    void SetHeldRoomLamps(TConstArrayView<EFrontRoomsPhoneRoomLamp> Lamps);
    void SetDockRoomLamps(TConstArrayView<EFrontRoomsPhoneRoomLamp> Lamps);
    void SetScreenTone(EFrontRoomsPhoneScreenTone Tone) { ScreenTone = Tone; }
    void SetScreenPreferences(bool bReduceEffects, bool bMapArrow)
    {
        bReduceScreenEffects = bReduceEffects;
        bShowMapArrow = bMapArrow;
    }
    bool WantsReducedScreenEffects() const { return bReduceScreenEffects; }
    bool ShowsMapArrow() const { return bShowMapArrow; }
    void SetPhoneByTap(bool bEnabled) { bPhoneByTap = bEnabled; }
    bool UsesPhoneByTap() const { return bPhoneByTap; }
    void SetTextPercent(int32 Percent) { TextPercent = FMath::Clamp(Percent, 100, 200); }
    int32 GetTextPercent() const { return TextPercent; }
    bool IsScreenDark(bool bDocked, bool bFallback = false) const;

    void SetRecordFloor(int32 Floor);
    void StoreStationPlan(int32 Floor, bool bExitLocked, TConstArrayView<FFrontRoomsPhoneMapCell> Cells = {},
        TConstArrayView<FIntPoint> Route = {}, TOptional<FIntPoint> YouAreHere = {}, bool bFileDocument = true, bool bStored = false);
    void FileStationPlan(int32 Floor, bool bExitLocked);
    void WalkMapCell(int32 Floor, FFrontRoomsPhoneMapCell Cell, FString RoomName = {});
    void EnterMapRoom(int32 Floor, FIntPoint Room, FIntPoint At, TConstArrayView<FFrontRoomsPhoneMapCell> Cells, FString Name,
        bool bContainsExitFront = false);
    frontrooms::migration::phoneEvents::Frame TickPhoneEvents(double Now, frontrooms::migration::phoneEvents::Page Page,
        bool bWorldRunning);
    TOptional<frontrooms::migration::phoneEvents::Date> GetPhoneEventDate(frontrooms::migration::phoneEvents::Cue Event) const;
    void StoreMapPlan(FFrontRoomsPhoneMapPlan Plan, FFrontRoomsPhoneDocument Document = {});
    void FilePhoneDocument(FFrontRoomsPhoneDocument Document);
    /** False while the phone takes no pages. */
    bool FileRulesPage(FFrontRoomsPhoneDocument Document, bool bOnTop);
    void AddMapMark(int32 Floor, EFrontRoomsPhoneMapMark Kind, FIntPoint Address);
    bool ToggleMapStamp(int32 Floor, FIntPoint Room, EFrontRoomsPhoneMapStamp Stamp);
    void MarkStairKeyTaken(int32 Floor);
    void MarkStairDoorUsed(int32 Floor);
    void OpenDocument(FStringView Id);
    const FFrontRoomsPhoneRecords& GetRecords() const { return Records; }

    bool IsActive() const { return bActive; }
    bool IsLying() const { return bLying; }
    bool IsRaised() const { return Pose == EFrontRoomsPhonePose::Raising || Pose == EFrontRoomsPhonePose::Up; }
    bool IsReaderOpen() const { return bReader; }
    bool IsDocked() const { return Pose == EFrontRoomsPhonePose::Docked; }
    bool HasCharger() const { return bHasCharger; }
    bool CanDock() const;
    bool IsCharging() const { return IsDocked() && Charge01 < 1.0f; }
    bool IsDead() const { return bActive && Charge01 <= 0.0f; }
    bool IsLowBatteryShown() const { return bLowBatteryShown; }
    bool ShouldSlowWorldInput() const { return bActive && bLive && (IsRaised() || bReader); }
    EFrontRoomsPhonePose GetPose() const { return Pose; }
    float GetCharge01() const { return Charge01; }
    float GetLift() const;
    bool UsesAsideLift() const { return bAsideLift; }
    void SetAsideBodyReady(bool bReady) { bAsideBodyReady = bReady; }
    bool UsesHoldToRaise() const { return bHoldToRaise; }
    bool OffersPutAwayHint() const { return !bHoldToRaise || bRaisedByMapCall; }
    bool IsLiveForPhone() const { return bActive && bLive; }
    /** Touch steers the game, with the phone in the hand or not taken yet. */
    bool IsLiveForTouch() const { return (bActive || bLying) && bLive; }
    bool HasHeldPhoneTouch() const { return bTouchDrives && bTouchHeld; }
    uint32 GetPhonePoseRevision() const { return PhonePoseRevision; }
    bool DrivePhoneTouch(float Lift, bool bHeld = true);
    void EndPhoneTouch(float SpeedToward = 0.f, float TravelPoints = 0.f);
    bool CommitPhoneTouch(bool bRaise, float SpeedToward, float TravelPoints);
    float GetRaiseProgress() const;
    float GetScreenPower() const;
    int32 GetSegments() const;
    EFrontRoomsPhoneChargeLamp GetChargeLamp() const;
    const FFrontRoomsPhoneDockPose& GetDockPose() const { return Dock; }

    // The host can take over the first set's desk pose and file its card when the reading shot closes.
    DECLARE_DELEGATE_RetVal_OneParam(bool, FChargerPresenter, const FTransform&);
    FChargerPresenter TryPresentCharger;
    FSimpleMulticastDelegate OnRaiseStarted;
    FSimpleMulticastDelegate OnLowerStarted;
    FSimpleMulticastDelegate OnLowered;
    FSimpleMulticastDelegate OnLowWarning;
    FSimpleMulticastDelegate OnDied;
    FSimpleMulticastDelegate OnChargeFull;
    FFrontRoomsPhoneSegmentLost OnSegmentLost;
    FFrontRoomsPhoneChargerCollected OnChargerCollected;
    FFrontRoomsPhoneDocked OnDocked;
    FFrontRoomsPhoneUndocked OnUndocked;
    FSimpleMulticastDelegate OnScreenChanged;
    FFrontRoomsPhoneReaderChanged OnReaderChanged;

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    struct FOutlet
    {
        FName Key;
        EFrontRoomsPhoneOutletKind Kind = EFrontRoomsPhoneOutletKind::Plate;
        FTransform KitPose = FTransform::Identity;
        TOptional<FTransform> PlugPose;
        TWeakObjectPtr<USceneComponent> Lifetime;
        bool bTracksLifetime = false;
        bool bStairLighting = false;
    };

    UPROPERTY()
    TObjectPtr<UStaticMesh> CradleAnchorMesh;

    TArray<FOutlet> Outlets;
    TWeakObjectPtr<USceneComponent> ChargerPickup;
    TWeakObjectPtr<UPrimitiveComponent> ChargerProxy;
    FVector ChargerAimPoint = FVector::ZeroVector;
    FFrontRoomsPhoneDockPose Dock;
    FFrontRoomsPhoneRecords Records;
    frontrooms::migration::phoneEvents::Scheduler PhoneEventScheduler;
    frontrooms::migration::phoneEvents::Presentation PhoneEventPresentation;
    frontrooms::migration::phoneEvents::Date PhoneRunStamp;
    int32 RecordFloor = 1;
    TOptional<int32> PendingChargerCardFloor;
    TOptional<bool> HeldRoomDark;
    TOptional<bool> DockRoomDark;
    EFrontRoomsPhoneScreenTone ScreenTone = EFrontRoomsPhoneScreenTone::Auto;
    bool bReduceScreenEffects = false;
    bool bShowMapArrow = true;
    bool bPhoneByTap = false;
    int32 TextPercent = 100;
    int32 RequestedMapFloor = 0;
    uint32 MapRequestRevision = 0;
    EFrontRoomsPhonePose Pose = EFrontRoomsPhonePose::Away;
    float Charge01 = 0.0f;
    float RaiseElapsed = 0.0f;
    float RaiseFromLift = 0.0f;
    float LowerElapsed = 0.0f;
    float LowerFrom = 0.0f;
    float DrawLift = 0.0f;
    float LiftVelocity = 0.f;
    float MotionClock = 0.f;
    frontrooms::migration::phoneMotion::Motion AsideMotion;
    frontrooms::migration::phoneTouch::Trace<16> TouchLiftTrace;
    uint32 PhonePoseRevision = 0;
    float TouchLift = 0.f, TouchEndVelocity = 0.f;
    bool bTouchDrives = false, bTouchHeld = false, bTouchSetAside = false, bTouchEnded = false;
    bool bAsideBodyReady = false;
    bool bAsideLift = false;
    bool bLiftSettled = true;
    bool bActive = false;
    bool bLying = false;
    bool bLive = false;
    bool bHoldToRaise = false;
    bool bSprintWasEligible = false;
    bool bSprintWasHeld = false;
    bool bRaisedByMapCall = false;
    bool bInputHeld = false;
    bool bHasCharger = false;
    bool bReader = false;
    bool bLowBatteryShown = false;

    bool CanMutate() const;
    void Raise();
    void Lower();
    void Undock(bool bWalkedAway);
    void UpdateChargerPickup() const;
    void TickBattery(float Seconds);
    void TickLift(float Seconds);
    bool HasClearAim(const APawn* Player, FVector Eye, FVector Point, const UPrimitiveComponent* Proxy = nullptr) const;
    FFrontRoomsPhoneDockPose ResolveDockPose(const APawn* Player, const FFrontRoomsPhoneAim& Aim) const;
};
