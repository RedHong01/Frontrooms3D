#include "FrontRoomsCampaign.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TextureResource.h"

namespace
{
    using frontrooms::migration::TitleWarmOptions;
    using frontrooms::migration::TitleWarmPhase;
    using frontrooms::migration::TitleWarmup;
    constexpr double CentimetersPerMetre = 100.0;
    constexpr double TitleEast = 256.5 * CentimetersPerMetre;
    constexpr double Eye = 162.0;
    constexpr float TitleProxyWaitSeconds = 10.f;
}

float AFrontRoomsTitleCamera::GetLogoOpacity() const
{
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
    Options.profileRunSeed = Seed;
    Options.explicitRunSeed = true;
    Warmup.Begin(Options, Seed);
}

bool AFrontRoomsTitleCamera::CanAcceptStart() const
{
    return Warmup.Phase() == TitleWarmPhase::Ready || WITH_EDITOR;
}

void AFrontRoomsTitleCamera::StopWarmupForStart()
{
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
    constexpr double North = TitleWarmup::SlotDoorMetres * CentimetersPerMetre;
    constexpr double Rear = North - 6000.0;
    const FTransform Origin = FTransform::Identity;
    auto* World = GetWorld()->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(),
        Origin, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!World) return;
    World->Seed = Warmup.RunSeed();
    World->ChunkRadius = 2;
    World->bUseAuthoredModules = true;
    World->bUseReceptionOpening = true;
    World->bUseExitSequence = true;
    World->bFollowPlayer = false;
    World->Tags.AddUnique(FName(TEXT("FrontRooms.TitleWarmLamps")));
    World->ConfigureTitleHandoff(FVector(North - 300.0, TitleEast, Eye), North, Rear);
    World->FinishSpawning(Origin);
    if (!World->GetOpeningStation())
    {
        World->Destroy();
        return;
    }
    // Solve from the canonical door first so shifting the temporary world never changes its procedural cells.
    World->AddActorWorldOffset(FVector(0.0, TitleWarmup::SlotEastMetres * CentimetersPerMetre, 0.0));
    World->SetActorTickEnabled(false);
    WarmSlot = World;
}

bool AFrontRoomsTitleCamera::DrawWarmupSlot()
{
    auto* World = WarmSlot.Get();
    if (!World) return true;
    if (!WarmCapture.IsValid())
    {
        auto* Capture = NewObject<USceneCaptureComponent2D>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Capture);
        Capture->SetupAttachment(GetRootComponent());
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->FOVAngle = Camera->FieldOfView;
        Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture, NAME_None, RF_Transient);
        Capture->TextureTarget->ClearColor = FLinearColor::Black;
        Capture->TextureTarget->InitAutoFormat(768, 432);
        Capture->RegisterComponent();
        WarmCapture = Capture;
    }

    static const FVector LookOffsets[] = {
        FVector(220.0, 0.0, Eye), FVector(520.0, 0.0, Eye), FVector(840.0, 0.0, Eye)
    };
    static const FRotator LookRotations[] = {
        FRotator::ZeroRotator, FRotator(0.f, 24.f, 0.f), FRotator(-8.f, -24.f, 0.f)
    };
    auto& Capture = *WarmCapture.Get();
    Capture.SetWorldLocationAndRotation(World->GetEntranceWorldLocation() + LookOffsets[WarmViews], LookRotations[WarmViews]);
    Capture.CaptureScene();
    TArray<FColor> Pixels;
    if (auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
        Target && Target->ReadPixels(Pixels) && !Pixels.IsEmpty())
    {
        const FColor Initial = Pixels[0];
        for (int32 Index = 1; Index < Pixels.Num(); Index += 97)
            if (Pixels[Index] != Initial) { bWarmReadback = true; break; }
    }
    return ++WarmViews == UE_ARRAY_COUNT(LookOffsets);
}

void AFrontRoomsTitleCamera::DiscardWarmupSlot()
{
    if (auto* Capture = WarmCapture.Get())
    {
        Capture->TextureTarget = nullptr;
        RemoveInstanceComponent(Capture);
        Capture->DestroyComponent();
    }
    WarmCapture.Reset();
    if (auto* World = WarmSlot.Get()) World->Destroy();
    WarmSlot.Reset();
}

void AFrontRoomsTitleCamera::TickWarmup(float DeltaSeconds)
{
    if (!Viewer.IsValid() || Warmup.Phase() == TitleWarmPhase::Playing) return;
    const bool bFirstTitleDraw = Warmup.Phase() == TitleWarmPhase::FirstTitleDraw;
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
    if (bTitleDrew) ++WarmDrawFrames;
    const bool bTitleWaitExpired = bFirstTitleDraw && GetGameTimeSinceCreation() >= TitleProxyWaitSeconds;
    const bool bRendered = Warmup.Phase() == TitleWarmPhase::Render && DrawWarmupSlot();
    const auto Events = Warmup.Tick(DeltaSeconds, bTitleDrew || bTitleWaitExpired, bWarmPrebuildFinished,
        WarmSlot.IsValid(), bRendered, false);
    if (Events.prebuild)
    {
        bWarmAttempted = true;
        BuildWarmupSlot();
        bWarmPrebuildFinished = true;
    }
    if (Events.discardPrebuilt) DiscardWarmupSlot();
    if (Events.becameReady && bWarmAttempted)
    {
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title warmup: seed %d, title frames %d, captured views %d, varied pixels %s."),
            Warmup.RunSeed(), WarmDrawFrames, WarmViews, bWarmReadback ? TEXT("yes") : TEXT("no"));
    }
}
