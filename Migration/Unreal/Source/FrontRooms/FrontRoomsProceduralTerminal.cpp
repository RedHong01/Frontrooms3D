#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsMobileHapticsSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "FrontRoomsOfficeTerminal.h"
#include "GameFramework/PlayerController.h"
#include "SceneView.h"

namespace
{
    bool GetProjection(const APlayerController& Player, FSceneViewProjectionData& Data)
    {
        const ULocalPlayer* LocalPlayer = Player.GetLocalPlayer();
        return LocalPlayer && LocalPlayer->ViewportClient && LocalPlayer->ViewportClient->Viewport &&
            LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport, Data);
    }

    FFrontRoomsTerminalReadContext ReadContext(const APlayerController& Player)
    {
        const FMinimalViewInfo View = Player.PlayerCameraManager
            ? Player.PlayerCameraManager->GetCameraCacheView() : FMinimalViewInfo();
        FSceneViewProjectionData Projection;
        float Aspect = View.AspectRatio;
        float HorizontalFov = View.FOV;
        if (GetProjection(Player, Projection))
        {
            const auto& Rect = Projection.GetConstrainedViewRect();
            if (Rect.Height() > 0) Aspect = static_cast<float>(Rect.Width()) / Rect.Height();
            const double ScaleX = FMath::Abs(Projection.ProjectionMatrix.M[0][0]);
            if (ScaleX > UE_SMALL_NUMBER) HorizontalFov = FMath::RadiansToDegrees(2.0 * FMath::Atan(1.0 / ScaleX));
        }
        return {HorizontalFov, Aspect, 6.f};
    }
}

void AFrontRoomsProceduralWorld::TickOfficeTerminals(APlayerController& Player)
{
    if (!OfficeTerminalDeck) return;
    FSceneViewProjectionData Projection;
    if (!GetProjection(Player, Projection)) return;
    FConvexVolume Frustum;
    GetViewFrustumBounds(Frustum, Projection.ComputeViewProjectionMatrix(), false);

    struct FCandidate
    {
        UFrontRoomsOfficeTerminalComponent* Terminal;
        double Distance;
        uint64 Sequence;
        bool* bFailureLogged;
    };
    TArray<UFrontRoomsOfficeTerminalComponent*, TInlineAllocator<8>> Standing;
    TArray<FCandidate, TInlineAllocator<8>> Candidates;
    const auto Consider = [&](UFrontRoomsOfficeTerminalComponent* Terminal, uint64 Sequence, bool* bFailureLogged)
    {
        if (!Terminal) return;
        Standing.Add(Terminal);
        double Distance = 0;
        if (Terminal->WantsActive(Projection.ViewOrigin, Frustum, Distance)) Candidates.Add({Terminal, Distance, Sequence, bFailureLogged});
    };
    Consider(GetDeskTerminal(), 0, nullptr);
    for (auto& Entry : Chunks)
        Consider(Entry.Value.OfficeTerminal.Get(), Entry.Value.TerminalSequence, &Entry.Value.bTerminalFailureLogged);
    Candidates.Sort([](const FCandidate& A, const FCandidate& B)
    {
        const bool AReading = A.Terminal->IsReading();
        const bool BReading = B.Terminal->IsReading();
        if (AReading != BReading) return AReading;
        if (A.Distance != B.Distance) return A.Distance < B.Distance;
        return A.Sequence < B.Sequence;
    });

    TArray<const UFrontRoomsOfficeTerminalComponent*, TInlineAllocator<2>> Live;
    for (const auto& Candidate : Candidates)
    {
        if (Live.Num() >= UFrontRoomsOfficeTerminalComponent::DesktopLiveBudget) break;
        FString Error;
        if (Candidate.Terminal->SetDisplayActive(true, Error))
        {
            Live.Add(Candidate.Terminal);
        }
        else if (!Error.IsEmpty() && Candidate.bFailureLogged && !*Candidate.bFailureLogged)
        {
            *Candidate.bFailureLogged = true;
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms Office terminal activation: %s."), *Error);
        }
    }

    for (auto* Terminal : Standing)
    {
        if (!Terminal->IsDisplayActive() || Live.Contains(Terminal)) continue;
        FString Error;
        Terminal->SetDisplayActive(false, Error);
    }
}

UFrontRoomsOfficeTerminalComponent* AFrontRoomsProceduralWorld::AimOfficeTerminal(
    APlayerController& Player, FVector Eye, FVector Forward) const
{
    if (!OfficeTerminalDeck || RelayInterruptsWatch()) return nullptr;
    const auto Context = ReadContext(Player);
    UFrontRoomsOfficeTerminalComponent* Closest = nullptr;
    double Distance = TNumericLimits<double>::Max();
    const auto Consider = [&](UFrontRoomsOfficeTerminalComponent* Terminal)
    {
        if (!Terminal || !Terminal->IsDisplayActive()) return;
        const double Candidate = FVector::DistSquared(Eye, Terminal->GetScreenPose().GetLocation());
        if (Candidate >= Distance || !Terminal->CanRead(Eye, Forward, Player.GetPawn(), &Context)) return;
        Closest = Terminal;
        Distance = Candidate;
    };
    Consider(GetDeskTerminal());
    for (const auto& Entry : Chunks) Consider(Entry.Value.OfficeTerminal.Get());
    return Closest;
}

bool AFrontRoomsProceduralWorld::TryReadOfficeTerminal(APlayerController& Player, FVector Eye, FVector Forward)
{
    auto* Terminal = AimOfficeTerminal(Player, Eye, Forward);
    if (!Terminal || !Phone) return false;
    if (UseDeskTerminal(*Terminal)) return true;
    const auto Context = ReadContext(Player);
    if (!Terminal->TryRead(*Phone, GetOpeningFloor(), Eye, Forward, &Player, &Context)) return false;
    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Inspect);
    return true;
}

UFrontRoomsOfficeTerminalComponent* AFrontRoomsProceduralWorld::GetReadTerminal() const
{
    if (auto* Terminal = GetDeskTerminal(); Terminal && Terminal->IsReading()) return Terminal;
    for (const auto& Entry : Chunks)
        if (auto* Terminal = Entry.Value.OfficeTerminal.Get(); Terminal && Terminal->IsReading()) return Terminal;
    return nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsOfficeDressingRuntime.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCampaignOfficeTerminalTest, "FrontRooms.Office.CampaignTerminal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCampaignOfficeTerminalTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    constexpr int32 Seed = 20656951;
    constexpr double Tile = MapConstants::ChunkSizeMeters * 100.0;
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!TestTrue(TEXT("Load the real Unity office catalog"), FFrontRoomsModuleCatalog::Load(
        FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Campaign terminal test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Campaign runtime map actor"), Runtime)) return false;
    Runtime->Seed = Seed;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseAuthoredModules = true;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;
    if (!TestTrue(TEXT("Prepare the live campaign before streaming its Office chunks"), Runtime->PrepareOpening())) return false;

    const auto LoadedTerminals = [&]()
    {
        TArray<UFrontRoomsOfficeTerminalComponent*> Result;
        TInlineComponentArray<UFrontRoomsOfficeTerminalComponent*> Existing(Runtime);
        for (auto* Terminal : Existing)
            if (Terminal->IsRegistered()) Result.Add(Terminal);
        return Result;
    };
    MapGenerator Generator(Catalog.Settings(Seed), Catalog.Modules);
    TArray<UFrontRoomsOfficeTerminalComponent*> Terminals;
    FVector HostLocation = FVector::ZeroVector;
    for (int32 Y = -5; Y <= 5 && Terminals.IsEmpty(); ++Y)
    for (int32 X = -5; X <= 5 && Terminals.IsEmpty(); ++X)
    {
        const auto Chunk = Generator.Generate({X, Y}, 0, 1);
        if (!Chunk.hasKey || Chunk.ownZone.theme != ZoneTheme::Office) continue;
        std::vector<RoomFurnishingPlan> Plans(Chunk.rooms.size());
        for (size_t Index = 0; Index < Plans.size(); ++Index)
            Plans[Index] = PlanRoomFurnishing(Generator, Chunk, Index);
        if (!FindOfficeTerminalRoom(Chunk, Plans, Seed)) continue;
        HostLocation = FVector((Y + .5) * Tile, (X + .5) * Tile, 87.5);
        if (!Runtime->RefreshAtWorldLocation(HostLocation)) return false;
        Terminals = LoadedTerminals();
    }
    if (!TestEqual(TEXT("The normal campaign chunk contains exactly one authored terminal"), Terminals.Num(), 1)) return false;
    auto* Original = Terminals[0];
    TestNull(TEXT("The distant terminal does not draw a content slot before ACTIVE"), Original->GetProgram());
    const FTransform Screen = Original->GetScreenPose();
    if (!TestTrue(TEXT("First camera activation selects original terminal content"), Original->SetDisplayActive(true, Error)) ||
        !TestNotNull(TEXT("Original terminal program"), Original->GetProgram())) return false;
    const FString Source = Original->GetProgram()->GetSource();

    TWeakObjectPtr<UFrontRoomsOfficeTerminalComponent> Previous = Original;
    if (!Runtime->RefreshAtWorldLocation(HostLocation + FVector(Tile * 180, Tile * 180, 0))) return false;
    TestTrue(TEXT("Streaming out removes the terminal before removing its monitor"), !Previous.IsValid() || !Previous->IsRegistered());
    if (!Runtime->RefreshAtWorldLocation(HostLocation)) return false;
    Terminals = LoadedTerminals();
    if (!TestEqual(TEXT("Streaming the host back mounts one terminal"), Terminals.Num(), 1)) return false;
    auto* Reloaded = Terminals[0];
    TestTrue(TEXT("The same CRT returns at the same authored pose"), Reloaded->GetScreenPose().Equals(Screen, .01));
    if (!TestTrue(TEXT("The reloaded terminal can become ACTIVE"), Reloaded->SetDisplayActive(true, Error)) ||
        !TestNotNull(TEXT("Reloaded terminal program"), Reloaded->GetProgram())) return false;
    TestEqual(TEXT("Reactivating the same office restores its original terminal content"), Reloaded->GetProgram()->GetSource(), Source);
    return true;
}
#endif
