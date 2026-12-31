// Fixed route through the campaign for measuring hitches: the start click, walking and running
// across chunk borders, down through the closed lobby, being caught and trying again, and down the
// stairs that the second try has in place of the lobby.
//
//   -ExecCmds="FrontRooms.StreamingRoute"
//   -FrontRoomsRouteOut=<fresh folder>
//   -FrontRoomsRoute=<route.json>     cells to walk; without it the game finds a way and writes <out>/route.json
//   -FrontRoomsRouteInventory         stand still after every leg and list all placed parts and lamps
//   -FrontRoomsRouteProfile           also write a CSV profile with one event per phase
//   -FrontRoomsRouteShots             take pictures on the way. With -Deterministic -FPS=60 two builds take the same ones
//   -FrontRoomsRouteMemory            stand still after every leg, collect garbage and add what the program holds to memory.csv
//   -FrontRoomsRouteRounds=<n>        be caught, try again and change the floor so many times (1)
//   -logpso                           the engine records every pipeline that is used; the route saves the recording at its end
//
// frames.csv holds one row per frame: which phase it belongs to, how long it took on the wall clock
// and for how much of that the game thread was really working, without waiting (work_ms, Windows
// only). The pawn is moved along the cells at the player's own walking and running speeds, with
// real floor heights, so every build of the game sees the same rooms at the same moments. The
// route never comes back to a chunk it has left, since those are laid out anew after half a minute.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStreamedParts.h"
#include "FrontRoomsWalkableStairScene.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "RHIStats.h"
#include "UnrealClient.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectArray.h"
#include "UObject/UObjectIterator.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <intrin.h>
#endif

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsRoute, Log, All);

namespace
{
    using namespace frontrooms::migration;

    constexpr double CellCm = MapConstants::CellSizeMeters * 100.;
    constexpr double WalkCm = 320., RunCm = 550.;

    struct FRouteLeg
    {
        FString Name;
        double Speed = WalkCm;
        TArray<FIntPoint> Cells;
    };

    struct FRouteFrame
    {
        double Milliseconds = 0.;
        int32 Phase = 0, Floor = 0, Loaded = 0;
        FIntPoint Chunk = FIntPoint::ZeroValue;
        FVector Feet = FVector::ZeroVector;
        double Ahead = -1.;
        uint64 Work = 0;
    };

    // The processor's clock, and how many of its ticks this thread has had a core for.
    uint64 ClockTicks()
    {
#if PLATFORM_WINDOWS
        return __rdtsc();
#else
        return 0;
#endif
    }

    // Pictures are taken at fixed steps of the game's own time. Everything else happens in real time.
    double Clock()
    {
        return FApp::UseFixedTimeStep() ? FApp::GetCurrentTime() : FPlatformTime::Seconds();
    }

    uint64 ThreadTicks()
    {
#if PLATFORM_WINDOWS
        ULONG64 Ticks = 0;
        ::QueryThreadCycleTime(::GetCurrentThread(), &Ticks);
        return Ticks;
#else
        return 0;
#endif
    }

    struct FRouteReport
    {
        void AddError(const FString& Text) { UE_LOG(LogFrontRoomsRoute, Error, TEXT("%s"), *Text); }
        void AddInfo(const FString& Text) { UE_LOG(LogFrontRoomsRoute, Display, TEXT("%s"), *Text); }
    };

    FIntPoint ChunkOfCell(FIntPoint Cell)
    {
        const auto Chunk = MapGenerator::ChunkOf({Cell.X, Cell.Y});
        return {Chunk.x, Chunk.y};
    }

    FVector CellCentre(const AFrontRoomsProceduralWorld& Map, FIntPoint Cell)
    {
        return Map.GetActorTransform().TransformPosition(FVector((Cell.Y + .5) * CellCm, (Cell.X + .5) * CellCm, 0.));
    }

    FIntPoint CellAt(const AFrontRoomsProceduralWorld& Map, FVector World)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(World);
        return {FMath::FloorToInt32(Local.Y / CellCm), FMath::FloorToInt32(Local.X / CellCm)};
    }

    bool SaveText(const FString& Path, const FString& Text)
    {
        return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    class FStreamingRoute
    {
    public:
        bool Load()
        {
            const TCHAR* Line = FCommandLine::Get();
            FString Path;
            FParse::Value(Line, TEXT("FrontRoomsRouteOut="), Out);
            FParse::Value(Line, TEXT("FrontRoomsRoute="), Path);
            bInventory = FParse::Param(Line, TEXT("FrontRoomsRouteInventory"));
            bProfile = FParse::Param(Line, TEXT("FrontRoomsRouteProfile"));
            bShots = FParse::Param(Line, TEXT("FrontRoomsRouteShots"));
            bMemory = FParse::Param(Line, TEXT("FrontRoomsRouteMemory"));
            FParse::Value(Line, TEXT("FrontRoomsRouteRounds="), Rounds);
            if (Out.IsEmpty())
            {
                UE_LOG(LogFrontRoomsRoute, Error, TEXT("The route needs -FrontRoomsRouteOut=<folder>."));
                return false;
            }
            Out = FPaths::ConvertRelativePathToFull(Out);
            IFileManager::Get().MakeDirectory(*Out, true);
            bFind = Path.IsEmpty();
            if (bFind)
            {
                // North and east only: the window of loaded chunks never moves back over ground it has left.
                Legs = {{TEXT("walk"), WalkCm}, {TEXT("run"), RunCm}, {TEXT("walk"), WalkCm}, {TEXT("run"), RunCm}};
            }
            else if (!Read(Path))
            {
                UE_LOG(LogFrontRoomsRoute, Error, TEXT("Could not read the route %s."), *Path);
                return false;
            }
            Phases.Add(TEXT("load"));
            Frames.Reserve(60000);
            LastTick = StartSeconds = FPlatformTime::Seconds();
            StartTicks = ClockTicks();
            LastTicks = ThreadTicks();
            Limit(300.);
            return true;
        }

        bool Tick()
        {
            const double Now = Clock();
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Campaign = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Map = Campaign && !Campaign->IsAtTitle() ? Campaign->GetRuntimeWorld() : nullptr;
            Record(FPlatformTime::Seconds(), Map, Player);
            if (Step == EStep::Leave) return Leave(Now);
            if (Now > StepLimit) return Finish(TEXT("ran out of time"));
            if (!Player || !Campaign || !Viewport->Viewport) return true;
            if (bProfile && !bProfiling)
            {
#if CSV_PROFILER
                FCsvProfiler::Get()->BeginCapture(-1, Out, TEXT("profile.csv"));
#endif
                bProfiling = true;
            }
            if (bSpaceDown) Space(*Player, *Viewport, false);
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            const bool bControlled = Map && Pawn && Player->GetViewTarget() == Pawn;
            const double Seconds = FMath::Min(FApp::GetDeltaTime(), .05);
            if (bControlled && Step != EStep::Caught && Step != EStep::Retry)
                for (TActorIterator<AFrontRoomsRelayActor> It(World); It; ++It) It->Destroy();

            switch (Step)
            {
            case EStep::Title:
            {
                bool bPrompt = false;
                double Eye = 0.;
                if (Campaign->IsAtTitle())
                    for (TActorIterator<AFrontRoomsTitleCamera> It(World); It; ++It)
                    {
                        bPrompt = It->ShouldShowStartPrompt() && It->CanAcceptStart();
                        Eye = It->GetCrawlEye().X;
                    }
                // The camera crawls on while the level gets ready, and how long that takes differs from run to run. Pictures
                // begin at a fixed place, so that every run shows the same rooms with the same doors open.
                if (bShots && Eye < ShotsFromCm)
                {
                    bInTime |= bPrompt;
                    return true;
                }
                if (bShots && !bInTime) return Finish(TEXT("the prompt came too late for pictures"));
                if (!bPrompt) return true;
                Begin(TEXT("title"));
                Go(EStep::Prompt, Now, 3.);
                return true;
            }
            case EStep::Prompt:
                if (bShots ? PhaseFrames < TitleShots : Now < Until) return true;
                Begin(TEXT("start"));
                PressedAt = Now;
                Space(*Player, *Viewport, true);
                Go(EStep::Start, Now, 0.);
                return true;
            case EStep::Start:
                if (!bControlled)
                {
                    if (Campaign->IsAtTitle() && Now - PressedAt > 2.) return Finish(TEXT("could not start from the title"));
                    return true;
                }
                if (Until == 0.)
                {
                    Measure(TEXT("start: key to control"), (Now - PressedAt) * 1000.);
                    Until = Now + 3.;
                }
                if (Now < Until) return true;
                if (!Check(*World, *Map, TEXT("start"))) return true;
                Begin(TEXT("enter"));
                EnterAlong = FVector::DotProduct(Pawn->GetActorLocation() - Map->GetEntranceWorldLocation(), Map->GetActorForwardVector());
                Go(EStep::Enter, Now, 0.);
                return true;
            case EStep::Enter:
            {
                EnterAlong = FMath::Min(EnterAlong + WalkCm * Seconds, 1.5 * CellCm);
                const FVector Feet = Map->GetEntranceWorldLocation() + Map->GetActorForwardVector() * EnterAlong;
                Place(*Pawn, *Player, FVector(Feet.X, Feet.Y, Map->GetActorLocation().Z), Map->GetActorForwardVector(), Seconds);
                if (EnterAlong < 1.5 * CellCm) return true;
                if (bFind) Legs[0].Cells.Add(CellAt(*Map, Feet));
                Leg = Cell = 0;
                Fraction = 0.;
                Begin(Legs[0].Name);
                Go(EStep::Walk, Now, 0.);
                return true;
            }
            case EStep::Walk:
                return Walk(*World, *Map, *Pawn, *Player, Now, Seconds);
            case EStep::Rest:
                if (Now < Until) return true;
                Begin(TEXT("jump"));
                Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                Go(EStep::Key, Now, 0.);
                return true;
            case EStep::Key:
                // The key is far away, so its rooms must be there before the pawn can be put next to it.
                if (const auto* Fixtures = Map->GetExitEnvironment(); Stairs.GetPhase() == 0 && Fixtures && Fixtures->StairKeyTarget.IsValid())
                    Map->RefreshAtWorldLocation(Fixtures->StairKeyTarget->Bounds.Origin);
                if (Stairs.Update(Report, *Map, *Pawn, *Player, *Viewport) == FrontRoomsCampaignFloorTestAccess::EProgress::Failed)
                    return Finish(TEXT("could not open the way down"));
                if (Stairs.GetPhase() != AwaitNextFloor) return true;
                bStairs = Map->GetWalkableStair() != nullptr;
                Begin(bStairs ? TEXT("stair") : TEXT("lobby"));
                Along = DoorSince = 0.;
                bChanged = bThrough = false;
                Turns = 0;
                EnteredAt = Now;
                Go(bStairs ? EStep::Stair : EStep::Lobby, Now, 0.);
                return true;
            case EStep::Stair:
                return Descend(*Map, *Pawn, *Player, Now, Seconds);
            case EStep::Lobby:
                return Cross(*World, *Map, *Pawn, *Player, Now, Seconds);
            case EStep::Below:
                if (Now < Until) return true;
                if (!Check(*World, *Map, bStairs ? TEXT("stair") : TEXT("lobby"))) return true;
                if (Retries >= Rounds) return Finish(nullptr);
                Begin(TEXT("caught"));
                Campaign->ShowCaught(*Player, Map->GetOpeningFloor(), 40);
                Go(EStep::Caught, Now, 1.5);
                return true;
            case EStep::Caught:
                if (Now < Until) return true;
                Begin(TEXT("retry"));
                PressedAt = Now;
                CaughtWorld = World;
                if (!Campaign->TryAgain(*Player, false)) return Finish(TEXT("could not try again"));
                Go(EStep::Retry, Now, 0.);
                return true;
            case EStep::Retry:
                if (!bControlled || CaughtWorld == World) return true;
                if (Until == 0.)
                {
                    Measure(TEXT("retry: request to control"), (Now - PressedAt) * 1000.);
                    Until = Now + 3.;
                }
                if (Now < Until) return true;
                if (!Check(*World, *Map, TEXT("retry"))) return true;
                ++Retries;
                Stairs = {};
                Go(EStep::Rest, Now, 0.);
                return true;
            default:
                return true;
            }
        }

        // A picture of the next frame, named after its place on the route.
        void Shoot()
        {
            if (!bShots || Step == EStep::Leave) return;
            const int32 At = PhaseFrames++;
            const FString& Phase = Phases[CurrentPhase];
            const bool bClose = Phase == TEXT("start") || Phase == TEXT("retry") ? At < 30 : Phase == TEXT("title") ? At > TitleShots - 5 :
                Turns > 0 && Turns < TurnFrames;
            if (Phase != TEXT("load") && (bClose || At % 20 == 0))
                FScreenshotRequest::RequestScreenshot(Out / FString::Printf(TEXT("shots/%02d_%s_%04d.png"), PhasesBegun, *Phase, At), false, false);
        }

    private:
        enum class EStep : uint8 { Title, Prompt, Start, Enter, Walk, Rest, Key, Stair, Lobby, Below, Caught, Retry, Leave };
        static constexpr int32 AwaitNextFloor = 7; // FFirstLowerFloor stands behind the exit and waits for the floor to change.
        static constexpr int32 TurnFrames = 90;
        static constexpr int32 TitleShots = 180;        // frames between the first picture and the key
        static constexpr double ShotsFromCm = 950.;     // the next door is still shut when the key is pressed

        void Limit(double Seconds) { StepLimit = Clock() + Seconds; }

        void Go(EStep Next, double Now, double Wait)
        {
            Step = Next;
            Until = Wait > 0. ? Now + Wait : 0.;
            Limit(120.);
        }

        void Begin(const FString& Phase)
        {
            const int32 Next = Phases.AddUnique(Phase);
            if (Next == CurrentPhase) return;
            CurrentPhase = Next;
            PhaseFrames = 0;
            ++PhasesBegun;
            UE_LOG(LogFrontRoomsRoute, Display, TEXT("Route phase %s from frame %d."), *Phase, Frames.Num());
#if CSV_PROFILER
            if (bProfiling) CSV_EVENT_GLOBAL(TEXT("Route %s"), *Phase);
#endif
        }

        void Measure(const TCHAR* What, double Milliseconds)
        {
            UE_LOG(LogFrontRoomsRoute, Display, TEXT("Route %s %.1f ms."), What, Milliseconds);
            Measures.Add({What, Milliseconds});
        }

        void Record(double Now, const AFrontRoomsProceduralWorld* Map, const APlayerController* Player)
        {
            auto& Row = Frames.AddDefaulted_GetRef();
            Row.Milliseconds = (Now - LastTick) * 1000.;
            Row.Phase = CurrentPhase;
            Row.Ahead = Ahead;
            Ahead = -1.;
            LastTick = Now;
            const uint64 Ticks = ThreadTicks();
            Row.Work = Ticks - LastTicks;
            LastTicks = Ticks;
            if (!Map) return;
            Row.Floor = Map->GetOpeningFloor();
            Row.Loaded = Map->GetLoadedChunkCount();
            Row.Chunk = Map->GetActiveChunk();
            if (const APawn* Pawn = Player ? Player->GetPawn().Get() : nullptr) Row.Feet = Pawn->GetActorLocation();
        }

        void Space(APlayerController& Player, UGameViewportClient& Client, bool bDown)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport, FInputDeviceId::CreateFromInternalId(0), EKeys::SpaceBar,
                bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
            bSpaceDown = bDown;
        }

        static TOptional<double> FloorHeight(const APawn& Pawn, FVector Feet)
        {
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRoute), false, &Pawn);
            FHitResult Hit;
            if (!Pawn.GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector::UpVector * 65., Feet - FVector::UpVector * 45.,
                ECC_Pawn, Query) || Hit.ImpactNormal.Z < .7) return {};
            return Hit.ImpactPoint.Z;
        }

        void Place(AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player, FVector Feet, FVector Towards, double Seconds)
        {
            auto* Movement = Pawn.GetCharacterMovement();
            Movement->StopMovementImmediately();
            Movement->DisableMovement();
            const auto Height = FloorHeight(Pawn, Feet);
            if (Height) Feet.Z = *Height;
            else if (++MissingFloor == 1)
                UE_LOG(LogFrontRoomsRoute, Error, TEXT("Route found no floor under the player at %s."), *Feet.ToCompactString());
            const double Half = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const double Yaw = Player.GetControlRotation().Yaw;
            const double Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Towards.Rotation().Yaw), -270. * Seconds, 270. * Seconds);
            const FRotator Facing(0., FRotator::NormalizeAxis(Yaw + Turn), 0.);
            Pawn.SetActorLocationAndRotation(Feet + FVector::UpVector * (Half + 2.2), Facing, false, nullptr, ETeleportType::TeleportPhysics);
            Player.SetControlRotation(Facing);
        }

        bool Walk(UWorld& World, AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, double Now, double Seconds)
        {
            auto& Current = Legs[Leg];
            if (Cell + 1 >= Current.Cells.Num())
            {
                if (bFind && !Extend(Map)) return true;
                if (Cell + 1 >= Current.Cells.Num()) return EndLeg(World, Map, Now);
            }
            Limit(120.);
            double Stride = Current.Speed * Seconds;
            while (Stride > 0. && Cell + 1 < Current.Cells.Num())
            {
                const double Left = (1. - Fraction) * CellCm;
                if (Stride < Left)
                {
                    Fraction += Stride / CellCm;
                    break;
                }
                Stride -= Left;
                Fraction = 0.;
                ++Cell;
                if (Cell + 1 < Current.Cells.Num()) CheckEdge(Map, Current.Cells[Cell], Current.Cells[Cell + 1]);
            }
            const FVector From = CellCentre(Map, Current.Cells[Cell]);
            const FVector To = Cell + 1 < Current.Cells.Num() ? CellCentre(Map, Current.Cells[Cell + 1]) : From;
            const FVector Heading = To.Equals(From) ? Pawn.GetActorForwardVector() : To - From;
            Place(Pawn, Player, FMath::Lerp(From, To, Fraction), Heading, Seconds);
            LookAhead(Map, Pawn);
            return true;
        }

        void CheckEdge(const AFrontRoomsProceduralWorld& Map, FIntPoint A, FIntPoint B)
        {
            const auto Kind = Map.TryRuntimeEdge(A, B);
            if (Kind && *Kind != EdgeKind::Wall && *Kind != EdgeKind::Window) return;
            ++BlockedEdges;
            UE_LOG(LogFrontRoomsRoute, Error, TEXT("Route step %d,%d to %d,%d is %s in this build."), A.X, A.Y, B.X, B.Y,
                Kind ? TEXT("closed") : TEXT("not loaded"));
        }

        // How far along the cells still to come there is ground to stand on, up to 30 m.
        void LookAhead(const AFrontRoomsProceduralWorld& Map, const APawn& Pawn)
        {
            Ahead = 0.;
            int32 InLeg = Leg, At = Cell;
            for (int32 Sample = 1; Sample <= 10; ++Sample)
            {
                if (++At >= Legs[InLeg].Cells.Num())
                {
                    if (++InLeg >= Legs.Num() || Legs[InLeg].Cells.Num() < 2) return;
                    At = 1;
                }
                if (!FloorHeight(Pawn, CellCentre(Map, Legs[InLeg].Cells[At]))) return;
                Ahead = (Sample - Fraction) * CellCm;
            }
        }

        // Looks for the shortest way into the next chunk of the leg once everything around the player stands.
        bool Extend(const AFrontRoomsProceduralWorld& Map)
        {
            static constexpr int32 Chunks[] = {2, 2, 1, 2};
            auto& Cells = Legs[Leg].Cells;
            const FIntPoint From = Cells.Last();
            if (Found == Chunks[Leg]) return true;
            if (Map.GetActiveChunk() != ChunkOfCell(From) || Map.GetLoadedChunkCount() != 25) return false;
            const FIntPoint Goal = ChunkOfCell(From) + (Leg % 2 == 0 ? FIntPoint(0, 1) : FIntPoint(1, 0));
            TMap<FIntPoint, FIntPoint> Came{{From, From}};
            TArray<FIntPoint> Open{From};
            for (int32 Next = 0; Next < Open.Num(); ++Next)
            {
                const FIntPoint At = Open[Next];
                if (ChunkOfCell(At) == Goal)
                {
                    TArray<FIntPoint> Way;
                    for (FIntPoint Back = At; Back != From; Back = Came[Back]) Way.Insert(Back, 0);
                    Cells.Append(Way);
                    ++Found;
                    return true;
                }
                for (const FIntPoint Side : {FIntPoint(0, 1), FIntPoint(1, 0), FIntPoint(0, -1), FIntPoint(-1, 0)})
                {
                    if (Came.Contains(At + Side)) continue;
                    const auto Kind = Map.TryRuntimeEdge(At, At + Side);
                    if (!Kind || *Kind == EdgeKind::Wall || *Kind == EdgeKind::Window) continue;
                    Came.Add(At + Side, At);
                    Open.Add(At + Side);
                }
            }
            Finish(TEXT("found no way on"));
            return false;
        }

        bool EndLeg(UWorld& World, AFrontRoomsProceduralWorld& Map, double Now)
        {
            if (!Check(World, Map, FString::Printf(TEXT("leg%d"), Leg + 1))) return true;
            const FIntPoint Last = Legs[Leg].Cells.Last();
            Found = 0;
            Cell = 0;
            Fraction = 0.;
            if (++Leg < Legs.Num())
            {
                if (bFind) Legs[Leg].Cells = {Last};
                Begin(Legs[Leg].Name);
                return true;
            }
            if (bFind) Write();
            Begin(TEXT("check"));
            Go(EStep::Rest, Now, 1.);
            return true;
        }

        // For the pictures the player looks all around while the next floor is on its way.
        bool Turn(APlayerController& Player)
        {
            if (!bShots || Turns >= TurnFrames) return false;
            if (Turns == 0) TurnFrom = Player.GetControlRotation().Yaw;
            Player.SetControlRotation(FRotator(0., FRotator::NormalizeAxis(TurnFrom + 12. * ++Turns), 0.));
            return true;
        }

        bool Descend(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player,
            double Now, double Seconds)
        {
            // Shell-local metres: down both flights to the lower door, then through it into the next floor.
            static const TArray<StairPoint> Way = {{.70f, 0.f, 1.50f}, {.77f, -1.75f, 4.62f}, {0.f, -1.75f, 5.15f},
                {-.77f, -1.75f, 4.62f}, {-.77f, -3.5f, 1.40f}, {-.85f, -3.5f, .62f}, {0.f, -3.5f, .25f}, {0.f, -3.5f, -1.5f}};
            constexpr int32 AtDoor = 5;
            const auto* Stair = Map.GetWalkableStair();
            if (!Stair) return Finish(TEXT("lost the stair"));
            if (Map.GetOpeningFloor() == 2 && !bChanged)
            {
                bChanged = true;
                Measure(TEXT("stair: entered to floor changed"), (Now - EnteredAt) * 1000.);
            }
            const auto Reach = [](int32 To)
            {
                double Sum = 0.;
                for (int32 I = 1; I <= To; ++I) Sum += (Way[I] - Way[I - 1]).Length() * 100.;
                return Sum;
            };
            const bool bOpen = bChanged && Stair->FarDoorPassable();
            const double Door = Reach(AtDoor), End = Reach(Way.Num() - 1);
            Along = FMath::Min(Along + WalkCm * Seconds, bOpen ? End : Door);
            if (Along >= Door && DoorSince == 0.) DoorSince = Now;
            if (bOpen && !bThrough && DoorSince > 0.)
            {
                bThrough = true;
                Measure(TEXT("stair: wait at the lower door"), (Now - DoorSince) * 1000.);
            }
            StairPoint At = Way.Last();
            StairPoint Next = At;
            double Passed = 0.;
            for (int32 I = 1; I < Way.Num(); ++I)
            {
                const double Length = (Way[I] - Way[I - 1]).Length() * 100.;
                if (Along < Passed + Length)
                {
                    At = Way[I - 1] + (Way[I] - Way[I - 1]) * float((Along - Passed) / Length);
                    Next = Way[I];
                    break;
                }
                Passed += Length;
            }
            const FVector Feet = Stair->ToWorld(At);
            FVector Towards = Stair->ToWorld(Next) - Feet;
            Towards.Z = 0.;
            Place(Pawn, Player, Feet, Towards.IsNearlyZero() ? Pawn.GetActorForwardVector() : Towards, Seconds);
            if (bChanged) Turn(Player);
            if (Along >= End)
            {
                Begin(TEXT("below"));
                Go(EStep::Below, Now, 2.);
            }
            return true;
        }

        // The floor changes in the dark while the player stands in the lobby. Then on through its far door.
        bool Cross(UWorld& World, AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player,
            double Now, double Seconds)
        {
            constexpr double PastDoorCm = 240.;
            if (Map.GetOpeningFloor() == 1) return true;
            if (!bChanged)
            {
                bChanged = true;
                Measure(TEXT("lobby: entered to floor changed"), (Now - EnteredAt) * 1000.);
                EnteredAt = Now;
                LobbyFeet = Pawn.GetActorLocation();
                LobbyFeet.Z = Map.GetActorLocation().Z;
            }
            if (Turn(Player)) return true;
            AFrontRoomsStreamedDoor* Door = nullptr;
            for (TActorIterator<AFrontRoomsStreamedDoor> It(&World); It; ++It)
                if (It->GetOwner() == &Map && It->GetEdgeKey() == FFrontRoomsDoorEdgeKey{} && (!Door ||
                    FVector::DistSquared(It->GetActorLocation(), LobbyFeet) < FVector::DistSquared(Door->GetActorLocation(), LobbyFeet)))
                    Door = *It;
            if (!Door) return Finish(TEXT("lost the lobby door"));
            const FVector North = Map.GetActorForwardVector();
            if (!bThrough)
            {
                const FTransform Hinge = Door->GetActorTransform();
                for (const double Side : {1., -1.})
                    if (!Door->IsPassable())
                        Door->TryBodyOpen(Hinge.TransformPosition(FVector(50., Side * 40., 0.)),
                            Hinge.TransformVectorNoScale(FVector(0., -Side * 25., 0.)), .10f, false, 1.f);
                if (!Door->IsPassable()) return true;
                bThrough = true;
                Measure(TEXT("lobby: floor changed to far door open"), (Now - EnteredAt) * 1000.);
            }
            const double End = FVector::DotProduct(Door->GetActorLocation() - LobbyFeet, North) + PastDoorCm;
            Along = FMath::Min(Along + WalkCm * Seconds, End);
            Place(Pawn, Player, LobbyFeet + North * Along, North, Seconds);
            if (Along >= End)
            {
                Begin(TEXT("below"));
                Go(EStep::Below, Now, 2.);
            }
            return true;
        }

        // Lists what stands or weighs it, when asked to. That takes a long frame, which must not count for any other phase.
        bool Check(const UWorld& World, const AFrontRoomsProceduralWorld& Map, const FString& Name)
        {
            if (!bInventory && !bMemory) return true;
            if (!bListed)
            {
                Begin(TEXT("check"));
                bListed = bMemory ? Weigh(Map, Name) : Inventory(World, Map, Name);
                return false;
            }
            bListed = false;
            return true;
        }

        // What the program holds once the garbage is gone. The renderer and the driver let go of their share some frames later.
        bool Weigh(const AFrontRoomsProceduralWorld& Map, const FString& Name)
        {
            const double Now = FPlatformTime::Seconds();
            if (Settle == 0.)
            {
                if (Map.GetLoadedChunkCount() != 25) return false;
                Settle = Now + 4.;
                GEngine->ForceGarbageCollection(true);
            }
            if (Now < Settle) return false;
            Settle = 0.;
            const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
            FTextureMemoryStats Textures;
            RHIGetTextureMemoryStats(Textures);
            const int32 Objects = GUObjectArray.GetObjectArrayNumMinusAvailable();
            const FString Line = FString::Printf(TEXT("%d,%s,%.1f,%.1f,%d,%.1f"), Retries, *Name, Memory.UsedVirtual / 1048576.,
                Memory.UsedPhysical / 1048576., Objects, (Textures.StreamingMemorySize + Textures.NonStreamingMemorySize) / 1048576.);
            UE_LOG(LogFrontRoomsRoute, Display, TEXT("Route memory (round, place, private MB, physical MB, objects, textures MB): %s"), *Line);
            FFileHelper::SaveStringToFile(Line + TEXT("\n"), *(Out / TEXT("memory.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
                &IFileManager::Get(), FILEWRITE_Append);
            return true;
        }

        // Everything the streamed world placed, one sorted line per part, relative to the map.
        bool Inventory(const UWorld& World, const AFrontRoomsProceduralWorld& Map, const FString& Name)
        {
            const double Now = Clock();
            if (Settle == 0.) Settle = Now + 2.;
            if (Now < Settle || Map.GetLoadedChunkCount() != 25) return false;
            Settle = 0.;
            TArray<FString> Lines = ListFrontRoomsStreamedParts(World, Map.GetActorTransform(), [](const AActor& Owner)
            {
                return Owner.IsA<AFrontRoomsTitleCamera>() || Owner.IsA<AFrontRoomsRelayActor>();
            });
            // Lamps and wall sockets exist up to a certain distance from here.
            if (const auto* Player = World.GetFirstPlayerController(); Player && Player->PlayerCameraManager)
            {
                const FVector Eye = Map.GetActorTransform().InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation());
                Lines.Insert(FString::Printf(TEXT("player %.1f,%.1f,%.1f"), Eye.X, Eye.Y, Eye.Z), 0);
            }
            const FString Path = Out / FString::Printf(TEXT("inventory_%s.txt"), *Name);
            SaveText(Path, FString::Join(Lines, TEXT("\n")) + TEXT("\n"));
            UE_LOG(LogFrontRoomsRoute, Display, TEXT("Route inventory %s: %d parts, chunk %s, floor %d."), *Name, Lines.Num(),
                *Map.GetActiveChunk().ToString(), Map.GetOpeningFloor());
            return true;
        }

        bool Read(const FString& Path)
        {
            FString Text;
            TSharedPtr<FJsonObject> Root;
            const TArray<TSharedPtr<FJsonValue>>* Listed = nullptr;
            if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) ||
                !Root || !Root->TryGetArrayField(TEXT("legs"), Listed)) return false;
            for (const auto& Value : *Listed)
            {
                const auto& Item = *Value->AsObject();
                auto& Listing = Legs.AddDefaulted_GetRef();
                Listing.Name = Item.GetStringField(TEXT("name"));
                Listing.Speed = Item.GetNumberField(TEXT("speed"));
                for (const auto& Pair : Item.GetArrayField(TEXT("cells")))
                    Listing.Cells.Add({FMath::RoundToInt32(Pair->AsArray()[0]->AsNumber()), FMath::RoundToInt32(Pair->AsArray()[1]->AsNumber())});
                if (Listing.Cells.Num() < 2) return false;
            }
            return !Legs.IsEmpty();
        }

        void Write() const
        {
            FString Text = TEXT("{\"legs\": [");
            for (int32 Index = 0; Index < Legs.Num(); ++Index)
            {
                TArray<FString> Cells;
                for (const FIntPoint& At : Legs[Index].Cells) Cells.Add(FString::Printf(TEXT("[%d, %d]"), At.X, At.Y));
                Text += FString::Printf(TEXT("%s\n  {\"name\": \"%s\", \"speed\": %.0f, \"cells\": [%s]}"), Index ? TEXT(",") : TEXT(""),
                    *Legs[Index].Name, Legs[Index].Speed, *FString::Join(Cells, TEXT(", ")));
            }
            SaveText(Out / TEXT("route.json"), Text + TEXT("\n]}\n"));
        }

        bool Finish(const TCHAR* Problem)
        {
            const double TickMilliseconds = (FPlatformTime::Seconds() - StartSeconds) * 1000. / FMath::Max<uint64>(ClockTicks() - StartTicks, 1);
            FString Text = TEXT("frame,phase,ms,floor,chunk_x,chunk_y,loaded,x,y,z,ahead_cm,work_ms\n");
            for (int32 Index = 0; Index < Frames.Num(); ++Index)
            {
                const auto& Row = Frames[Index];
                Text += FString::Printf(TEXT("%d,%s,%.3f,%d,%d,%d,%d,%.0f,%.0f,%.0f,%.0f,%.3f\n"), Index, *Phases[Row.Phase], Row.Milliseconds,
                    Row.Floor, Row.Chunk.X, Row.Chunk.Y, Row.Loaded, Row.Feet.X, Row.Feet.Y, Row.Feet.Z, Row.Ahead,
                    Row.Work * TickMilliseconds);
            }
            SaveText(Out / TEXT("frames.csv"), Text);
            Text = FString::Printf(TEXT("result: %s\nframes: %d\nframes without a floor: %d\nroute steps closed: %d\n"),
                Problem ? Problem : TEXT("ok"), Frames.Num(), MissingFloor, BlockedEdges);
            for (const auto& Entry : Measures) Text += FString::Printf(TEXT("%s: %.1f ms\n"), *Entry.Key, Entry.Value);
            SaveText(Out / TEXT("summary.txt"), Text);
            if (Problem)
            {
                UE_LOG(LogFrontRoomsRoute, Error, TEXT("Route %s in step %d."), Problem, static_cast<int32>(Step));
            }
            else
            {
                UE_LOG(LogFrontRoomsRoute, Display, TEXT("Route finished: %d frames."), Frames.Num());
            }
#if CSV_PROFILER
            if (bProfiling) FCsvProfiler::Get()->EndCapture();
#endif
            // The engine has switched its automatic saving off, see r.ShaderPipelineCache.SaveAfterPSOsLogged.
            if (GEngine && FParse::Param(FCommandLine::Get(), TEXT("logpso"))) GEngine->Exec(nullptr, TEXT("r.ShaderPipelineCache.Save"));
            Step = EStep::Leave;
            Until = Clock() + 20.;
            return true;
        }

        bool Leave(double Now)
        {
#if CSV_PROFILER
            if (Now < Until && (FCsvProfiler::Get()->IsCapturing() || FCsvProfiler::Get()->IsEndCapturePending() ||
                FCsvProfiler::Get()->IsWritingFile())) return true;
#endif
            FPlatformMisc::RequestExit(false);
            return false;
        }

        FString Out;
        bool bFind = false, bInventory = false, bListed = false, bProfile = false, bProfiling = false, bShots = false, bSpaceDown = false;
        bool bInTime = false, bMemory = false;
        int32 Rounds = 1, Retries = 0;      // how often the player is caught and starts again, and how often that has been done
        EStep Step = EStep::Title;
        double StepLimit = 0., Until = 0., LastTick = 0., PressedAt = 0., Settle = 0., StartSeconds = 0.;
        uint64 StartTicks = 0, LastTicks = 0;
        TArray<FString> Phases;
        int32 CurrentPhase = 0, PhasesBegun = 0, PhaseFrames = 0;
        TArray<FRouteFrame> Frames;
        TArray<TPair<FString, double>> Measures;
        TArray<FRouteLeg> Legs;
        int32 Leg = 0, Cell = 0, Found = 0;
        double Fraction = 0., EnterAlong = 0., Ahead = -1.;
        int32 MissingFloor = 0, BlockedEdges = 0;
        FRouteReport Report;
        FrontRoomsCampaignFloorTestAccess::FFirstLowerFloor Stairs;
        FVector LobbyFeet = FVector::ZeroVector;
        double Along = 0., DoorSince = 0., EnteredAt = 0., TurnFrom = 0.;
        int32 Turns = 0;
        bool bStairs = false, bChanged = false, bThrough = false;
        const UWorld* CaughtWorld = nullptr;
    };

    FAutoConsoleCommand RouteCommand(TEXT("FrontRooms.StreamingRoute"),
        TEXT("Measure frame times along a fixed route given by -FrontRoomsRoute=, then quit."),
        FConsoleCommandDelegate::CreateLambda([]
        {
            const auto Route = MakeShared<FStreamingRoute>();
            if (!Route->Load())
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Route](float)
            {
                const bool bGoesOn = Route->Tick();
                Route->Shoot();
                return bGoesOn;
            }));
        }));
}

#endif
