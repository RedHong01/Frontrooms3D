#include "FrontRoomsReception.h"
#include "FrontRoomsMobileHapticsSubsystem.h"

#include "../../../UnrealCore/FrontRoomsUnlockCues.hpp"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsDoorHandles.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsReadCue.h"
#include "FrontRoomsStationPlanArt.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "FrontRoomsUnlockShot.h"
#include "FrontRoomsWorldPrompt.h"
#include "FrontRoomsProceduralWorld.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "FrontRoomsReception"

namespace UnlockAudio = frontrooms::migration::unlockAudio;
namespace ReceptionHardware = frontrooms::migration::reception_door;
namespace ReadCue = frontrooms::migration::read_cue;

namespace
{
    bool HasInspectionThreat(const UFrontRoomsReceptionComponent& Gate)
    {
        const auto* Runtime = Cast<AFrontRoomsProceduralWorld>(Gate.GetOwner());
        return Runtime && Runtime->RelayInterruptsWatch();
    }

    FString CloseUpBackKey(const APlayerController* Player)
    {
        return FrontRoomsTitleControlsLegend::GetBackKey(FrontRoomsTitleControlsLegend::GetDevice(Player), Player);
    }

    constexpr float Reach = 240.0f;
    constexpr float FacingFront = 30.0f;
    constexpr float FacingConeDegrees = 20.0f;
    constexpr float UnlockCancelAfter = 0.20f;
    constexpr float UnlockCommit = UnlockAudio::Commit;
    constexpr float UnlockAjarStart = 1.00f;
    constexpr float UnlockLookEnd = 1.30f;
    constexpr float UnlockLookBlend = 0.20f;
    constexpr float UnlockMoveEnd = 1.45f;
    constexpr float UnlockDuration = 1.55f;

    bool IsWithinReach(FVector Eye, const FHitResult& Hit)
    {
        return Hit.bBlockingHit && FVector::DistSquared(Eye, Hit.ImpactPoint) <= FMath::Square(Reach);
    }

    UFrontRoomsReceptionSession* SessionOf(const UWorld* World)
    {
        UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
        return Game ? Game->GetSubsystem<UFrontRoomsReceptionSession>() : nullptr;
    }
}

UFrontRoomsReceptionComponent::UFrontRoomsReceptionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinderOptional<UTexture2D> StationPrint(
        TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Room.Prop_EvacPlan_A_Room"), LOAD_NoWarn);
    PlanTexture = StationPrint.Get();
    static ConstructorHelpers::FObjectFinderOptional<UTexture2D> PhaseZeroPrint(
        TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_RoomPhase0.Prop_EvacPlan_A_RoomPhase0"), LOAD_NoWarn);
    PhaseZeroTexture = PhaseZeroPrint.Get();
}

bool UFrontRoomsReceptionComponent::StartReception(FFrontRoomsDoorEdgeKey E1, TOptional<FFrontRoomsDoorEdgeKey> E2,
    bool bReadGate, bool bLookOnly, bool bEveryRun, bool bBodyDoors)
{
    if (!CanMutate() || (E2 && E1 == *E2)) return false;
    ResetReception();
    Doors = {E1};
    if (E2) Doors.Add(*E2);
    const UFrontRoomsReceptionSession* Session = SessionOf(GetWorld());
    bReadGateActive = bReadGate && (bEveryRun || !Session || !Session->bReadThisLaunch);
    bFaceOnly = bLookOnly;
    bBodyDoorMode = bBodyDoors;
    bActive = true;
    return true;
}

void UFrontRoomsReceptionComponent::ResetReception()
{
    if (auto* Door = UnlockAudioDoor.Get()) Door->SetReceptionLockPose(0.f, bUnlocked ? 1.f : 0.f);
    UnlockCancelTail = -1.f;
    UnlockCancelPlug = 0.f;
    bTurningCylinder = false;
    if (KeyPickup.Clock.Active())
    {
        KeyPickup.Release();
        KeyPickup.Clock.Reset();
    }
    bDoorKeyAnnounced = false;
    bActive = bReadGateActive = bFaceOnly = bHasPlacardPose = bHeldKey = bKeyTaken = bUnlocked = false;
    bByTerminal = bFloorCheck = false;
    UFrontRoomsUnlockShot::Finish(GetWorld());
    bCloseUpOpen = bTurningKey = bCrackSent = bBackLatched = false;
    GameSeconds = TurnSeconds = 0.0f;
    Read = {};
    AppliedDrawn = 0.f;
    bLockedSheet = true;
    CloseUpPlanLanguage.Reset();
    CloseUpPlanTexture = nullptr;
    PlacardPrint.Reset();
    if (auto* Rule = KeyLine.Get())
    {
        GetOwner()->RemoveInstanceComponent(Rule);
        Rule->DestroyComponent();
    }
    KeyLine.Reset();
    UnlockAt = -1.0f;
    Prompt = WorldPrompt = FText::GetEmpty();
    WorldHoldProgress = 0.f;
    DoorKeyOpacity = 0.f;
    KeyHudFloor = 1;
    bShowStairKey = bAimingLockedReception = false;
    bFloorExitTurning = false;
    bHideWorldPrompt = true;
    SetControls(nullptr);
    if (Overlay) Overlay->RemoveFromParent();
    Overlay = nullptr;
    PlacardAimTarget.Reset();
    UpdateKeyVisual();
    KeyAimTarget.Reset();
    UnlockAudioDoor.Reset();
    NextUnlockCue = 0;
    KeyVisual.Reset();
}

void UFrontRoomsReceptionComponent::UnlockByTerminal()
{
    if (!bActive || !bByTerminal || bUnlocked || !CanMutate()) return;
    bUnlocked = true;
    UnlockAt = GameSeconds;
    OnUnlockCommitted.Broadcast();
}

void UFrontRoomsReceptionComponent::SetTargets(FTransform PlacardPose, UPrimitiveComponent* PlacardTarget,
    UPrimitiveComponent* KeyTarget, USceneComponent* KeyPresentation)
{
    Placard = PlacardAnchor = PlacardPose.GetRelativeTransform(GetOwner()->GetActorTransform());
    bHasPlacardPose = true;
    PlacardAimTarget = PlacardTarget;
    KeyAimTarget = KeyTarget;
    KeyVisual = KeyPresentation;
    UpdateKeyVisual();
}

void UFrontRoomsReceptionComponent::SetPlanArtwork(const FTransform& Anchor, UMaterialInterface* Print, bool bExitLocked)
{
    PlacardAnchor = Anchor.GetRelativeTransform(GetOwner()->GetActorTransform());
    PlacardPrint = Print;
    if (bLockedSheet != bExitLocked)
    {
        CloseUpPlanLanguage.Reset();
        CloseUpPlanTexture = nullptr;
    }
    bLockedSheet = bExitLocked;
    if (bCloseUpOpen) RefreshCloseUpPlanTexture();
}

UTexture2D* UFrontRoomsReceptionComponent::GetCloseUpPlanTexture() const
{
    return CloseUpPlanTexture ? CloseUpPlanTexture.Get() : GetPlanTexture();
}

void UFrontRoomsReceptionComponent::RefreshCloseUpPlanTexture()
{
    const FString Language = FrontRoomsPhoneText::Language();
    if (Language == CloseUpPlanLanguage) return;
    CloseUpPlanTexture = FrontRoomsStationPlanArt::Load(Language, bLockedSheet,
        FrontRoomsStationPlanArt::ELayer::Albedo);
    CloseUpPlanLanguage = Language;
}

void UFrontRoomsReceptionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetReception();
    Super::EndPlay(EndPlayReason);
}

bool UFrontRoomsReceptionComponent::CanMutate() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

bool UFrontRoomsReceptionComponent::IsReceptionDoor(FFrontRoomsDoorEdgeKey Key) const
{
    return bActive && Doors.Contains(Key);
}

bool UFrontRoomsReceptionComponent::IsDoorLocked(FFrontRoomsDoorEdgeKey Key) const
{
    return IsReceptionDoor(Key) && !bUnlocked;
}

float UFrontRoomsReceptionComponent::GetOnboardingSeconds() const
{
    return UnlockAt >= 0.0f ? GameSeconds - UnlockAt : 0.0f;
}

float UFrontRoomsReceptionComponent::GetLookScale() const
{
    if (bCloseUpOpen) return 0.0f;
    return bTurningKey ? FMath::Clamp((TurnSeconds - UnlockLookEnd) / UnlockLookBlend, 0.0f, 1.0f) : 1.0f;
}

bool UFrontRoomsReceptionComponent::CanOpenCloseUp() const
{
    return IsValid(GetPlanTexture()) && PlacardAimTarget.IsValid();
}

bool UFrontRoomsReceptionComponent::IsFacingPlacard(FVector Eye, FVector Forward) const
{
    if (!bHasPlacardPose) return false;
    const FTransform Anchor = PlacardAnchor * GetOwner()->GetActorTransform();
    const FVector To = Anchor.GetLocation() - Eye;
    if (To.SizeSquared() > FMath::Square(Reach)) return false;
    const FVector Front = Anchor.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    return FVector::DotProduct(-To, Front) >= FacingFront &&
        FVector::DotProduct(Forward.GetSafeNormal(), To.GetSafeNormal()) >= FMath::Cos(FMath::DegreesToRadians(FacingConeDegrees));
}

void UFrontRoomsReceptionComponent::UpdateKeyVisual()
{
    if (USceneComponent* Visual = KeyVisual.Get())
        Visual->SetVisibility(bActive && (!bKeyTaken || KeyPickup.Clock.ShowsMesh()), true);
    if (UPrimitiveComponent* Target = KeyAimTarget.Get())
        Target->SetCollisionEnabled(bActive && !bKeyTaken ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void UFrontRoomsReceptionComponent::AnnounceDoorKey()
{
    if (!bKeyTaken || bDoorKeyAnnounced) return;
    bDoorKeyAnnounced = true;
    OnDoorKeyTaken.Broadcast();
    FrontRoomsAudioBridge::EmitEvent(GetWorld(), TEXT("event:/Foley/Player/KeyPickup"));
}

void UFrontRoomsReceptionComponent::FinishDoorKeyPickup()
{
    if (!KeyPickup.Clock.Active()) return;
    AnnounceDoorKey();
    KeyPickup.Release();
    KeyPickup.Clock.Reset();
    UpdateKeyVisual();
}

void UFrontRoomsReceptionComponent::TickDoorKeyPickup(float WorldSeconds)
{
    if (!KeyPickup.Clock.Active()) return;
    if (KeyPickup.Clock.ShowsMesh() && !KeyPickup.HasView())
    {
        FinishDoorKeyPickup();
        return;
    }
    const auto Beats = KeyPickup.Clock.Advance(WorldSeconds);
    if (Beats.announce) AnnounceDoorKey();
    if (Beats.handoff)
    {
        UpdateKeyVisual();
        KeyPickup.Release();
    }
    else if (KeyPickup.Clock.ShowsMesh() && WorldSeconds > 0.f) KeyPickup.Place();
    if (Beats.end) FinishDoorKeyPickup();
}

void UFrontRoomsReceptionComponent::UpdateReadCue()
{
    const float Drawn = Read.Drawn();
    if (Drawn <= 0.f || FMath::Abs(Drawn - AppliedDrawn) < 1.e-4f) return;
    if (!KeyLine.IsValid())
    {
        auto* Target = PlacardAimTarget.Get();
        auto* Print = PlacardPrint.Get();
        if (!Target || !Print) return;
        KeyLine = FrontRoomsReadCue::CreateRule(*Target, Placard * GetOwner()->GetActorTransform(), *Print);
    }
    FrontRoomsReadCue::DrawRule(*KeyLine.Get(), bLockedSheet, Drawn);
    AppliedDrawn = Drawn;
}

void UFrontRoomsReceptionComponent::MarkRead()
{
    if (UFrontRoomsReceptionSession* Session = SessionOf(GetWorld())) Session->bReadThisLaunch = true;
    UE_LOG(LogTemp, Verbose, TEXT("Reception read plan counted by %s"), Read.IsFired() ? TEXT("close-up") : TEXT("look"));
}

void UFrontRoomsReceptionComponent::SetWorldPrompt(APlayerController* Player, FText InPrompt, bool bInTurning, bool bInHidden, float InHoldProgress)
{
    EnsureOverlay(Player);
    WorldPrompt = MoveTemp(InPrompt);
    WorldHoldProgress = FMath::Clamp(InHoldProgress, 0.0f, 1.0f);
    bFloorExitTurning = bInTurning;
    bHideWorldPrompt = bInHidden;
}

void UFrontRoomsReceptionComponent::EnsureOverlay(APlayerController* Player)
{
    if (Player && Player->IsLocalController() && Player->GetLocalPlayer() && !Overlay)
    {
        Overlay = CreateWidget<UFrontRoomsReceptionWidget>(Player, UFrontRoomsReceptionWidget::StaticClass());
        if (Overlay)
        {
            Overlay->BindReception(this);
            Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
            Overlay->AddToPlayerScreen(20);
        }
    }
}

void UFrontRoomsReceptionComponent::UpdatePrompt(FVector Eye, const FHitResult& Hit)
{
    Prompt = FText::GetEmpty();
    bAimingLockedReception = false;
    if (bCloseUpOpen || bTurningKey || !IsWithinReach(Eye, Hit)) return;
    const UPrimitiveComponent* Target = Hit.GetComponent();
    if (Target && Target == KeyAimTarget.Get() && !bKeyTaken)
    {
        Prompt = bReadGateActive && !HasRead()
            ? LOCTEXT("ReadFirst", "READ THE EVACUATION PLAN") : LOCTEXT("TakeDoorKey", "E  ·  TAKE KEY");
    }
    else if (Target && Target == PlacardAimTarget.Get() && CanOpenCloseUp() && !HasInspectionThreat(*this))
    {
        Prompt = LOCTEXT("ReadPlan", "E  ·  READ PLAN");
    }
    else if (auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()); Door && IsDoorLocked(Door->GetEdgeKey()))
    {
        bAimingLockedReception = true;
        Prompt = bHeldKey ? LOCTEXT("Unlock", "E  ·  UNLOCK") : LOCTEXT("Locked", "LOCKED");
    }
}

bool UFrontRoomsReceptionComponent::HandleUse(APlayerController* Player, FVector Eye, FVector Forward, const FHitResult& Hit)
{
    if (!bActive || !CanMutate()) return false;
    if (bCloseUpOpen)
    {
        CloseUpFinished();
        return true;
    }
    if (bTurningKey) return HandleBack();
    if (!IsWithinReach(Eye, Hit)) return false;

    const UPrimitiveComponent* Target = Hit.GetComponent();
    if (Target && Target == PlacardAimTarget.Get() && CanOpenCloseUp() && !HasInspectionThreat(*this))
    {
        bCloseUpOpen = true;
        RefreshCloseUpPlanTexture();
        Read.Opened();
        FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Inspect);
        UpdateReadCue();
        SetControls(Player);
    }
    else if (Target && Target == KeyAimTarget.Get() && !bKeyTaken)
    {
        if (!bReadGateActive || HasRead())
        {
            bHeldKey = bKeyTaken = true;
            if (auto* Exit = GetOwner()->FindComponentByClass<UFrontRoomsExitInteractionComponent>())
                Exit->FinishStairKeyPickup();
            UFrontRoomsUnlockShot::Remember(GetWorld(), UFrontRoomsUnlockShot::ELock::Door, KeyVisual.Get());
            const bool bPresent = KeyPickup.Begin(KeyVisual.Get(), KeyAimTarget.Get(), Player, EFrontRoomsKeyPickupKind::Reception);
            UpdateKeyVisual();
            if (!bPresent) AnnounceDoorKey();
        }
    }
    else if (auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()); Door && IsDoorLocked(Door->GetEdgeKey()))
    {
        if (bHeldKey)
        {
            FinishDoorKeyPickup();
            if (auto* Exit = GetOwner()->FindComponentByClass<UFrontRoomsExitInteractionComponent>())
                Exit->FinishStairKeyPickup();
            TurningDoor = Door->GetEdgeKey();
            TurningFeet = Player && Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : Eye;
            if (auto* Previous = UnlockAudioDoor.Get()) Previous->SetReceptionLockPose(0.f, 0.f);
            UnlockCancelTail = -1.f;
            UnlockAudioDoor = Door;
            const FTransform DoorFrame = Door->GetActorTransform();
            const double Face = DoorFrame.InverseTransformPosition(TurningFeet).Y >= 0. ? 1. : -1.;
            FTransform Keyhole;
            bTurningCylinder = Door->GetReceptionKeyhole(Keyhole) &&
                FVector::DotProduct(Keyhole.GetRotation().GetForwardVector(), TurningFeet - Keyhole.GetLocation()) > 0.;
            KeywayInDoor = bTurningCylinder ? DoorFrame.InverseTransformPosition(Keyhole.GetLocation()) : FVector(92., Face * 3.15, 100.);
            NextUnlockCue = 0;
            TurnSeconds = 0.0f;
            bCrackSent = false;
            bTurningKey = true;
            UFrontRoomsUnlockShot::Begin(Player, *Door, UFrontRoomsUnlockShot::ELock::Door, DoorFrame.TransformPosition(KeywayInDoor));
            SetControls(Player);
        }
    }
    else
    {
        return false;
    }

    UpdatePrompt(Eye, Hit);
    return true;
}

bool UFrontRoomsReceptionComponent::HandleBack()
{
    if (!bActive || !CanMutate()) return false;
    if (bCloseUpOpen)
    {
        bBackLatched = true;
        CloseUpFinished();
        return true;
    }
    if (!bTurningKey) return false;
    if (!bUnlocked && TurnSeconds >= UnlockCancelAfter)
    {
        if (UnlockAudio::WithdrawOnCancel(TurnSeconds, bUnlocked))
        {
            if (const auto* Door = UnlockAudioDoor.Get())
                FrontRoomsAudioBridge::EmitAt(GetWorld(), UTF8_TO_TCHAR(UnlockAudio::Withdraw.event),
                    Door->GetActorTransform().TransformPosition(KeywayInDoor));
        }
        UnlockCancelPlug = bTurningCylinder ? ReceptionHardware::PlugDegrees(TurnSeconds) : 0.f;
        UnlockCancelTail = 0.f;
        bTurningKey = false;
        UFrontRoomsUnlockShot::Finish(GetWorld());
        SetControls(ControlOwner.Get());
    }
    return true;
}

bool UFrontRoomsReceptionComponent::HandleEscape()
{
    if (!bActive || !CanMutate() || !bCloseUpOpen) return false;
    CloseUpFinished();
    return true;
}

void UFrontRoomsReceptionComponent::CloseUpFinished()
{
    bCloseUpOpen = false;
    if (Read.Closed()) OnPlanDocumentClosed.Broadcast(bLockedSheet);
    SetControls(ControlOwner.Get());
}

void UFrontRoomsReceptionComponent::TickPlayer(APlayerController* Player, FVector Eye, FVector Forward,
    const FHitResult& Hit, float GameDelta, float RealDelta)
{
    if (!bActive || !CanMutate()) return;
    if (bCloseUpOpen && !CanOpenCloseUp()) CloseUpFinished();
    if (bCloseUpOpen) RefreshCloseUpPlanTexture();
    if (!bCloseUpOpen) GameSeconds += FMath::Max(0.0f, GameDelta);

    static const auto* CameraMotion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const bool bPending = bReadGateActive && !HasRead();
    const bool bInspectable = CanOpenCloseUp();
    const bool bFacing = bPending && (bFaceOnly || !bInspectable) && !bCloseUpOpen && !bTurningKey &&
        IsFacingPlacard(Eye, Forward);
    const auto Result = Read.Tick(bPending, bFaceOnly, bCloseUpOpen, bFacing, bInspectable,
        CameraMotion && CameraMotion->GetFloat() <= 0.f, GameDelta, RealDelta);
    if (Result.readNow) MarkRead();
    if (Result.storeMapNow) OnPlanStored.Broadcast();
    UpdateReadCue();

    if (!bCloseUpOpen && !GetWorld()->IsPaused()) TickDoorKeyPickup(GameDelta);
    if (bTurningKey && !bUnlocked && UFrontRoomsUnlockShot::IsThreatened(GetOwner()))
    {
        // FrontRoomsDoorShot.Tick: a threat gives the player back at once, without the wait of a cancel by hand.
        TurnSeconds = FMath::Max(TurnSeconds, UnlockCancelAfter);
        HandleBack();
    }
    if (bTurningKey) TickUnlock(FMath::Max(0.0f, GameDelta));
    else if (UnlockCancelTail >= 0.f)
    {
        UnlockCancelTail += FMath::Max(0.f, GameDelta);
        const float Progress = ReceptionHardware::Smooth(UnlockCancelTail / ReceptionHardware::CancelTail);
        if (auto* Door = UnlockAudioDoor.Get()) Door->SetReceptionLockPose(UnlockCancelPlug * (1.f - Progress), 0.f);
        if (Progress >= 1.f)
        {
            UnlockCancelTail = -1.f;
            UnlockAudioDoor.Reset();
        }
    }
    SetControls(Player);
    UpdatePrompt(Eye, Hit);
}

void UFrontRoomsReceptionComponent::EmitUnlockAudio()
{
    const auto* Door = UnlockAudioDoor.Get();
    if (!Door) return;
    const FVector Keyway = Door->GetActorTransform().TransformPosition(KeywayInDoor);
    UnlockAudio::Advance(UnlockAudio::Track::Reception, NextUnlockCue, TurnSeconds, bUnlocked, true, [&](UnlockAudio::Cue Cue)
    {
        FrontRoomsAudioBridge::EmitAt(GetWorld(), UTF8_TO_TCHAR(Cue.event), Keyway);
    });
}

void UFrontRoomsReceptionComponent::TickUnlock(float DeltaSeconds)
{
    TurnSeconds += DeltaSeconds;
    EmitUnlockAudio();
    if (!bUnlocked && TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockCommit)
    {
        bUnlocked = true;
        bHeldKey = false;
        UnlockAt = GameSeconds - FMath::Max(0.0f, TurnSeconds - UnlockCommit);
        OnUnlockCommitted.Broadcast();
        EmitUnlockAudio();
    }
    if (auto* Door = UnlockAudioDoor.Get())
        Door->SetReceptionLockPose(bTurningCylinder ? ReceptionHardware::PlugDegrees(TurnSeconds) : 0.f,
            bUnlocked ? ReceptionHardware::BoltDraw(TurnSeconds) : 0.f);
    UFrontRoomsUnlockShot::Advance(GetWorld(), TurnSeconds);
    if (bTurningKey && !bCrackSent && TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockAjarStart)
    {
        bCrackSent = true;
        OnCrackDoor.Broadcast(TurningDoor, TurningFeet, bBodyDoorMode);
        if (const auto* Door = UnlockAudioDoor.Get()) UFrontRoomsDoorHandles::Crack(*Door);
    }
    if (TurnSeconds + UE_KINDA_SMALL_NUMBER >= UnlockDuration)
    {
        bTurningKey = false;
        UFrontRoomsUnlockShot::Finish(GetWorld());
        UnlockAudioDoor.Reset();
    }
}

void UFrontRoomsReceptionComponent::SetControls(APlayerController* Player)
{
    if (ControlOwner.Get() != Player)
    {
        if (APlayerController* Previous = ControlOwner.Get())
        {
            if (bMoveInputHeld) Previous->SetIgnoreMoveInput(false);
            if (bLookInputHeld) Previous->SetIgnoreLookInput(false);
        }
        ControlOwner = Player;
        bMoveInputHeld = bLookInputHeld = false;
    }
    if (!Player) return;

    const bool bHoldMove = bCloseUpOpen || (bTurningKey && TurnSeconds < UnlockMoveEnd);
    const bool bHoldLook = GetLookScale() == 0.0f;
    if (bHoldMove != bMoveInputHeld)
    {
        bMoveInputHeld = bHoldMove;
        Player->SetIgnoreMoveInput(bHoldMove);
        if (bHoldMove)
        {
            if (ACharacter* Character = Cast<ACharacter>(Player->GetPawn()))
            {
                Character->ConsumeMovementInputVector();
                Character->GetCharacterMovement()->StopMovementImmediately();
            }
        }
    }
    if (bHoldLook != bLookInputHeld)
    {
        bLookInputHeld = bHoldLook;
        Player->SetIgnoreLookInput(bHoldLook);
    }
}

void UFrontRoomsReceptionWidget::BindReception(UFrontRoomsReceptionComponent* InReception)
{
    Reception = InReception;
    LoadKeyHudArt();
    ForceVolatile(true);
}

int32 UFrontRoomsReceptionWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& OutElements, int32 LayerId,
    const FWidgetStyle& Style, bool bParentEnabled) const
{
    const UFrontRoomsReceptionComponent* Gate = Reception.Get();
    if (!Gate || !Gate->IsOverlayVisible()) return LayerId;
    const auto* Campaign = Cast<AFrontRoomsCampaignController>(GetOwningPlayer());
    const bool bTouchPrompt = Campaign && Campaign->UsesTouchActionPrompt();

    const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const FVector2D Size = Geometry.GetLocalSize();
    FSlateFontInfo Font = FCoreStyle::Get().GetFontStyle(TEXT("NormalFont"));
    Font.Size = 16;
    const FLinearColor TextColor(0.94f, 0.91f, 0.84f, 1.0f);
    const FLinearColor Backdrop(0.027f, 0.025f, 0.021f, 1.0f);

    const auto DrawText = [&](const FText& Text, float Y, bool bBackplate)
    {
        const FVector2D TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
        const FVector2D TextPosition((Size.X - TextSize.X) * 0.5, Y);
        if (bBackplate)
        {
            const FVector2D Pad(14.0, 8.0);
            FSlateDrawElement::MakeBox(OutElements, LayerId + 1,
                Geometry.ToPaintGeometry(TextSize + Pad * 2.0, FSlateLayoutTransform(TextPosition - Pad)),
                White, ESlateDrawEffect::None, Backdrop.CopyWithNewOpacity(0.90f));
        }
        FSlateDrawElement::MakeText(OutElements, LayerId + 2, Geometry.ToOffsetPaintGeometry(TextPosition),
            Text, Font, ESlateDrawEffect::None, TextColor);
    };

    if (Gate->IsCloseUpOpen())
    {
        if (UTexture2D* Texture = Gate->GetCloseUpPlanTexture())
        {
            FSlateDrawElement::MakeBox(OutElements, LayerId,
                Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None, Backdrop.CopyWithNewOpacity(0.96f));
            FSlateBrush Print;
            Print.SetResourceObject(Texture);
            Print.DrawAs = ESlateBrushDrawType::Image;
            const FVector2D Paper(ReadCue::SheetWidth, ReadCue::SheetHeight);
            const double Fit = FMath::Min(Size.X * 0.91 / Paper.X, Size.Y * 0.83 / Paper.Y);
            const FVector2D Sheet = Paper * Fit;
            const FVector2D At((Size.X - Sheet.X) * 0.5, (Size.Y - Sheet.Y) * 0.44);
            Print.SetUVRegion(FBox2d(FVector2d(0., ReadCue::KeyLine::V(0.)), FVector2d(1., ReadCue::KeyLine::V(Paper.Y))));
            FSlateDrawElement::MakeBox(OutElements, LayerId + 1,
                Geometry.ToPaintGeometry(Sheet, FSlateLayoutTransform(At)),
                &Print, ESlateDrawEffect::None, FLinearColor::White);
            if (const float Drawn = Gate->GetReadCueDrawn(); Drawn > 0.f)
            {
                const auto Line = ReadCue::LineForSheet(Gate->IsLockedSheet());
                const double End = FMath::Lerp(Line.left, Line.right, Drawn);
                const FVector2D Offset(Line.left, ReadCue::LineCenter - ReadCue::LineHalfHeight);
                const FVector2D Rule(End - Line.left, 2. * ReadCue::LineHalfHeight);
                FSlateBrush Ink = Print;
                Ink.SetUVRegion(FBox2d(FVector2d(Line.U(Line.left), Line.V(ReadCue::StripTop)),
                    FVector2d(Line.U(End), Line.V(ReadCue::StripBottom))));
                FSlateDrawElement::MakeBox(OutElements, LayerId + 2,
                    Geometry.ToPaintGeometry(Rule * Fit, FSlateLayoutTransform(At + Offset * Fit)),
                    &Ink, ESlateDrawEffect::None, FLinearColor::White);
            }
            if (!FrontRoomsTouchDisplay::WantsTouchControls())
            {
                const FString Language = FrontRoomsPhoneText::Language();
                const FString Key = CloseUpBackKey(GetOwningPlayer());
                const FString Back = FrontRoomsPhoneText::Translate(TEXTVIEW("BACK"), Language);
                Font = FrontRoomsLocalizedControlFontWithMiddleDot(Language, 20.f);
                Font.Size *= .75f;
                DrawText(FText::FromString(Key.IsEmpty() ? Back : Key + TEXT("  ·  ") + Back), Size.Y * 0.925, false);
            }
        }
    }
    else if (!Gate->IsShowingKeyTurn())
    {
        const FVector2D Dot(3.0, 3.0);
        FSlateDrawElement::MakeBox(OutElements, LayerId + 1,
            Geometry.ToPaintGeometry(Dot, FSlateLayoutTransform((Size - Dot) * 0.5)),
            White, ESlateDrawEffect::None, TextColor.CopyWithNewOpacity(0.72f));
        const FText Prompt = Gate->GetPrompt();
        if (!Prompt.IsEmpty())
        {
            const auto Hint = Gate->GetReceptionLockHint();
            // On a touch screen the button has the verb. Only what the phone is needed for stands here, in words alone.
            const bool bWithPhone = bTouchPrompt && Prompt.ToString().StartsWith(TEXT("PHONE  ·  "));
            if (!bTouchPrompt || bWithPhone)
            {
                const auto* Player = GetOwningPlayer();
                const auto Device = FrontRoomsTitleControlsLegend::GetDevice(Player);
                const FString Language = FrontRoomsPhoneText::Language();
                const FString Line = FrontRoomsWorldPrompt::Display(Prompt.ToString(),
                    FrontRoomsTitleControlsLegend::GetUseKey(Device, Player), FrontRoomsTitleControlsLegend::GetBackKey(Device, Player),
                    Device != FrontRoomsTitleControlsLegend::EInputDevice::KeyboardMouse, Language,
                    bWithPhone ? FString() : FrontRoomsTitleControlsLegend::GetPhoneKey(Device));
                const FSlateFontInfo DefaultFont = Font;
                if (Language != TEXT("en"))
                {
                    Font = FrontRoomsLocalizedControlFont(Language, 20.f);
                    Font.Size *= .75f;
                }
                DrawText(FText::FromString(Line), Size.Y * 0.60, Hint.IsEmpty());
                Font = DefaultFont;
            }
            if (!Hint.IsEmpty())
            {
                const FSlateFontInfo DefaultFont = Font;
                if (const FString Language = FrontRoomsPhoneText::Language(); Language != TEXT("en"))
                {
                    Font = FrontRoomsLocalizedControlFont(Language, 20.f);
                    Font.Size *= .75f;
                }
                DrawText(Hint, Size.Y * 0.60 + 22.0, false);
                Font = DefaultFont;
            }
        }
        if (const double Progress = Gate->GetWorldHoldProgress(); !bTouchPrompt && Progress > 0.0)
        {
            const FVector2D Track(140.0, 2.0);
            const FVector2D At((Size.X - Track.X) * 0.5, Size.Y * 0.60 + 29.0);
            FSlateDrawElement::MakeBox(OutElements, LayerId + 1,
                Geometry.ToPaintGeometry(Track, FSlateLayoutTransform(At)), White, ESlateDrawEffect::None, Backdrop);
            FSlateDrawElement::MakeBox(OutElements, LayerId + 2,
                Geometry.ToPaintGeometry(FVector2D(Track.X * Progress, Track.Y), FSlateLayoutTransform(At)),
                White, ESlateDrawEffect::None, TextColor);
        }
    }

    return Gate->IsCloseUpOpen() ? LayerId + 2 : PaintKeyPanels(Geometry, OutElements, LayerId + 2);
}

#undef LOCTEXT_NAMESPACE
