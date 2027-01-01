#include "FrontRoomsPlayerPhone.h"
#include "HAL/IConsoleManager.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "FrontRoomsPlayerPhone"

namespace
{
    // FrontRoomsPhone, FrontRoomsPhoneDocks and FrontRoomsPhoneCharger.
    constexpr float RaiseSeconds = 0.35f;
    constexpr float LowerSeconds = 0.30f;
    constexpr float WarningAt = 1.0f / UFrontRoomsPlayerPhoneComponent::SegmentCount;
    constexpr float FastUntil = 0.75f;
    constexpr float FastSeconds = 18.0f;
    constexpr float SlowSeconds = 60.0f;
    constexpr float AimTolerance = 35.0f;
    constexpr float FrontGap = 5.0f;
    constexpr float WalkAwayDistance = 270.0f;
    constexpr float WallVisibilityOffset = 3.0f;

    bool IsNearAim(FVector Eye, FVector Forward, FVector Point, FVector Normal, double MaxOffset, double& Offset)
    {
        const FVector To = Point - Eye;
        if (To.SizeSquared() > FMath::Square(UFrontRoomsPlayerPhoneComponent::Reach)) return false;
        if (!Normal.IsNearlyZero() && FVector::DotProduct(-To, Normal) <= FrontGap) return false;
        const double Along = FVector::DotProduct(To, Forward);
        if (Along <= 0.0) return false;
        Offset = (To - Forward * Along).Size();
        return Offset <= MaxOffset;
    }

    FVector FacePoint(const FTransform& Kit, EFrontRoomsPhoneOutletKind Kind, FVector& Normal)
    {
        Normal = Kit.GetUnitAxis(EAxis::X);
        if (Kind == EFrontRoomsPhoneOutletKind::FloorBox) Normal.Z = 0.0;
        Normal = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        switch (Kind)
        {
        case EFrontRoomsPhoneOutletKind::HandyBox:
            return Kit.GetLocation() + Normal * 5.5;
        case EFrontRoomsPhoneOutletKind::FloorBox:
            return Kit.GetLocation() + FVector::UpVector * 10.0 + Normal * 6.0;
        default:
            return Kit.GetLocation() + Normal * 0.8;
        }
    }

    FTransform DefaultPlugPose(FVector Face, FVector Normal)
    {
        // A registered station outlet without a socket pose is the upright duplex convention.
        const FVector Up = FMath::Abs(Normal.Z) > 0.99 ? FVector::ForwardVector : FVector::UpVector;
        FTransform Pose(FRotationMatrix::MakeFromXZ(Normal, Up).ToQuat(), Face);
        Pose.AddToTranslation(Pose.TransformVectorNoScale(FVector(-0.14, 0.0, 1.945)));
        return Pose;
    }
}

FText FFrontRoomsPhoneAim::GetPrompt() const
{
    switch (Target)
    {
    case EFrontRoomsPhoneTarget::Outlet:
        return LOCTEXT("Dock", "E  ·  CHARGE PHONE");
    case EFrontRoomsPhoneTarget::DockedPhone:
        return LOCTEXT("Grab", "E  ·  TAKE PHONE");
    case EFrontRoomsPhoneTarget::Charger:
        return LOCTEXT("TakeCharger", "E  ·  TAKE CHARGER");
    case EFrontRoomsPhoneTarget::NoCharger:
        return LOCTEXT("NoCharger", "NO CHARGER");
    default:
        return FText::GetEmpty();
    }
}

UFrontRoomsPlayerPhoneComponent::UFrontRoomsPlayerPhoneComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CradleMesh(
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_PhoneCradle/Kit_PhoneCradle_Kit_PhoneCradle_LOD0.Kit_PhoneCradle_Kit_PhoneCradle_LOD0"),
        LOAD_NoWarn);
    CradleAnchorMesh = CradleMesh.Get();
}

void UFrontRoomsPlayerPhoneComponent::StartPhoneRun(bool bEnabled, bool bHold)
{
    if (!CanMutate()) return;
    EndPhoneRun();
    bActive = bEnabled;
    bHoldToRaise = bHold;
    Charge01 = bEnabled ? StartSeconds / FullSeconds : 0.0f;
    if (bEnabled)
    {
        const auto Now = FDateTime::Now();
        PhoneRunStamp = frontrooms::migration::phoneEvents::PaperNight(Now.GetMonth(), Now.GetDay(), Now.GetHour());
    }
}

void UFrontRoomsPlayerPhoneComponent::LeaveLying()
{
    if (!CanMutate() || !bActive) return;
    if (IsRaised()) Lower();
    bActive = false;
    bLying = true;
}

bool UFrontRoomsPlayerPhoneComponent::TakeLying()
{
    if (!CanMutate() || !bLying) return false;
    bLying = false;
    bActive = true;
    return true;
}

void UFrontRoomsPlayerPhoneComponent::EndPhoneRun()
{
    if (IsDocked()) Undock(false);
    if (IsRaised()) Lower();
    bLying = false;
    bActive = bLive = bReader = bHasCharger = bLowBatteryShown = false;
    bRaisedByMapCall = bInputHeld = false;
    RequestedMapFloor = 0;
    PendingChargerCardFloor.Reset();
    HeldRoomDark.Reset();
    DockRoomDark.Reset();
    ++MapRequestRevision;
    Pose = EFrontRoomsPhonePose::Away;
    Charge01 = DrawLift = RaiseElapsed = RaiseFromLift = LowerElapsed = LowerFrom = 0.0f;
    MotionClock = LiftVelocity = TouchLift = TouchEndVelocity = 0.f;
    AsideMotion = {};
    TouchLiftTrace.Clear();
    bTouchDrives = bTouchHeld = bTouchSetAside = bTouchEnded = false;
    ++PhonePoseRevision;
    bAsideBodyReady = bAsideLift = false;
    bLiftSettled = true;
    bSprintWasEligible = false;
    bSprintWasHeld = false;
    Dock = {};
    Records.Clear();
    PhoneEventScheduler = {};
    PhoneEventPresentation = {};
    PhoneRunStamp = {};
    RecordFloor = 1;
    Outlets.Reset();
    if (UPrimitiveComponent* Proxy = ChargerProxy.Get()) Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChargerPickup.Reset();
    ChargerProxy.Reset();
}

void UFrontRoomsPlayerPhoneComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    EndPhoneRun();
    Super::EndPlay(EndPlayReason);
}

bool UFrontRoomsPlayerPhoneComponent::CanMutate() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

bool UFrontRoomsPlayerPhoneComponent::CanDock() const
{
    return bActive && bHasCharger && bLive && Pose == EFrontRoomsPhonePose::Away;
}

int32 UFrontRoomsPlayerPhoneComponent::GetSegments() const
{
    return FMath::Clamp(FMath::CeilToInt(Charge01 * SegmentCount - 0.0001f), 0, SegmentCount);
}

float UFrontRoomsPlayerPhoneComponent::GetLift() const
{
    if (bAsideLift) return DrawLift;
    const float Left = 1.0f - DrawLift;
    return 1.0f - Left * Left * Left;
}

float UFrontRoomsPlayerPhoneComponent::GetRaiseProgress() const
{
    if (Pose == EFrontRoomsPhonePose::Up) return 1.f;
    return Pose == EFrontRoomsPhonePose::Raising ? FMath::Clamp(RaiseElapsed / RaiseSeconds, 0.f, 1.f) : 0.f;
}

float UFrontRoomsPlayerPhoneComponent::GetScreenPower() const
{
    if (IsRaised() || IsDocked()) return 1.f;
    if (DrawLift <= 0.f) return 0.f;
    return 1.f - FMath::Clamp(LowerElapsed / ScreenOffSeconds, 0.f, 1.f);
}

EFrontRoomsPhoneChargeLamp UFrontRoomsPlayerPhoneComponent::GetChargeLamp() const
{
    if (!IsDocked()) return EFrontRoomsPhoneChargeLamp::Off;
    return Charge01 < FastUntil ? EFrontRoomsPhoneChargeLamp::Red : EFrontRoomsPhoneChargeLamp::Green;
}

bool UFrontRoomsPlayerPhoneComponent::HandlePhoneInput(bool bPressed, bool bHeld)
{
    bInputHeld = bHeld;
    if (!CanMutate() || !bActive || !bLive) return false;
    if (bHoldToRaise)
    {
        if (bPressed) bRaisedByMapCall = false;
        if (bPressed && bHeld && !IsRaised()) Raise();
        else if (!bHeld && IsRaised() && !bReader && !bRaisedByMapCall)
        {
            Lower();
            return true;
        }
        return bPressed;
    }

    if (!bPressed) return false;
    if (IsRaised()) Lower();
    else Raise();
    return true;
}

bool UFrontRoomsPlayerPhoneComponent::UpdateSprintInput(bool bSprintHeld, bool bWinded, bool bCanUse)
{
    if (!CanMutate()) return false;
    // The key is followed while the phone still lies on the desk: held since before the take, it is no press that puts the phone away.
    const bool bEligible = bSprintHeld && !bWinded;
    const bool bPressed = bEligible && !bSprintWasEligible;
    const bool bWindedPress = bWinded && bSprintHeld && !bSprintWasHeld;
    bSprintWasEligible = bEligible;
    bSprintWasHeld = bSprintHeld;
    if (!bActive || !(bPressed || bWindedPress) || !bCanUse || !IsRaised()) return false;
    Lower();
    return true;
}

void UFrontRoomsPlayerPhoneComponent::PutAwayForCatch()
{
    if (!CanMutate() || !bActive) return;
    bLive = false;
    if (IsRaised()) Lower();
    if (IsDocked()) Undock(false);
}

bool UFrontRoomsPlayerPhoneComponent::RaiseOnMap(int32 Floor)
{
    if (!CanMutate() || !bActive || IsDead() || Floor < 1) return false;
    bReader = false;
    if (!IsRaised()) Raise();
    bRaisedByMapCall = true;
    RequestedMapFloor = Floor;
    ++MapRequestRevision;
    return true;
}

bool UFrontRoomsPlayerPhoneComponent::DrivePhoneTouch(float Lift, bool bHeld)
{
    if (!CanMutate() || !IsLiveForPhone() || IsDocked()) return false;
    if (bLiftSettled) bAsideLift = bAsideBodyReady;
    if (!bAsideLift) return false;
    if (!bTouchDrives)
    {
        TouchLiftTrace.Clear();
        bTouchSetAside = IsRaised();
    }
    bTouchDrives = true;
    bTouchHeld = bHeld;
    bTouchEnded = false;
    TouchLift = FMath::Clamp(Lift, 0.f, 1.f);
    return true;
}

void UFrontRoomsPlayerPhoneComponent::EndPhoneTouch(float SpeedToward, float TravelPoints)
{
    if (!bTouchDrives) return;
    bTouchDrives = bTouchHeld = false;
    bTouchEnded = true;
    TouchEndVelocity = SpeedToward != 0.f && TravelPoints > 0.f ?
        (bTouchSetAside ? -SpeedToward : SpeedToward) / TravelPoints :
        TouchLiftTrace.Speed(MotionClock, frontrooms::migration::phoneTouch::VelocityWindow, LiftVelocity, false);
}

bool UFrontRoomsPlayerPhoneComponent::CommitPhoneTouch(bool bRaise, float SpeedToward, float TravelPoints)
{
    if (!CanMutate() || !IsLiveForPhone() || bRaise == IsRaised()) return false;
    EndPhoneTouch(SpeedToward, TravelPoints);
    bInputHeld = bRaise; // the finger that brings it in holds it, until it is lifted
    if (bRaise) Raise();
    else Lower();
    return true;
}

void UFrontRoomsPlayerPhoneComponent::Raise()
{
    EndPhoneTouch();
    ++PhonePoseRevision;
    if (IsDocked()) Undock(false);
    if (bLiftSettled) bAsideLift = bAsideBodyReady;
    const bool bStillInScreenOffBeat = Pose == EFrontRoomsPhonePose::Away && LowerElapsed < ScreenOffSeconds;
    RaiseFromLift = bStillInScreenOffBeat ? DrawLift : 0.f;
    Pose = EFrontRoomsPhonePose::Raising;
    RaiseElapsed = 0.f;
    bLiftSettled = false;
    if (!bAsideLift) DrawLift = RaiseFromLift;
    OnRaiseStarted.Broadcast();
}

void UFrontRoomsPlayerPhoneComponent::Lower()
{
    EndPhoneTouch();
    ++PhonePoseRevision;
    if (bLiftSettled) bAsideLift = bAsideBodyReady;
    bLiftSettled = false;
    Pose = EFrontRoomsPhonePose::Away;
    LowerFrom = DrawLift;
    LowerElapsed = 0.0f;
    bReader = false;
    bRaisedByMapCall = false;
    OnLowerStarted.Broadcast();
    OnLowered.Broadcast();
}

void UFrontRoomsPlayerPhoneComponent::Undock(bool bWalkedAway)
{
    ++PhonePoseRevision;
    Pose = EFrontRoomsPhonePose::Away;
    bLowBatteryShown = Charge01 > 0.0f && Charge01 <= WarningAt;
    PhoneEventScheduler.Undocked();
    OnUndocked.Broadcast(bWalkedAway);
    Dock = {};
}

void UFrontRoomsPlayerPhoneComponent::TickPhone(TOptional<FVector> PlayerFeet, float WorldSeconds, float RealSeconds,
    bool bInLiveWorld, bool bReaderOpen)
{
    if (!CanMutate()) return;
    if (bLying) bLive = bInLiveWorld;
    if (!bActive) return;
    Outlets.RemoveAll([](const FOutlet& Outlet) { return Outlet.bTracksLifetime && !Outlet.Lifetime.IsValid(); });
    bLive = bInLiveWorld;
    bReader = bReaderOpen && IsRaised();
    // HOLD: up while held, whatever was open when the input was let go (a page being read, the settings, a close-up).
    if (bLive && bHoldToRaise && !bInputHeld && !bReader && !bRaisedByMapCall && IsRaised()) Lower();
    TickLift(FMath::Max(0.0f, RealSeconds));
    if (!bLive) return;
    TickBattery(FMath::Max(0.0f, WorldSeconds));
    if (IsDocked() && PlayerFeet.IsSet() && FVector::DistSquared2D(PlayerFeet.GetValue(), Dock.Point) > FMath::Square(WalkAwayDistance))
        Undock(true);
}

void UFrontRoomsPlayerPhoneComponent::TickLift(float Seconds)
{
    MotionClock += Seconds;
    const bool bRaised = IsRaised();
    const float Before = GetLift();
    if (bAsideLift)
    {
        if (bRaised) RaiseElapsed += Seconds;
        else if (DrawLift > 0.f && !AsideMotion.wasRaised) LowerElapsed += Seconds;
        const auto* CameraMotion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        frontrooms::migration::phoneMotion::Input Input;
        Input.now = MotionClock;
        Input.raised = bRaised;
        Input.docked = IsDocked();
        Input.live = bLive;
        Input.lift = Before;
        Input.liftVelocity = LiftVelocity;
        Input.reduce = CameraMotion && CameraMotion->GetFloat() <= 0.f;
        Input.keyAsideAt = MotionClock + ScreenOffSeconds;
        if (!bLive) EndPhoneTouch();
        if (bTouchDrives) TouchLiftTrace.Add(MotionClock, TouchLift);
        Input.driven = bTouchDrives;
        Input.driveHeld = bTouchHeld;
        Input.driveValue = TouchLift;
        Input.driveEnded = bTouchEnded;
        Input.driveEndVelocity = TouchEndVelocity;
        const auto Out = AsideMotion.Tick(Input);
        bTouchEnded = false;
        DrawLift = Out.lift;
        bLiftSettled = Out.settled;
        if (bRaised && bLiftSettled) Pose = EFrontRoomsPhonePose::Up;
        LiftVelocity = Seconds > 0.f ? (DrawLift - Before) / Seconds : 0.f;
        return;
    }

    AsideMotion.wasRaised = bRaised;
    if (Pose == EFrontRoomsPhonePose::Raising)
    {
        RaiseElapsed += Seconds;
        const float Phase = GetRaiseProgress();
        DrawLift = FMath::Max(Phase, RaiseFromLift);
        if (Phase >= 1.f) Pose = EFrontRoomsPhonePose::Up;
    }
    else if (Pose == EFrontRoomsPhonePose::Away && DrawLift > 0.0f)
    {
        LowerElapsed += Seconds;
        const float Phase = FMath::Clamp((LowerElapsed - ScreenOffSeconds) / LowerSeconds, 0.f, 1.f);
        DrawLift = LowerFrom * (1.0f - Phase * Phase * Phase);
    }
    bLiftSettled = bRaised ? Pose == EFrontRoomsPhonePose::Up : DrawLift <= 0.f;
    LiftVelocity = Seconds > 0.f ? (GetLift() - Before) / Seconds : 0.f;
}

void UFrontRoomsPlayerPhoneComponent::TickBattery(float Seconds)
{
    if (Seconds <= 0.0f) return;
    if (IsRaised() && !bReader && Charge01 > 0.0f)
    {
        const float Before = Charge01;
        const int32 BeforeSegments = GetSegments();
        Charge01 = FMath::Max(0.0f, Charge01 - Seconds / FullSeconds);
        const int32 Segments = GetSegments();
        if (Segments < BeforeSegments) OnSegmentLost.Broadcast(Segments);
        if (Before > WarningAt && Charge01 <= WarningAt && Charge01 > 0.0f)
        {
            bLowBatteryShown = true;
            OnLowWarning.Broadcast();
        }
        if (Charge01 == 0.0f) OnDied.Broadcast();
    }
    else if (IsCharging())
    {
        if (Charge01 < FastUntil)
        {
            constexpr float FastRate = FastUntil / FastSeconds;
            const float FastTime = FMath::Min(Seconds, (FastUntil - Charge01) / FastRate);
            Charge01 = FMath::Min(FastUntil, Charge01 + FastRate * FastTime);
            Seconds -= FastTime;
        }
        if (Seconds > 0.0f)
        {
            constexpr float SlowRate = (1.0f - FastUntil) / SlowSeconds;
            Charge01 = FMath::Min(1.0f, Charge01 + SlowRate * Seconds);
        }
        if (Charge01 >= 1.0f) OnChargeFull.Broadcast();
    }
}

void UFrontRoomsPlayerPhoneComponent::SetChargerPickup(USceneComponent* Presentation, FVector AimPoint, UPrimitiveComponent* AimProxy)
{
    ChargerPickup = Presentation;
    ChargerAimPoint = AimPoint;
    ChargerProxy = AimProxy;
    UpdateChargerPickup();
}

void UFrontRoomsPlayerPhoneComponent::FinalizeChargerCard()
{
    if (!bActive || !CanMutate() || !PendingChargerCardFloor.IsSet()) return;
    const int32 Floor = *PendingChargerCardFloor;
    PendingChargerCardFloor.Reset();
    Records.FileChargerCard(Floor);
}

void UFrontRoomsPlayerPhoneComponent::UpdateChargerPickup() const
{
    if (USceneComponent* Presentation = ChargerPickup.Get()) Presentation->SetVisibility(!bHasCharger, true);
    if (UPrimitiveComponent* Proxy = ChargerProxy.Get())
        Proxy->SetCollisionEnabled(bActive && !bHasCharger ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void UFrontRoomsPlayerPhoneComponent::RegisterOutlet(FName Key, EFrontRoomsPhoneOutletKind Kind, FTransform KitPose,
    TOptional<FTransform> PlugPose, USceneComponent* Lifetime, bool bStairLighting)
{
    if (Key.IsNone()) return;
    // Registered mounts follow the live component through a whole-map relocation.
    // Fixtures with no component keep their supplied world-space poses.
    if (Lifetime)
    {
        const FTransform& Mount = Lifetime->GetComponentTransform();
        KitPose = KitPose.GetRelativeTransform(Mount);
        if (PlugPose) PlugPose = PlugPose->GetRelativeTransform(Mount);
    }
    FOutlet Outlet{Key, Kind, KitPose, MoveTemp(PlugPose), Lifetime, Lifetime != nullptr, bStairLighting};
    if (FOutlet* Previous = Outlets.FindByPredicate([Key](const FOutlet& Entry) { return Entry.Key == Key; }))
        *Previous = MoveTemp(Outlet);
    else
        Outlets.Add(MoveTemp(Outlet));
}

void UFrontRoomsPlayerPhoneComponent::UnregisterOutlet(FName Key)
{
    Outlets.RemoveAll([Key](const FOutlet& Outlet) { return Outlet.Key == Key; });
}

TOptional<EFrontRoomsPhoneOutletKind> UFrontRoomsPlayerPhoneComponent::OutletKindForKit(FName Kit)
{
    static const TArray<FName> Plates = {
        TEXT("Kit_OutletDuplex"), TEXT("Kit_OutletDuplex_Steel"), TEXT("Kit_OutletDuplex20"), TEXT("Kit_OutletDuplex_Cracked"),
        TEXT("Kit_OutletDuplex_Jumbo"), TEXT("Kit_OutletDuplex_Scorched"), TEXT("Kit_OutletBare")
    };
    if (Plates.Contains(Kit)) return EFrontRoomsPhoneOutletKind::Plate;
    if (Kit == TEXT("Kit_OutletHandyBox")) return EFrontRoomsPhoneOutletKind::HandyBox;
    if (Kit == TEXT("Kit_FloorBoxTombstone") || Kit == TEXT("Kit_FloorBoxTombstone2")) return EFrontRoomsPhoneOutletKind::FloorBox;
    return {};
}

namespace
{
    bool RoomIsDark(TConstArrayView<EFrontRoomsPhoneRoomLamp> Lamps)
    {
        bool bCounted = false;
        for (EFrontRoomsPhoneRoomLamp Mode : Lamps)
        {
            if (Mode == EFrontRoomsPhoneRoomLamp::Reserved) continue;
            if (Mode == EFrontRoomsPhoneRoomLamp::Lit) return false;
            bCounted = true;
        }
        return bCounted;
    }
}

void UFrontRoomsPlayerPhoneComponent::SetHeldRoomLamps(TConstArrayView<EFrontRoomsPhoneRoomLamp> Lamps)
{
    if (bActive && CanMutate()) HeldRoomDark = RoomIsDark(Lamps);
}

void UFrontRoomsPlayerPhoneComponent::SetDockRoomLamps(TConstArrayView<EFrontRoomsPhoneRoomLamp> Lamps)
{
    if (IsDocked() && CanMutate()) DockRoomDark = RoomIsDark(Lamps);
}

bool UFrontRoomsPlayerPhoneComponent::IsScreenDark(bool bDocked, bool bFallback) const
{
    if (ScreenTone == EFrontRoomsPhoneScreenTone::Dark) return true;
    if (ScreenTone == EFrontRoomsPhoneScreenTone::Light) return false;
    if (bDocked && DockRoomDark.IsSet()) return *DockRoomDark;
    return HeldRoomDark.Get(bFallback);
}

void UFrontRoomsPlayerPhoneComponent::SetRecordFloor(int32 Floor)
{
    if (!bActive || !CanMutate()) return;
    const int32 NextFloor = FMath::Max(1, Floor);
    if (NextFloor != RecordFloor) PhoneEventScheduler.BeginFloor(NextFloor);
    RecordFloor = NextFloor;
}

void UFrontRoomsPlayerPhoneComponent::StoreStationPlan(int32 Floor, bool bExitLocked,
    TConstArrayView<FFrontRoomsPhoneMapCell> Cells, TConstArrayView<FIntPoint> Route, TOptional<FIntPoint> YouAreHere,
    bool bFileDocument, bool bStored)
{
    if (bActive && CanMutate()) Records.StoreStationPlan(Floor, bExitLocked, Cells, Route, YouAreHere, bFileDocument, bStored);
}

void UFrontRoomsPlayerPhoneComponent::FileStationPlan(int32 Floor, bool bExitLocked)
{
    if (bActive && CanMutate()) Records.FileStationPlan(Floor, bExitLocked);
}

void UFrontRoomsPlayerPhoneComponent::EnterMapRoom(int32 Floor, FIntPoint Room, FIntPoint At,
    TConstArrayView<FFrontRoomsPhoneMapCell> Cells, FString Name, bool bContainsExitFront)
{
    if (!bActive || !CanMutate()) return;
    if (Floor == RecordFloor) PhoneEventScheduler.EnterRoom({Room.X, Room.Y}, bContainsExitFront);
    Records.EnterMapRoom(Floor, Room, At, Cells, MoveTemp(Name));
}

frontrooms::migration::phoneEvents::Frame UFrontRoomsPlayerPhoneComponent::TickPhoneEvents(
    double Now, frontrooms::migration::phoneEvents::Page Page, bool bWorldRunning)
{
    if (!bActive || !CanMutate()) return {};
    const bool bUp = Pose == EFrontRoomsPhonePose::Up;
    if (bWorldRunning && bLive)
    {
        if (const auto Request = PhoneEventScheduler.Step({bHasCharger, bUp, IsDead(), bReader, Page}))
            PhoneEventPresentation.Queue(*Request, Now);
    }
    return PhoneEventPresentation.Step(Now, {Page, bUp, bLive, IsRaised(), IsDead(), bReader});
}

TOptional<frontrooms::migration::phoneEvents::Date> UFrontRoomsPlayerPhoneComponent::GetPhoneEventDate(
    frontrooms::migration::phoneEvents::Cue Event) const
{
    using namespace frontrooms::migration::phoneEvents;
    if (PhoneRunStamp.month == 0) return {};
    if (Event == Cue::FirstDockDate) return PhoneRunStamp;
    if (Event == Cue::B5Date) return YearBack(PhoneRunStamp);
    return {};
}

void UFrontRoomsPlayerPhoneComponent::StoreMapPlan(FFrontRoomsPhoneMapPlan Plan, FFrontRoomsPhoneDocument Document)
{
    if (!bActive || !CanMutate() || Plan.Floor < 1) return;
    Document.Floor = Plan.Floor;
    Records.StoreMapPlan(MoveTemp(Plan));
    if (!Document.Id.IsEmpty())
    {
        Document.bPlan = true;
        Records.File(MoveTemp(Document));
    }
}

void UFrontRoomsPlayerPhoneComponent::FilePhoneDocument(FFrontRoomsPhoneDocument Document)
{
    if (!bActive || !CanMutate() || Document.Floor <= 0 || Document.Id.IsEmpty()) return;
    if (Document.Floor == RecordFloor && Document.Id.StartsWith(TEXT("memo:"), ESearchCase::CaseSensitive) &&
        !Records.FindDocument(Document.Id))
        PhoneEventScheduler.Filed(TCHAR_TO_UTF8(*Document.Id));
    Records.File(MoveTemp(Document));
}

bool UFrontRoomsPlayerPhoneComponent::FileRulesPage(FFrontRoomsPhoneDocument Document, bool bOnTop)
{
    if (!bActive || !CanMutate()) return false;
    Records.Refile(MoveTemp(Document), bOnTop);
    return true;
}

void UFrontRoomsPlayerPhoneComponent::AddMapMark(int32 Floor, EFrontRoomsPhoneMapMark Kind, FIntPoint Address)
{
    if (bActive && CanMutate()) Records.AddMapMark(Floor, Kind, Address);
}

bool UFrontRoomsPlayerPhoneComponent::ToggleMapStamp(int32 Floor, FIntPoint Room, EFrontRoomsPhoneMapStamp Stamp)
{
    return bActive && CanMutate() && Records.ToggleMapStamp(Floor, Room, Stamp);
}

void UFrontRoomsPlayerPhoneComponent::WalkMapCell(int32 Floor, FFrontRoomsPhoneMapCell Cell, FString RoomName)
{
    if (bActive && CanMutate()) Records.WalkMapCell(Floor, Cell, MoveTemp(RoomName));
}

void UFrontRoomsPlayerPhoneComponent::MarkStairKeyTaken(int32 Floor)
{
    if (bActive && CanMutate()) Records.Happened(FFrontRoomsPhoneRecords::StairKeyCondition(Floor));
}

void UFrontRoomsPlayerPhoneComponent::MarkStairDoorUsed(int32 Floor)
{
    if (bActive && CanMutate()) Records.Happened(FFrontRoomsPhoneRecords::StairDoorCondition(Floor));
}

void UFrontRoomsPlayerPhoneComponent::OpenDocument(FStringView Id)
{
    if (bActive && CanMutate()) Records.OpenDocument(Id);
}

bool UFrontRoomsPlayerPhoneComponent::HasClearAim(const APawn* Player, FVector Eye, FVector Point,
    const UPrimitiveComponent* Proxy) const
{
    const UWorld* World = GetWorld();
    if (!World) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsPhoneAim), false, Player);
    if (Proxy) Query.AddIgnoredComponent(Proxy);
    return !World->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Query);
}

FFrontRoomsPhoneAim UFrontRoomsPlayerPhoneComponent::FindAim(const APawn* Player, FVector Eye, FVector Forward) const
{
    FFrontRoomsPhoneAim Aim;
    if (!bActive || !bLive || IsRaised()) return Aim;

    Forward = Forward.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    double Offset = 0.0;
    if (IsDocked())
    {
        if (IsNearAim(Eye, Forward, Dock.Point, Dock.Normal, AimTolerance, Offset) &&
            HasClearAim(Player, Eye, Dock.Point + Dock.Normal * WallVisibilityOffset))
        {
            Aim.Target = EFrontRoomsPhoneTarget::DockedPhone;
            Aim.Point = Dock.Point;
            Aim.Normal = Dock.Normal;
        }
        return Aim;
    }

    if (!bHasCharger && ChargerPickup.IsValid() &&
        IsNearAim(Eye, Forward, ChargerAimPoint, FVector::ZeroVector, AimTolerance, Offset) &&
        HasClearAim(Player, Eye, ChargerAimPoint, ChargerProxy.Get()))
    {
        Aim.Target = EFrontRoomsPhoneTarget::Charger;
        Aim.Point = ChargerAimPoint;
        Aim.Normal = FVector::UpVector;
        return Aim;
    }

    double Best = AimTolerance;
    for (const FOutlet& Outlet : Outlets)
    {
        const USceneComponent* Lifetime = Outlet.Lifetime.Get();
        if (Outlet.bTracksLifetime && !Lifetime) continue;
        const auto ToWorld = [Lifetime](const FTransform& Pose)
        {
            return Lifetime ? Pose * Lifetime->GetComponentTransform() : Pose;
        };
        FVector Normal;
        const FVector Point = FacePoint(ToWorld(Outlet.KitPose), Outlet.Kind, Normal);
        if (!IsNearAim(Eye, Forward, Point, Normal, Best, Offset) ||
            !HasClearAim(Player, Eye, Point + Normal * WallVisibilityOffset)) continue;
        Best = Offset;
        Aim.Target = bHasCharger ? EFrontRoomsPhoneTarget::Outlet : EFrontRoomsPhoneTarget::NoCharger;
        Aim.Point = Point;
        Aim.Normal = Normal;
        Aim.OutletKey = Outlet.Key;
        Aim.bStairLighting = Outlet.bStairLighting;
        Aim.PlugPose = Outlet.PlugPose ? ToWorld(*Outlet.PlugPose) : DefaultPlugPose(Point, Normal);
    }
    return Aim;
}

bool UFrontRoomsPlayerPhoneComponent::HandleUse(const APawn* Player, FVector Eye, FVector Forward)
{
    if (!CanMutate()) return false;
    const FFrontRoomsPhoneAim Aim = FindAim(Player, Eye, Forward);
    switch (Aim.Target)
    {
    case EFrontRoomsPhoneTarget::Charger:
    {
        const USceneComponent* Set = ChargerPickup.Get();
        const FTransform Desk = Set ? Set->GetComponentTransform() : FTransform::Identity;
        bHasCharger = true;
        PendingChargerCardFloor = RecordFloor;
        UpdateChargerPickup();
        OnChargerCollected.Broadcast(Aim.Point);
        if (!Set || !TryPresentCharger.IsBound() || !TryPresentCharger.Execute(Desk)) FinalizeChargerCard();
        return true;
    }
    case EFrontRoomsPhoneTarget::DockedPhone:
        Undock(false);
        return true;
    case EFrontRoomsPhoneTarget::Outlet:
        if (!CanDock()) return false;
        Pose = EFrontRoomsPhonePose::Docked;
        EndPhoneTouch();
        ++PhonePoseRevision;
        DrawLift = LowerFrom = LiftVelocity = 0.0f;
        AsideMotion = {};
        bLiftSettled = true;
        bLowBatteryShown = false;
        Dock = ResolveDockPose(Player, Aim);
        DockRoomDark = HeldRoomDark;
        Records.Happened(TEXT("dock"));
        PhoneEventScheduler.Docked();
        OnDocked.Broadcast(Dock);
        return true;
    case EFrontRoomsPhoneTarget::NoCharger:
        // The outlet describes its refusal without triggering use or noise.
        return true;
    default:
        return false;
    }
}

FFrontRoomsPhoneDockPose UFrontRoomsPlayerPhoneComponent::ResolveDockPose(const APawn* Player,
    const FFrontRoomsPhoneAim& Aim) const
{
    FFrontRoomsPhoneDockPose Placement;
    Placement.Point = Aim.Point;
    Placement.Normal = Aim.Normal;
    Placement.Transformer = Aim.PlugPose;
    Placement.bStairLighting = Aim.bStairLighting;

    const FVector Forward = Aim.PlugPose.GetUnitAxis(EAxis::X).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
    const FQuat Stand = FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector).ToQuat();
    FVector CradlePoint = Aim.PlugPose.GetLocation() + Forward * 24.0 + Stand.GetRightVector() * 13.0;
    const FVector Probe = CradlePoint + FVector::UpVector * 5.0;
    CradlePoint.Z = Aim.PlugPose.GetLocation().Z - 31.0;
    if (const UWorld* World = GetWorld())
    {
        FHitResult Floor;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsPhoneCradleFloor), false, Player);
        if (World->LineTraceSingleByChannel(Floor, Probe, Probe - FVector::UpVector * 300.0, ECC_Visibility, Query))
            CradlePoint.Z = Floor.ImpactPoint.Z;
    }
    Placement.Cradle = FTransform(Stand, CradlePoint);
    if (!CradleAnchorMesh) return Placement;

    const UStaticMeshSocket* Seat = CradleAnchorMesh->FindSocket(TEXT("seat"));
    const UStaticMeshSocket* Up = CradleAnchorMesh->FindSocket(TEXT("seat_up"));
    const UStaticMeshSocket* Front = CradleAnchorMesh->FindSocket(TEXT("seat_front"));
    if (Seat && Up && Front)
    {
        const FVector SeatUp = Up->RelativeLocation - Seat->RelativeLocation;
        const FVector SeatForward = Front->RelativeLocation - Seat->RelativeLocation;
        const FQuat SeatRotation = FRotationMatrix::MakeFromXZ(SeatForward, SeatUp).ToQuat();
        Placement.Handset = FTransform(SeatRotation, Seat->RelativeLocation) * Placement.Cradle;
    }
    return Placement;
}

#undef LOCTEXT_NAMESPACE
