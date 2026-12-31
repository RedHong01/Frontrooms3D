#include "FrontRoomsCampaign.h"

#include "AssetCompilingManager.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisitorFace.h"
#include "FrontRoomsStreamTimers.h"
#include "PipelineStateCache.h"
#include "RenderCommandFence.h"
#include "ShaderPipelineCache.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    using frontrooms::migration::TitleWarmDependencies;
    using frontrooms::migration::TitleWarmOptions;
    using frontrooms::migration::TitleWarmPhase;
    using frontrooms::migration::TitleWarmup;
    constexpr double CentimetersPerMetre = 100.0;
    constexpr double TitleEast = 256.5 * CentimetersPerMetre;
    constexpr double Eye = 162.0;
    constexpr float TitleProxyWaitSeconds = 90.f;
    constexpr int32 DoorWarmViews = 2;
    constexpr int32 NativeWarmViews = 4;
}

struct FFrontRoomsTitleNativeWarm
{
    FRenderCommandFence Fence;
    TStrongObjectPtr<UMaterialInterface> DockedPanel;
    TStrongObjectPtr<UMaterialInterface> RegisteredLayer;
    FString PhoneLanguage;
    double LastTick = FPlatformTime::Seconds();
    int32 PhoneStep = 0;
    bool bCapturePending = false;
    bool bPhoneDone = false;

    void AdvancePhone()
    {
        if (bPhoneDone) return;
        // One native first-use cache per frame, with normal call-site fallback for missing assets.
        switch (PhoneStep++)
        {
        case 0:
            PhoneLanguage = FrontRoomsPhoneText::Language();
            FrontRoomsPhoneText::Translate(TEXT("MAP"), PhoneLanguage);
            break;
        case 1:
            FrontRoomsPhoneVisitor::Read();
            break;
        case 2:
            if (FrontRoomsPhoneCjk::Supports(PhoneLanguage)) FrontRoomsPhoneCjk::Read(PhoneLanguage);
            break;
        case 3:
            FrontRoomsPhoneVisitor::Hyphens();
            break;
        case 4:
            DockedPanel.Reset(FrontRoomsPhoneDockedPanel::Load());
            break;
        case 5:
            RegisteredLayer.Reset(FrontRoomsPhoneDockedPanel::LoadRegisteredLayer());
            bPhoneDone = true;
            break;
        default:
            bPhoneDone = true;
            break;
        }
    }
};

float AFrontRoomsTitleCamera::GetLogoOpacity() const
{
    // The title can lift while a newly started campaign is paused in Settings.
    if (LogoExitAt >= 0.)
    {
        const float Age = float(FPlatformTime::Seconds() - LogoExitAt);
        return FMath::Max(0.f, LogoAtHandoff - Age / frontrooms::migration::TitleStream::LogoExit);
    }
    return Warmup.TitleRunning() ? Stream.LogoOpacity() : 1.0f;
}

void AFrontRoomsTitleCamera::ConfigureWarmup(int32 Seed, bool bRetry)
{
    bCrawlBeforeHandoff = !bRetry;
    TitleWarmOptions Options;
    Options.allowed = FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(), TEXT("nullrhi")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("titleLoadingOff")) && GetNetMode() != NM_DedicatedServer;
    Options.editor = WITH_EDITOR != 0;
    Options.retry = bRetry;
    Options.behindTitle = !FParse::Param(FCommandLine::Get(), TEXT("titleLoadingUnderCurtain"));
    Options.stagedDependencies = Options.behindTitle;
    Options.profileRunSeed = Seed;
    Options.explicitRunSeed = true;
    if (Options.allowed && !Options.retry) NativeWarm = MakeShared<FFrontRoomsTitleNativeWarm>();
    Warmup.Begin(Options, Seed);
}

bool AFrontRoomsTitleCamera::CanAcceptStart() const
{
    return Warmup.CanAcceptStart();
}

void AFrontRoomsTitleCamera::StopWarmupForStart()
{
    if (Warmup.UsesStagedDependencies())
    {
        if (bWarmPrebuildFinished && WarmSlot.IsValid()) ReleaseWarmupCapture();
        else DiscardWarmupSlot();
        Warmup.SetReadyForHandoff();
        return;
    }
    if (Warmup.Phase() == TitleWarmPhase::Ready) return;
    DiscardWarmupSlot();
    TitleWarmOptions ReadyOptions;
    ReadyOptions.allowed = false;
    ReadyOptions.profileRunSeed = Warmup.RunSeed();
    ReadyOptions.explicitRunSeed = true;
    Warmup.Begin(ReadyOptions, ReadyOptions.profileRunSeed);
}

void AFrontRoomsTitleCamera::BuildWarmupSlot()
{
    FR_STREAM_TIMER(WarmupBuildSlot);
    constexpr double North = TitleWarmup::SlotDoorMetres * CentimetersPerMetre;
    // Unity plans all 20 canonical strip rows at prebuild; the offered rear line can move during the title.
    constexpr double Rear = North - frontrooms::migration::TitleStream::RoomCount *
        frontrooms::migration::TitleStream::Length * CentimetersPerMetre;
    const FVector Parking(0., TitleWarmup::SlotEastMetres * CentimetersPerMetre, 0.);
    const FTransform Origin(Parking);
    auto* World = GetWorld()->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(),
        Origin, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!World) return;
    World->Seed = Warmup.RunSeed();
    World->ChunkRadius = 2;
    World->bUseAuthoredModules = true;
    World->bUseReceptionOpening = true;
    World->bUseExitSequence = true;
    World->Rules = FFrontRoomsGameRules::Current();
    World->bFollowPlayer = false;
    World->Tags.AddUnique(FName(TEXT("FrontRooms.TitleWarmLamps")));
    const FVector StandIn(North - 300., TitleEast, Eye);
    World->ConfigureTitleHandoff(StandIn, static_cast<float>(North), static_cast<float>(Rear), Parking);
    World->FinishSpawning(Origin);
    World->SetActorTickEnabled(false);
    WarmSlot = World;
}

void AFrontRoomsTitleCamera::AdvanceWarmupSlot()
{
    FR_STREAM_TIMER(WarmupAdvance);
    auto* Slot = WarmSlot.Get();
    constexpr int32 OpeningChunks = 25;
    if (Slot && Slot->GetLoadedChunkCount() < OpeningChunks && !Slot->AdvanceTitlePrebuild())
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms title could not prepare its opening slot. Handoff will build normally."));
        DiscardWarmupSlot();
        Slot = nullptr;
    }
    bWarmPrebuildFinished = !Slot || Slot->GetLoadedChunkCount() == OpeningChunks;
}

AFrontRoomsProceduralWorld* AFrontRoomsTitleCamera::TakeWarmupSlot(const frontrooms::migration::TitleHandoff& Handoff)
{
    auto* Slot = WarmSlot.Get();
    if (!bWarmPrebuildFinished || !Slot || !Slot->ActivateTitlePrebuild(GetCrawlEye(),
        Handoff.doorLine * CentimetersPerMetre, Handoff.rearLine * CentimetersPerMetre))
    {
        DiscardWarmupSlot();
        return nullptr;
    }
    WarmSlot.Reset();
    UE_LOG(LogTemp, Display, TEXT("FrontRooms title reused %d prepared opening chunks."), Slot->GetLoadedChunkCount());
    return Slot;
}

void AFrontRoomsTitleCamera::ApplyCurtainAudio(float Gain)
{
    if (FMath::IsNearlyEqual(LastCurtainAudioGain, Gain)) return;
    if (!FrontRoomsAudioBridge::SetBusVolume(GetWorld(), TEXT("bus:/"), Gain)) return;
    if (FMath::IsNearlyZero(Gain) || FMath::IsNearlyEqual(Gain, 1.f))
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title loading curtain set FMOD master gain to %.1f."), Gain);
    LastCurtainAudioGain = Gain;
}

bool AFrontRoomsTitleCamera::DrawWarmupSlot(bool bDoorOnly)
{
    FR_STREAM_TIMER(WarmupDraw);
    auto* World = WarmSlot.Get();
    if (!World) return true;
    const bool bStaged = Warmup.UsesStagedDependencies() && NativeWarm.IsValid();
    if (bStaged && NativeWarm->bCapturePending)
    {
        if (!NativeWarm->Fence.IsFenceComplete()) return false;
        NativeWarm->bCapturePending = false;
        ++WarmViews;
    }
    const int32 Limit = bStaged ? (bDoorOnly ? DoorWarmViews : NativeWarmViews) : 3;
    if (WarmViews >= Limit) return true;
    if (bStaged && bDoorOnly && !World->AreTitleWarmDoorsReady()) return false;

    if (!WarmCapture.IsValid())
    {
        auto* Capture = NewObject<USceneCaptureComponent2D>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Capture);
        Capture->SetupAttachment(GetRootComponent());
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->bUseRayTracingIfEnabled = true; // Without it every map lamp would draw its own shadow maps here.
        Capture->FOVAngle = Camera->FieldOfView;
        Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture, NAME_None, RF_Transient);
        Capture->TextureTarget->ClearColor = FLinearColor::Black;
        Capture->TextureTarget->InitAutoFormat(768, 432);
        Capture->RegisterComponent();
        WarmCapture = Capture;
    }

    // The first two native views cover the closed entrance and its reception.
    // The two later looks reuse the existing capture route and need not delay the prompt.
    static const FVector LookOffsets[] = {
        FVector(-220.0, 0.0, Eye), FVector(220.0, 0.0, Eye), FVector(520.0, 0.0, Eye), FVector(840.0, 0.0, Eye)
    };
    static const FRotator LookRotations[] = {
        FRotator::ZeroRotator, FRotator::ZeroRotator, FRotator(0.f, 24.f, 0.f), FRotator(-8.f, -24.f, 0.f)
    };
    auto& Capture = *WarmCapture.Get();
    const int32 Index = bStaged ? WarmViews : WarmViews + 1;
    Capture.SetWorldLocationAndRotation(World->GetEntranceWorldLocation() + LookOffsets[Index], LookRotations[Index]);
    Capture.CaptureScene();
    if (bStaged)
    {
        NativeWarm->Fence.BeginFence();
        NativeWarm->bCapturePending = true;
        return false;
    }

    TArray<FColor> Pixels;
    if (auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
        Target && Target->ReadPixels(Pixels) && !Pixels.IsEmpty())
    {
        const FColor Initial = Pixels[0];
        for (int32 Probe = 1; Probe < Pixels.Num(); Probe += 97)
            if (Pixels[Probe] != Initial) { bWarmReadback = true; break; }
    }
    return ++WarmViews == Limit;
}

void AFrontRoomsTitleCamera::ReleaseWarmupCapture()
{
    if (auto* Capture = WarmCapture.Get())
    {
        Capture->TextureTarget = nullptr;
        RemoveInstanceComponent(Capture);
        Capture->DestroyComponent();
    }
    WarmCapture.Reset();
}

void AFrontRoomsTitleCamera::DiscardWarmupSlot()
{
    ReleaseWarmupCapture();
    if (auto* World = WarmSlot.Get()) World->Destroy();
    WarmSlot.Reset();
}

void AFrontRoomsTitleCamera::TickWarmup(float DeltaSeconds)
{
    if (!Viewer.IsValid() || Warmup.Phase() == TitleWarmPhase::Playing) return;
    const auto Phase = Warmup.Phase();
    const bool bFirstTitleDraw = Phase == TitleWarmPhase::FirstTitleDraw;
    bool bTitleDrew = bFirstTitleDraw;
    if (bFirstTitleDraw)
    {
        const auto& Slots = Stream.Rooms();
        for (size_t Index = 0; Index < Slots.size(); ++Index)
            if (Slots[Index].sequence == Stream.CurrentRoom())
            {
                bTitleDrew = Rooms[Index].AuthoredDoor.AreLiteProxiesReady();
                break;
            }
    }
    if (bFirstTitleDraw && FAssetCompilingManager::Get().GetNumRemainingAssets() != 0) bTitleDrew = false;
    if (bTitleDrew) ++WarmDrawFrames;
    if (Phase == TitleWarmPhase::Prebuild && !bWarmPrebuildFinished) AdvanceWarmupSlot();

    const bool bStaged = Warmup.UsesStagedDependencies() && NativeWarm.IsValid();
    float WarmSeconds = DeltaSeconds;
    if (bStaged)
    {
        const double Now = FPlatformTime::Seconds();
        WarmSeconds = static_cast<float>(Now - NativeWarm->LastTick);
        NativeWarm->LastTick = Now;
    }
    const bool bTitleWaitExpired = bFirstTitleDraw && (bStaged ? Warmup.SecondsInPhase() + WarmSeconds
        : GetGameTimeSinceCreation()) >= TitleProxyWaitSeconds;
    const bool bRendered = Phase == TitleWarmPhase::Render && DrawWarmupSlot(bStaged);

    TitleWarmDependencies Dependencies;
    if (bStaged && (Phase == TitleWarmPhase::Dependencies || Phase == TitleWarmPhase::Ready))
    {
        if (WarmSlot.IsValid() && WarmViews < NativeWarmViews && DrawWarmupSlot()) ReleaseWarmupCapture();
        if (Phase == TitleWarmPhase::Dependencies)
        {
            NativeWarm->AdvancePhone();
            Dependencies.preloadsReady = !IsAsyncLoading();
            Dependencies.phoneReady = NativeWarm->bPhoneDone;
            Dependencies.shadersReady = WITH_EDITOR || (FShaderPipelineCache::NumPrecompilesRemaining() == 0 &&
                PipelineStateCache::GetNumActivePipelinePrecompileTasks() == 0 &&
                FAssetCompilingManager::Get().GetNumRemainingAssets() == 0);
        }
    }

    const auto Events = Warmup.Tick(WarmSeconds, bTitleDrew || bTitleWaitExpired, bWarmPrebuildFinished,
        WarmSlot.IsValid(), bRendered, false, Dependencies);
    if (Events.prebuild)
    {
        bWarmAttempted = true;
        BuildWarmupSlot();
        bWarmPrebuildFinished = !WarmSlot.IsValid();
    }
    if (Events.discardPrebuilt) DiscardWarmupSlot();
    ApplyCurtainAudio(1.f - GetCurtainOpacity());
    if (bStaged && Phase == TitleWarmPhase::Render && Warmup.Phase() == TitleWarmPhase::Dependencies)
    {
        if (Events.timedOut)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms title reached its %.0fs door warm cap; startup can continue."),
                TitleWarmup::RenderCap);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("FrontRooms title door proxies and %d entrance views submitted."), WarmViews);
        }
    }
    if (Events.assetCap)
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms title run asset preloads reached their %.0fs cap."), TitleWarmup::PreloadCap);
    if (Events.phoneCap)
    {
        NativeWarm->bPhoneDone = true;
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms title phone statics reached their %.0fs cap."), TitleWarmup::PhoneCap);
    }
    if (Events.shaderCap)
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms title shader precompiles reached their %.0fs cap."), TitleWarmup::ShaderCap);
    if (Events.becameReady && bWarmAttempted)
    {
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title warmup: seed %d, title frames %d, submitted views %d, varied pixels %s, cached chunks %d."),
            Warmup.RunSeed(), WarmDrawFrames, WarmViews, bStaged ? TEXT("not read back") : bWarmReadback ? TEXT("yes") : TEXT("no"),
            WarmSlot.IsValid() ? WarmSlot->GetLoadedChunkCount() : 0);
    }
}
