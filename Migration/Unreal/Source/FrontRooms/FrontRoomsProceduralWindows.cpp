#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsCameraJolts.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsProceduralStreaming.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsDoorUse.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"

namespace
{
    using namespace frontrooms::migration;
    constexpr double TileCm = MapConstants::CellSizeMeters * 100.0;

    EFrontRoomsWindowTarget ReachableWindow(const AFrontRoomsStreamedWindow* Window, const FHitResult& Hit, FVector Eye)
    {
        if (!Window || !Hit.bBlockingHit ||
            FVector::DistSquared(Eye, Hit.ImpactPoint) > FMath::Square(AFrontRoomsStreamedWindow::Reach))
            return EFrontRoomsWindowTarget::None;
        return Window->AimTarget(Hit.GetComponent());
    }
}

AFrontRoomsStreamedWindow* AFrontRoomsProceduralWorld::FindLoadedWindow(FFrontRoomsDoorEdgeKey Key) const
{
    const auto* Window = LoadedWindows.Find(Key);
    return Window ? Window->Get() : nullptr;
}

bool AFrontRoomsProceduralWorld::IsWindowOpen(FFrontRoomsDoorEdgeKey Key) const
{
    if (const auto* Window = FindLoadedWindow(Key)) return Window->IsOpen();
    const auto* Rest = WindowRest.Find(Key);
    return Rest && Rest->IsOpen();
}

TOptional<FFrontRoomsWindowVault> AFrontRoomsProceduralWorld::FindWindowVault(FVector Feet, FVector Input) const
{
    if (Input.SizeSquared2D() < .1) return {};
    const FVector Local = GetActorTransform().InverseTransformPosition(Feet);
    const FIntPoint Cell(FMath::FloorToInt32(Local.Y / TileCm), FMath::FloorToInt32(Local.X / TileCm));
    const FFrontRoomsDoorEdgeKey Edges[] = {{Cell, false}, {Cell - FIntPoint(1, 0), false},
        {Cell, true}, {Cell - FIntPoint(0, 1), true}};
    for (const FFrontRoomsDoorEdgeKey Edge : Edges)
        if (const auto* Window = FindLoadedWindow(Edge))
            if (auto Vault = Window->TryStartVault(Feet, Input)) return Vault;
    return {};
}

void AFrontRoomsProceduralWorld::RefreshWindows(MapGenerator* Generator)
{
    FR_STREAM_TIMER(RefreshWindows);
    TSet<FFrontRoomsDoorEdgeKey> Desired;
    for (const auto& Chunk : Chunks)
        for (const FFrontRoomsDoorEdgeKey& Edge : Chunk.Value.WindowEdges) Desired.Add(Edge);

    static uint64 DebrisReleaseOrder = 0;
    bool bReleasedDebris = false;
    for (auto It = LoadedWindows.CreateIterator(); It; ++It)
    {
        if (IsValid(It.Value()) && Desired.Contains(It.Key())) continue;
        if (auto* Window = It.Value().Get(); IsValid(Window))
        {
            if (Window->HasRestChange())
            {
                auto State = Window->CaptureStreamedRest();
                if (!State.settledShards.empty())
                {
                    State.debrisReleaseOrder = ++DebrisReleaseOrder;
                    bReleasedDebris = true;
                }
                WindowRest.Add(It.Key(), MoveTemp(State));
            }
            StreamQueue().Discard(It.Key(), *Window);
        }
        It.RemoveCurrent();
    }
    if (bReleasedDebris)
    {
        // Unity drops the oldest released floor glass above its session cap.
        // Its window still remains broken and rebuilds with the frame teeth.
        constexpr int32 MaxDebrisRecords = 512;
        int32 Total = 0;
        TArray<TPair<FFrontRoomsDoorEdgeKey, uint64>> Released;
        for (const auto& Entry : WindowRest)
        {
            if (Entry.Value.settledShards.empty()) continue;
            ++Total;
            if (!Desired.Contains(Entry.Key)) Released.Emplace(Entry.Key, Entry.Value.debrisReleaseOrder);
        }
        if (Total > MaxDebrisRecords)
        {
            Released.Sort([](const auto& A, const auto& B) { return A.Value < B.Value; });
            const int32 Evict = FMath::Min(Total - MaxDebrisRecords, Released.Num());
            for (int32 I = 0; I < Evict; ++I)
            {
                auto& State = WindowRest.FindChecked(Released[I].Key);
                State.settledShards = std::vector<WindowShardRest>{};
            }
        }
    }
    if (!Generator || Desired.IsEmpty()) return;

    for (const FFrontRoomsDoorEdgeKey& Key : Desired)
    {
        if (LoadedWindows.Contains(Key)) continue;
        auto* Window = StreamQueue().TakeWindow(Key);
        if (!Window) Window = SpawnWindow(Key, *Generator);
        if (Window) LoadedWindows.Add(Key, Window);
    }
}

AFrontRoomsStreamedWindow* AFrontRoomsProceduralWorld::SpawnWindow(const FFrontRoomsDoorEdgeKey& Key, MapGenerator& Generator)
{
    FR_STREAM_TIMER(SpawnWindow);
    StreamQueue().MakeRoomFor(Key);
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const GridCoord A{Key.Cell.X, Key.Cell.Y};
    const GridCoord B{A.x + (Key.bNorth ? 0 : 1), A.y + (Key.bNorth ? 1 : 0)};
    const double East = (A.x + (Key.bNorth ? .5 : 1.0)) * TileCm;
    const double North = (A.y + (Key.bNorth ? 1.0 : .5)) * TileCm;
    const FTransform Pose(FRotator(0, Key.bNorth ? 0.0 : 90.0, 0), FVector(North, East, 0));
    auto* Window = GetWorld()->SpawnActor<AFrontRoomsStreamedWindow>(AFrontRoomsStreamedWindow::StaticClass(),
        Pose * GetActorTransform(), Params);
    if (!Window) return nullptr;
    const bool bRoomIsB = Generator.HeightOf(A) == ZoneHeight::Tall;
    const bool bOffice = Generator.ZoneOf(bRoomIsB ? B : A).theme == ZoneTheme::Office;
    const auto* Saved = WindowRest.Find(Key);
    const bool bFoiled = IsFoiledWindow(Key);
    Window->InitializeWindow(Key, Saved ? *Saved : AFrontRoomsStreamedWindow::InitialRest(LoadedSeed, Key),
        bRoomIsB, bOffice, bSashPry, bFoiled);
    if (Opening && Opening->IsSealedPane(Key)) Window->Seal();
    if (bLoadedRunRooms && bFoiled) Window->Tags.AddUnique(TEXT("FrontRooms.FoiledWindow"));
    if (FrontRoomsShellMeshAsset::IsDetailed())
        FrontRoomsDoorUse::DressWindow(*Window, FrontRoomsVariation::Unit(LoadedSeed, Key.Cell, FrontRoomsVariation::EKind::DoorFrame, 2 + int32(Key.bNorth)));
    Window->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
    return Window;
}

bool AFrontRoomsProceduralPreviewCharacter::BeginWindowUse(AFrontRoomsStreamedWindow& Window, const FHitResult& Hit,
    FVector Eye, FVector Forward)
{
    const EFrontRoomsWindowTarget Target = ReachableWindow(&Window, Hit, Eye);
    if (Target == EFrontRoomsWindowTarget::None) return false;
    if (AimingWindow.Get() != &Window || HeldWindowTarget != Target)
    {
        ClearWindowUse();
        if (!Window.BeginInteraction(Target, Hit.ImpactPoint, Eye, Forward)) return false;
        if (Target == EFrontRoomsWindowTarget::Pane)
            FrontRoomsMobileHaptics::ResetWindowProgress(GetWorld(), true);
        AimingWindow = &Window;
        HeldWindowTarget = Target;
    }
    if (Target==EFrontRoomsWindowTarget::Pane && !WindowGlassShot.IsActive()) BeginPaneGlassShot(Window,Eye);
    bUseWindowHeld = true;
    bUseWindowPressed = true;
    return true;
}

void AFrontRoomsProceduralPreviewCharacter::ReleasePreviewUse()
{
    bUseWindowHeld = false;
    if (!bTapWindows) ClearWindowUse();
}

void AFrontRoomsProceduralPreviewCharacter::ClearWindowUse()
{
    UFrontRoomsEnvironmentAudioSubsystem::StopWindowHold(*this);
    WindowGlassShot.Release();
    WindowInput.Release();
    bUseWindowHeld = false;
    bUseWindowPressed = false;
    if (auto* Window = AimingWindow.Get()) Window->ReleaseInteraction();
    AimingWindow.Reset();
    HeldWindowTarget = EFrontRoomsWindowTarget::None;
    VisibleWindowProgress = 0.0f;
}

FText AFrontRoomsProceduralPreviewCharacter::UpdateWindowUse(AFrontRoomsStreamedWindow* Aimed,
    const FHitResult& Hit, FVector Eye, float Seconds)
{
    const EFrontRoomsWindowTarget Target = ReachableWindow(Aimed, Hit, Eye);
    if (Aimed != AimingWindow.Get() || Target != HeldWindowTarget)
    {
        ClearWindowUse();
    }
    if (Target == EFrontRoomsWindowTarget::None) return FText::GetEmpty();
    const double Now = GetWorld()->GetTimeSeconds();
    const float Effort = WindowInput.Step(Target, bTapWindows, bUseWindowPressed, bUseWindowHeld, Seconds, Now);
    bUseWindowPressed = false;
    if (Effort > 0.f && Aimed == AimingWindow.Get())
    {
        const float Held = Aimed->PaneHoldSeconds();
        const auto Work = Aimed->AdvanceInteraction(Target, Effort);
        VisibleWindowProgress = Work.progress;
        const bool bGlass = Target == EFrontRoomsWindowTarget::Pane;
        if (bGlass)
        {
            WindowGlassShot.Hold(Work.progress);
            if (Aimed->IsOpen()) WindowGlassShot.Shatter();
            // Two cracks and the break. A threat that cuts the close-up short takes half of it.
            constexpr float Strike[] = {.35f, .70f, 1.f}, Degrees[] = {.5f, .7f, 1.5f}, Fade[] = {.15f, .18f, .30f};
            constexpr float ShortDegrees[] = {.2f, .3f, .75f}, ShortFade[] = {.12f, .12f, .25f};
            const auto* Relay = RuntimeForPlayer() ? RuntimeForPlayer()->GetRelay() : nullptr;
            const bool bShort = Relay && Relay->IsReleased() &&
                (Relay->ReadRigFrame().bLockedOn || Relay->ReadRigFrame().Spotting >= .5f);
            for (int32 Index = 0; Index < 3; ++Index)
                if (Held + .0001f < Strike[Index] && Work.progress + .0001f >= Strike[Index])
                    UFrontRoomsCameraJolts::Shake(GetWorld(), GetActorLocation(), UFrontRoomsCameraJolts::DoorRangeCm,
                        bShort ? ShortDegrees[Index] : Degrees[Index], bShort ? ShortFade[Index] : Fade[Index]);
        }
        const FVector At = !bGlass && Hit.GetComponent() ? Hit.GetComponent()->Bounds.Origin : Aimed->OpeningCenterWorld();
        UFrontRoomsEnvironmentAudioSubsystem::UpdateWindowHold(*this, *Aimed, bGlass, At, Work.progress);
        if (!bGlass) FrontRoomsMobileHaptics::UpdateWindowProgress(GetWorld(), false, Work.progress);
        if (Work.eventCount > 0)
            if (auto* Runtime = RuntimeForPlayer()) Runtime->ReportWindowEvents(*Aimed, Work);
        if (bGlass)
            FrontRoomsMobileHaptics::UpdateWindowProgress(GetWorld(), true, Work.progress);
        else if (Aimed->IsOpen())
            FrontRoomsMobileHaptics::ResetWindowProgress(GetWorld(), false);
        if (Aimed->IsOpen())
        {
            ClearWindowUse();
            return FText::GetEmpty();
        }
    }
    else
    {
        UFrontRoomsEnvironmentAudioSubsystem::StopWindowHold(*this);
        if (bTapWindows && Target==EFrontRoomsWindowTarget::Pane && GetPlayerMoveIntent().SizeSquared()>.01)
            WindowGlassShot.Release();
    }
    if (Target == EFrontRoomsWindowTarget::Pane)
        return FText::FromString(bTapWindows ? TEXT("TAP E  ·  BREAK GLASS") : TEXT("HOLD E  ·  BREAK GLASS"));
    if (Target == EFrontRoomsWindowTarget::FoiledLatch)
        return FText::FromString(bTapWindows ? TEXT("TAP E  ·  PRY SASH  ·  ALARMED") : TEXT("HOLD E  ·  PRY SASH  ·  ALARMED"));
    return FText::FromString(bTapWindows ? TEXT("TAP E  ·  PRY SASH") : TEXT("HOLD E  ·  PRY SASH"));
}

void AFrontRoomsProceduralPreviewCharacter::BeginPaneGlassShot(AFrontRoomsStreamedWindow& Window,FVector Eye)
{
    const FVector At=Window.GlassImpactWorld();
    const FVector Normal=Window.GetActorForwardVector();
    const FVector Inward=Normal*FMath::Sign(FVector::DotProduct(Normal,At-GetActorLocation()));
    const auto* Setting=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    WindowGlassShot.Begin(GetActorLocation(),Eye,FrontRoomsCamera->GetComponentRotation(),At,Inward,
        Window.PaneHoldSeconds(),Setting ? Setting->GetFloat() : 1.f,!PullDoor.IsValid());
    GetCharacterMovement()->StopMovementImmediately();
}

void AFrontRoomsProceduralPreviewCharacter::TickWindowGlassShot(AFrontRoomsProceduralWorld& Runtime,float Seconds)
{
    if (!WindowGlassShot.IsPresenting()) return;
    auto* Movement=GetCharacterMovement();
    auto* Player=Cast<APlayerController>(GetController());
    if (!Player || !Movement || !Movement->UpdatedComponent) { WindowGlassShot.Reset(); return; }

    const auto* Relay=Runtime.GetRelay();
    bool bThreat=false,bDirectSight=false;
    if (Relay && Relay->IsReleased())
    {
        const auto& Frame=Relay->ReadRigFrame();
        // The camera uses V4b Threat.Any. The swept step still cancels on actual sight or Chase, as in UpdateMapPlay.
        bThreat=Frame.bLockedOn || Frame.Spotting>=.5f;
        bDirectSight=Relay->ReadSight().bRelaySeesPlayer || Frame.State==EFrontRoomsRelayRigState::Chase;
    }
    const FRotator Old=Player->GetControlRotation();
    FRotator Facing=Old;
    WindowGlassShot.Tick(FMath::Clamp(Seconds,0.f,.10f),bThreat,bDirectSight,GetPlayerMoveIntent().SizeSquared()>.01,
        GetActorLocation(),FrontRoomsCamera->GetComponentLocation(),Facing,*Movement);
    if (!Old.Equals(Facing,.0001)) Player->SetControlRotation(Facing);
}

void AFrontRoomsProceduralPreviewCharacter::TickWindowVault(float Seconds)
{
    if (!ActiveVault) return;
    VaultElapsed += Seconds;
    const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    SetActorLocation(ActiveVault->FeetAt(VaultElapsed) + FVector::UpVector * HalfHeight,
        false, nullptr, ETeleportType::TeleportPhysics);
    FrontRoomsCamera->SetRelativeLocation(CameraBeforeVault - FVector::UpVector * ActiveVault->EyeDropCm(VaultElapsed));
    if (VaultElapsed < AFrontRoomsStreamedWindow::VaultSeconds) return;
    ActiveVault.Reset();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}
