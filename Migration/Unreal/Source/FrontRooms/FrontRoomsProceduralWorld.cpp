#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsPhoneCardPrint.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Scalability.h"
#include "Camera/PlayerCameraManager.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "../../../UnrealCore/FrontRoomsTitleStartStrip.hpp"
#include "FrontRoomsLostHelpComponent.h"

#include "../../../UnrealCore/FrontRoomsDesktopAirSlots.hpp"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsMapHash.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsModuleDressing.h"
#include "FrontRoomsOfficeDressingRuntime.h"
#include "FrontRoomsOfficePortal.h"
#include "FrontRoomsRenovation.h"
#include "FrontRoomsShellRelief.h"
#include "FrontRoomsWallEdges.h"
#include "FrontRoomsCeilingCells.h"
#include "FrontRoomsCarpetTuck.h"
#include "FrontRoomsDoorUse.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/BoxComponent.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsFurniturePileRuntime.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralStreaming.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayerAudio.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPhoneChargerShot.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsUnlockShot.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTracedLight.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

CSV_DEFINE_CATEGORY(FrStream, true);

namespace
{
    using frontrooms::migration::ChunkSnapshot;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::LocalIndex;
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::MapGenerator;
    using frontrooms::migration::MapHash;
    using frontrooms::migration::ZoneHeight;
    namespace reception_door = frontrooms::migration::reception_door;

    constexpr double CentimetersPerMeter = 100.0;
    constexpr double CellSize = MapConstants::CellSizeMeters * CentimetersPerMeter;
    constexpr double ChunkSize = MapConstants::ChunkSizeMeters * CentimetersPerMeter;
    constexpr int32 Cells = MapConstants::ChunkCells;
    constexpr int32 MaxChunkCoordinate = 100000000;


    UFrontRoomsStationTvComponent* GetStationTelevision(const AFrontRoomsProceduralWorld* Runtime)
    {
        const auto* Station = Runtime ? Runtime->GetOpeningStation() : nullptr;
        return Station ? Station->Television.Get() : nullptr;
    }

    // Assets/Scripts/FrontRoomsMap/FrontRoomsModuleUnits.cs, dimensions in cm.
    constexpr double FloorThickness = 20.0;
    constexpr double CeilingThickness = 16.0;
    constexpr double WallThickness = 16.0;
    constexpr double ArchTop = 220.0;
    constexpr double ArchHeader = 20.0;
    constexpr double DoorWidth = 100.0;
    constexpr double DoorTop = 210.0;
    constexpr double WindowWidth = 140.0;
    constexpr double WindowTop = 200.0;
    constexpr double WindowSill = 35.0;
    constexpr double SmallColumn = 60.0;
    constexpr double LargeColumn = 90.0;
    constexpr double BulkheadDepth = 35.0;

    const FIntPoint West(-1, 0);
    const FIntPoint South(0, -1);

    // Covers the set cells of a square chunk with rectangles, widest run first.
    TArray<FIntRect> MergeCells(TBitArray<> Set, int32 Side)
    {
        TArray<FIntRect> Areas;
        for (int32 Y = 0; Y < Side; ++Y)
            for (int32 X = 0; X < Side; ++X)
            {
                int32 East = X;
                while (East < Side && Set[Y * Side + East]) ++East;
                if (East == X) continue;
                const auto RowIsSet = [&](int32 Row)
                {
                    for (int32 At = X; At < East; ++At) if (!Set[Row * Side + At]) return false;
                    return true;
                };
                int32 North = Y;
                while (North < Side && RowIsSet(North)) Set.SetRange(North++ * Side + X, East - X, false);
                Areas.Emplace(X, Y, East, North);
                X = East - 1;
            }
        return Areas;
    }

    FVector CellPoint(double East, double North, double Up = 0.0)
    {
        // Same Unity (z, x, y) to UE (X, Y, Z) basis as the scene importer.
        return FVector(North * CellSize, East * CellSize, Up);
    }

    FIntPoint ChunkAt(const AActor& Map, FVector WorldLocation)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(WorldLocation);
        return FIntPoint(FMath::FloorToInt32(Local.Y / ChunkSize), FMath::FloorToInt32(Local.X / ChunkSize));
    }

    double Ceiling(ZoneHeight Height)
    {
        return MapConstants::CeilingMeters(Height) * CentimetersPerMeter;
    }

    void Box(TArray<FTransform>& Instances, const FVector& Center, const FVector& Size)
    {
        Instances.Emplace(FQuat::Identity, Center, Size / 100.0);
    }

    void ArchSpan(int32 Seed, GridCoord Cell, bool bNorthEdge, double& Width, double& Center)
    {
        // The non-overridden span in Unity FrontRoomsMapArch.Opening.
        const uint32 Hash = MapHash::Hash(Seed, Cell.x * 2 + (bNorthEdge ? 1 : 0), Cell.y, 97);
        const int32 SignedHash = static_cast<int32>(Hash <= MAX_int32 ? int64(Hash) : int64(Hash) - INT64_C(4294967296));
        const float WidthMeters = 1.1f + 0.7f * MapHash::Unit(Hash);
        const float MarginMeters = 0.2f + WidthMeters * 0.5f;
        const float Along = MapHash::Unit(MapHash::Hash(SignedHash, 3, 7, 11));
        Width = WidthMeters * CentimetersPerMeter;
        Center = (MarginMeters + (MapConstants::CellSizeMeters - MarginMeters - MarginMeters) * Along) * CentimetersPerMeter;
    }

    void BuildEdge(TArray<FTransform>& Instances, int32 Seed, GridCoord Cell, bool bNorthEdge,
        const FVector& Start, EdgeKind Kind, double Height, double DoorSpan = DoorWidth, double DoorHead = DoorTop,
        const frontrooms::migration::MapCarveArch* Arch = nullptr, double ArchRenderInset = 0.)
    {
        if (Kind == EdgeKind::Open) return;

        const FVector Along = bNorthEdge ? FVector::RightVector : FVector::ForwardVector;
        const FVector Across = bNorthEdge ? FVector::ForwardVector : FVector::RightVector;
        const auto Piece = [&](double From, double To, double Bottom, double Top)
        {
            if (To <= From || Top <= Bottom) return;
            const FVector Center = Start + Along * ((From + To) * 0.5) + FVector::UpVector * ((Bottom + Top) * 0.5);
            Box(Instances, Center, Along * (To - From) + Across * WallThickness + FVector::UpVector * (Top - Bottom));
        };

        if (Kind == EdgeKind::Wall)
        {
            Piece(0.0, CellSize, 0.0, Height);
            return;
        }

        // Frames and apertures are shell geometry. Ordinary movable door
        // leaves are separate actors; glass and station overrides remain separate.
        double Width = DoorSpan;
        double Center = CellSize * 0.5;
        double Top = DoorHead;
        double Sill = 0.0;
        switch (Kind)
        {
        case EdgeKind::Arch:
            if (Arch)
            {
                Width = Arch->width * CentimetersPerMeter;
                Center = Arch->center * CentimetersPerMeter;
            }
            else ArchSpan(Seed, Cell, bNorthEdge, Width, Center);
            Top = FMath::Min(ArchTop, Height - ArchHeader);
            break;
        case EdgeKind::Window:
            Width = WindowWidth;
            Top = WindowTop;
            Sill = WindowSill;
            break;
        case EdgeKind::Door:
            break;
        default:
            return;
        }

        const double Left = Center - Width * 0.5;
        const double Right = Center + Width * 0.5;
        Piece(0.0, Left - ArchRenderInset, 0.0, Height);
        Piece(Right + ArchRenderInset, CellSize, 0.0, Height);
        Piece(Left - ArchRenderInset, Right + ArchRenderInset, Top + ArchRenderInset, Height);
        Piece(Left, Right, 0.0, Sill);
    }

    enum class EShellSkin : uint8 { Lobby, Office, Station, Run };

    struct FSurfaceBatches
    {
        TArray<FTransform> Lobby;
        TArray<FTransform> Office;
        TArray<FTransform> Station;
        TArray<FTransform> Run;

        TArray<FTransform>& ForSkin(EShellSkin Skin)
        {
            if (Skin == EShellSkin::Run) return Run;
            if (Skin == EShellSkin::Station) return Station;
            return Skin == EShellSkin::Office ? Office : Lobby;
        }
    };

    void BuildThemedEdge(FSurfaceBatches& Batches, int32 Seed, GridCoord Cell, bool bNorthEdge,
        const FVector& Start, EdgeKind Kind, double Height, EShellSkin SkinA, EShellSkin SkinB, bool bEntry,
        const frontrooms::migration::MapCarveArch* Arch, double ArchRenderInset = 0., double DoorOpeningTop = DoorTop)
    {
        auto& SideA = Batches.ForSkin(SkinA);
        const int32 First = SideA.Num();
        BuildEdge(SideA, Seed, Cell, bNorthEdge, Start, Kind, Height,
            bEntry ? FFrontRoomsOpeningEntrance::Width : DoorWidth, bEntry ? FFrontRoomsOpeningEntrance::Head : DoorOpeningTop,
            Arch, ArchRenderInset);
        if (SkinA == SkinB) return;

        auto& SideB = Batches.ForSkin(SkinB);
        const FVector Across = bNorthEdge ? FVector::ForwardVector : FVector::RightVector;
        const FVector Offset = Across * (WallThickness * 0.25);
        for (int32 Index = First; Index < SideA.Num(); ++Index)
        {
            FTransform& FaceA = SideA[Index];
            FaceA.SetScale3D(FaceA.GetScale3D() - Across * (WallThickness / 200.0));
            FTransform FaceB = FaceA;
            FaceA.AddToTranslation(-Offset);
            FaceB.AddToTranslation(Offset);
            SideB.Add(FaceB);
        }
    }

    UMaterialInterface* FindSurface(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    void ShowPerimeter(UInstancedStaticMeshComponent* Component, bool bVisible, bool bSolid)
    {
        if (!Component) return;
        Component->SetVisibility(bVisible);
        const ECollisionEnabled::Type Collision = bVisible && bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
        if (Component->GetCollisionEnabled() != Collision) Component->SetCollisionEnabled(Collision);
    }
}

AFrontRoomsProceduralWorld::AFrontRoomsProceduralWorld()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ProceduralWorldOrigin"));
    SetRootComponent(SceneRoot);

    Reception = CreateDefaultSubobject<UFrontRoomsReceptionComponent>(TEXT("Reception"));
    Reception->OnUnlockCommitted.AddUObject(this, &AFrontRoomsProceduralWorld::SyncReceptionDoors);
    Reception->OnDoorKeyTaken.AddWeakLambda(this, [this] { CampaignRunStats.KeyTaken(); });
    Reception->OnPlanStored.AddUObject(this, &AFrontRoomsProceduralWorld::FileReadStationPlan);
    Reception->OnPlanDocumentClosed.AddWeakLambda(this, [this](bool bLockedSheet)
    {
        Phone->FileStationPlan(1, bLockedSheet);
    });
    Reception->OnCrackDoor.AddUObject(this, &AFrontRoomsProceduralWorld::CrackOpeningDoor);

    Phone = CreateDefaultSubobject<UFrontRoomsPlayerPhoneComponent>(TEXT("Phone"));
    Phone->OnDocked.AddUObject(this, &AFrontRoomsProceduralWorld::PhoneDockedLighting);
    Phone->OnUndocked.AddUObject(this, &AFrontRoomsProceduralWorld::PhoneUndockedLighting);
    Phone->OnDocked.AddUObject(this, &AFrontRoomsProceduralWorld::PhoneDockedRelayNoise);
    Phone->OnLowWarning.AddUObject(this, &AFrontRoomsProceduralWorld::PhoneLowRelayNoise);
    RelayLayer = CreateDefaultSubobject<UFrontRoomsRelayRuntimeComponent>(TEXT("Relay"));
    LostHelp = CreateDefaultSubobject<UFrontRoomsLostHelpComponent>(TEXT("LostHelp"));

    ExitInteraction = CreateDefaultSubobject<UFrontRoomsExitInteractionComponent>(TEXT("ExitInteraction"));
    ExitInteraction->OnLockChanged.AddUObject(this, &AFrontRoomsProceduralWorld::SyncExitDoor);
    ExitInteraction->OnStairKeyTaken.AddUObject(this, &AFrontRoomsProceduralWorld::PhoneStairKeyTaken);
    ExitInteraction->OnStairKeyAnnounced.AddWeakLambda(this, [this] { CampaignRunStats.KeyTaken(); });
    ExitInteraction->OnCrackDoor.AddUObject(this, &AFrontRoomsProceduralWorld::CrackOpeningDoor);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    ShellCube = Cube.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    GlowCard = Plane.Object;
}

void AFrontRoomsProceduralWorld::BeginPlay()
{
    Super::BeginPlay();
    BindRelay();
    if (!bPreparingTitleSlot && PrepareOpening()) RefreshAtWorldLocation(PlayerWorldLocation(GetPreviewSpawnWorldLocation()));
}

void AFrontRoomsProceduralWorld::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Opening) RefreshFrontRoomsStationPrints(Opening->Station);
    if (bHasActiveChunk) FrontRoomsSquareLamps::ApplyRenderLimits(bLoadedSquareLamps);
    if (GetWorld() && GetWorld()->IsPaused())
    {
        ResetBodyDoorStep();
        UpdatePausedWallpaper();
        // The settings sheet shows this room beside its rows, so the lamps and the air follow them while everything else stands still.
        if (!Chunks.IsEmpty() && NeedsLighting(LastFocus))
        {
            RefreshLighting(LastFocus);
            bRelitInPause = true;
        }
        else if (bRelitInPause) RefreshWallRows();     // the air and the walls need some more frames
        return;
    }
    bRelitInPause = false;
    const bool bResting = Stream && Stream->IsResting();
    if (bFollowPlayer && !bResting)
    {
        const TGuardValue<bool> InTick(StreamQueue().bInTick, true);
        const FVector Focus = PlayerWorldLocation(LastFocus);
        RefreshStream(WalkableStairStreamFocus(Focus), 1);
        APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
        if (Player && Player->GetPawn())
        {
            UpdateOpeningEntrance(Focus, DeltaSeconds);
            UpdateWalkableStair(*Player->GetPawn(), DeltaSeconds);
            TickOfficeTerminals(*Player);
            TickHall(*Player, DeltaSeconds);
            TickDesk(*Player, DeltaSeconds);
            UpdateStairwellAudio(*Player);
            if (Opening)
            {
                if (UFrontRoomsStationTvComponent* Tv = Opening->Station.Television.Get())
                {
                    Tv->SetStartLampsNorth(Opening->StartLampsNorth);
                    if (ExitInteraction->IsStairKeyTaken()) Tv->TakeKey();
                }
                auto& EntranceArt = Opening->Station.RoomTrim.GetEntranceDress();
                if (Opening->Floor == 1 && Opening->bTitleStartAreaReturned && EntranceArt.IsMounted())
                {
                    FVector Eye;
                    FRotator ViewRotation;
                    Player->GetPlayerViewPoint(Eye, ViewRotation);
                    EntranceArt.SelectDetail(Eye, 76.);
                    EntranceArt.TickLockedRattles(DeltaSeconds);
                }
            }
            if (RuntimeRunRooms)
            {
                const APawn& Pawn = *Player->GetPawn();
                if (const auto* Capsule = Pawn.FindComponentByClass<UCapsuleComponent>())
                    TickRunRoomAlarm(Pawn.GetActorLocation() - FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight());
            }
            TickPhoneRelayNoise(DeltaSeconds);
            TickRelay(*Player->GetPawn(), DeltaSeconds);
            TickRelayTraces(Player->GetPawn()->GetActorLocation(), DeltaSeconds);
            TickWallpaper(Player->GetPawn()->GetActorLocation(), DeltaSeconds);
            TrackPhoneLocation(Player->GetPawn()->GetActorLocation(), DeltaSeconds);
        }
    }
    if (auto* Card = Opening ? Opening->Station.ChargerCard.Get() : nullptr)
        FrontRoomsPhoneCardPrint::Follow(*Card, Opening->Station.ChargerCardLanguage);
    if (bLoadedAuthoredModules)
    {
        UpdateRelayWarningLights(DeltaSeconds);
        TickLampsNearRelay(DeltaSeconds);
        TArray<FrontRoomsProceduralLighting::FChunk*, TInlineAllocator<49>> LoadedLights;
        for (auto& Entry : Chunks)
        {
            auto& Lighting = Entry.Value.Lighting;
            if (Opening && !ActorHasTag(FName(TEXT("FrontRooms.TitleWarmLamps"))))
                for (auto& Fixture : Lighting.Fixtures)
                    Fixture.StartGain = Opening->StartLampGain(Fixture.StartGroup) * Opening->ExitLampGain(Fixture.Cell, Fixture.Range);
            LoadedLights.Add(&Lighting);
        }
        FrontRoomsProceduralLighting::TickLights(*this, *SceneRoot, PlayerWorldLocation(LastFocus),
            MakeArrayView(LoadedLights), Air, DirectLighting, WalkableExitShadowCell(), DeltaSeconds);
        ShowWarnLook(DeltaSeconds);
        if (Opening)
        {
            const auto ReadLamp = [this](FIntPoint Cell) -> FrontRoomsPlacardPhosphor::FSample
            {
                const auto Chunk = frontrooms::migration::MapGenerator::ChunkOf({Cell.X, Cell.Y});
                const auto* Loaded = Chunks.Find(FIntPoint(Chunk.x, Chunk.y));
                if (!Loaded) return {};
                const auto* Lamp = Loaded->Lighting.Fixtures.FindByPredicate([Cell](const auto& Fixture)
                {
                    return Fixture.Cell == Cell;
                });
                if (!Lamp) return {true, frontrooms::migration::ModuleLamp::Off, 0.f};
                return {true, Lamp->State.mode, Lamp->LampLevel()};
            };
            const bool bCalm = FrontRoomsProceduralLighting::GetReduceFlashing();
            const bool bCaught = IsRelayCaught();
            Opening->Station.PlacardGlow.Tick(ReadLamp, bCalm, bCaught, DeltaSeconds);
            Opening->Landing.Refresh(*this, [this](FIntPoint Cell) { return LoadedChunkSnapshot(Cell) != nullptr; });
            Opening->Landing.TickGlow(ReadLamp, bCalm, bCaught, DeltaSeconds);
        }
        RefreshWallRows();
        if (!bResting) RefreshWallDevices(false);
    }
    if (RuntimeRunRooms) AdvanceRunRoomAlarm(DeltaSeconds);
}

void AFrontRoomsProceduralWorld::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearChunks();
    ResetOpening();
    ResetWayfinding();
    Wallpaper.Reset();
    Super::EndPlay(EndPlayReason);
}

FVector AFrontRoomsProceduralWorld::RelayCrossingPoint(FIntPoint A, FIntPoint B, double* OutArchWidth) const
{
    const bool bNorth = A.X == B.X;
    if (A.X > B.X || A.Y > B.Y) Swap(A, B);
    double Along = CellSize * .5;
    if (TryRuntimeEdge(A, B).Get(EdgeKind::Wall) == EdgeKind::Arch)
    {
        frontrooms::migration::MapCarveArch Span;
        const auto* Carve = Opening ? Opening->ActiveCarve() : nullptr;
        double Width;
        if ((Carve && Carve->TryArch({A.X, A.Y}, {B.X, B.Y}, Span)) ||
            RunRoomArch({A.X, A.Y}, {B.X, B.Y}, Span))
        {
            Along = Span.center * CentimetersPerMeter;
            Width = Span.width * CentimetersPerMeter;
        }
        else ArchSpan(LoadedSeed, {A.X, A.Y}, bNorth, Width, Along);
        if (OutArchWidth) *OutArchWidth = Width;
    }
    const FVector Start = CellPoint(A.X + (bNorth ? 0 : 1), A.Y + (bNorth ? 1 : 0));
    return GetActorTransform().TransformPosition(Start + (bNorth ? FVector::RightVector : FVector::ForwardVector) * Along);
}

FVector AFrontRoomsProceduralWorld::GetPreviewSpawnWorldLocation() const
{
    if (TitleEntrance && GetOpeningFloor() == 1)
        return TitleEntrance->Eye + TitleEntrance->Parking - FVector::UpVector * 74.5;
    if (Opening)
    {
        const auto Door = Opening->Plan.layout.door;
        return GetActorTransform().TransformPosition(CellPoint(Door.x + 0.5, Door.y - 2.0, 105.0));
    }
    return GetActorTransform().TransformPosition(CellPoint(0.5, 0.5, 105.0));
}

FVector AFrontRoomsProceduralWorld::PlayerWorldLocation(FVector Fallback) const
{
    if (!bFollowPlayer || !GetWorld()) return Fallback;
    const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    return Pawn ? Pawn->GetActorLocation() : Fallback;
}

bool AFrontRoomsProceduralWorld::SetMapSeed(int32 InSeed)
{
    if (Seed == InSeed && bHasActiveChunk) return true;
    Seed = InSeed;
    if (!PrepareOpening()) return false;
    return RefreshAtWorldLocation(bHasActiveChunk && !Opening ? LastFocus : GetPreviewSpawnWorldLocation());
}

bool AFrontRoomsProceduralWorld::RefreshAtWorldLocation(FVector WorldLocation)
{
    return RefreshStream(WorldLocation, MAX_int32);
}

bool AFrontRoomsProceduralWorld::ContinueAt(FVector WorldLocation)
{
    if (!bFollowPlayer || !bHasActiveChunk || LoadedSeed != GetOpeningFloorSeed() || LoadedFloor != GetOpeningFloor()) return false;
    const FIntPoint Here = ChunkAt(*this, WorldLocation);
    for (int32 North = -1; North <= 1; ++North)
        for (int32 East = -1; East <= 1; ++East)
            if (!Chunks.Contains(Here + FIntPoint(East, North))) return false;
    LastFocus = WorldLocation;
    StreamQueue().Rest();
    RefreshLighting(WorldLocation);
    return true;
}

bool AFrontRoomsProceduralWorld::IsStreamSettled() const
{
    return bHasActiveChunk && ActiveChunk == ChunkAt(*this, LastFocus) && Chunks.Num() == FMath::Square(2 * LoadedRadius + 1) &&
        (!Stream || Stream->IsIdle());
}

bool AFrontRoomsProceduralWorld::RefreshStream(FVector WorldLocation, int32 ChunkBudget)
{
    if (!GetWorld() || !ShellCube || !EnsureModuleCatalog() || !PrepareOpening()) return false;

    const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
    const double East = Local.Y / ChunkSize;
    const double North = Local.X / ChunkSize;
    if (!FMath::IsFinite(East) || !FMath::IsFinite(North) ||
        FMath::Abs(East) > MaxChunkCoordinate || FMath::Abs(North) > MaxChunkCoordinate)
    {
        return false;
    }

    const FIntPoint Center(FMath::FloorToInt32(East), FMath::FloorToInt32(North));
    const int32 Radius = FMath::Clamp(ChunkRadius, 0, 3);
    const int32 CurrentRevision = FMath::Max(Revision, 0);
    const int32 CurrentTier = FMath::Max(Tier, 0);
    const int32 CurrentFloor = GetOpeningFloor();
    const int32 CurrentSeed = GetOpeningFloorSeed();
    const bool bRunRooms = WantsRunRooms();
    const bool bSquareLamps = FrontRoomsSquareLamps::Enabled();
    const bool bSameRules = bLoadedRunRooms == bRunRooms && LoadedSeed == CurrentSeed && LoadedFloor == CurrentFloor &&
        LoadedRevision == CurrentRevision && LoadedTier == CurrentTier &&
        bLoadedAuthoredModules == bUseAuthoredModules && bLoadedReceptionOpening == bUseReceptionOpening &&
        bLoadedFoil == bUseFoiledWindows && bLoadedSashPry == bSashPry && bLoadedSquareLamps == bSquareLamps;
    LastFocus = WorldLocation;
    const int32 Side = Radius * 2 + 1;
    const bool bSameMap = bHasActiveChunk && bSameRules && LoadedRadius == Radius;
    FStreamQueue& Queue = StreamQueue();
    if (bSameMap && ActiveChunk == Center && Chunks.Num() == Side * Side && Queue.IsIdle())
    {
        if (NeedsLighting(WorldLocation)) RefreshLighting(WorldLocation);
        return true;
    }

    FR_STREAM_TIMER(RefreshStream);
    const double Start = FPlatformTime::Seconds();
    // Foiled windows draw their turns while windows are put up, so those maps are still built whole. Run rooms draw theirs
    // while a chunk is planned, and chunks are planned in the same order either way.
    const bool bNextFloor = LoadedFloor != CurrentFloor && Opening && (Opening->Incoming || Opening->IncomingVestibule);
    const bool bSpread = bUseAuthoredModules && !bUseFoiledWindows && (bPreparingTitleSlot ||
        (Queue.bInTick && ChunkBudget != MAX_int32 && (bSameMap || bNextFloor)));
    if (!bSpread) Queue.Finish(WorldLocation);
    FFrontRoomsStreamSteps Steps("RefreshSurfaces");
    if (!bResolvedShellSurfaces)
    {
        if (!FloorSurface) FloorSurface = FindSurface(TEXT("L0_Carpet"));
        if (!WallSurface) WallSurface = FindSurface(TEXT("L0_Wallpaper"));
        if (!CeilingSurface) CeilingSurface = FindSurface(TEXT("L0_Ceiling"));
        OfficeFloorSurface = FindSurface(TEXT("Office_Carpet"));
        OfficeWallSurface = FindSurface(TEXT("Office_Wall"));
        OfficeCeilingSurface = FindSurface(TEXT("Office_Ceiling"));
        ColumnCoveSurface = FindSurface(TEXT("Cove_Base"));
        StationWallSurface = FindSurface(TEXT("Station_Wall"));
        StationFloorSurface = FindSurface(TEXT("Station_Floor"));
        StationCeilingSurface = FindSurface(TEXT("Station_Ceiling"));
        if (bUseAuthoredModules)
        {
            FrontRoomsRenovation::LoadArt();
            FrontRoomsWallEdges::LoadArt();
            FrontRoomsWallBasePieces::LoadArt();
            FrontRoomsCeilingCells::LoadArt();
            FrontRoomsCarpetTuck::LoadArt();
        }
        bResolvedShellSurfaces = true;
    }


    if (!bSameRules)
    {
        Steps.Next("RefreshClear");
        ClearChunks();
        if (LoadedSeed != CurrentSeed || LoadedFloor != CurrentFloor || bLoadedAuthoredModules != bUseAuthoredModules ||
            bLoadedReceptionOpening != bUseReceptionOpening || bLoadedRunRooms != bRunRooms)
        {
            DoorRest.Reset();
            WindowRest.Reset();
            ChunkGenerationTiers.Reset();
            SteadyLamps.Reset();
        }
    }
    LoadedSeed = CurrentSeed;
    LoadedFloor = CurrentFloor;
    LoadedRevision = CurrentRevision;
    LoadedTier = CurrentTier;
    bLoadedAuthoredModules = bUseAuthoredModules;
    bLoadedReceptionOpening = bUseReceptionOpening;
    bLoadedFoil = bUseFoiledWindows;
    bLoadedSquareLamps = bSquareLamps;
    FrontRoomsSquareLamps::ApplyRenderLimits(bSquareLamps);
    bLoadedSashPry = bSashPry;
    bLoadedRunRooms = bRunRooms;
    Steps.Next("RefreshGenerator");
    PrepareRunRooms(true);
    PrepareFoil();
    if (bSpread)
    {
        Steps.Stop();
        LoadedRadius = Radius;
        ActiveChunk = Center;
        bHasActiveChunk = true;
        if (!bNextFloor) Queue.Follow(WorldLocation, Start);
        else
        {
            Queue.StartFloor();
            if (Opening->IncomingVestibule) Queue.HurryFloor(); // the lobby's light comes back within a third of a second
        }
        return true;
    }
    MapGenerator& Generator = Queue.Generator();

    TSet<FIntPoint> Desired;
    TArray<FIntPoint> Missing;
    const int32 Budget = bSameMap ? ChunkBudget : MAX_int32;
    for (int32 Ring = 0; Ring <= Radius; ++Ring)
    {
        for (int32 NorthOffset = -Ring; NorthOffset <= Ring; ++NorthOffset)
        for (int32 EastOffset = -Ring; EastOffset <= Ring; ++EastOffset)
        {
            if (FMath::Max(FMath::Abs(EastOffset), FMath::Abs(NorthOffset)) != Ring) continue;
            const FIntPoint Coord(Center.X + EastOffset, Center.Y + NorthOffset);
            Desired.Add(Coord);
            if (!Chunks.Contains(Coord)) Missing.Add(Coord);
        }
    }

    TArray<FIntPoint> Retired;
    for (const auto& Entry : Chunks)
    {
        if (!Desired.Contains(Entry.Key)) Retired.Add(Entry.Key);
    }
    Steps.Next("RefreshRemove");
    for (const FIntPoint& Coord : Retired) RemoveChunk(Coord);
    Steps.Next("RefreshBuild");
    int32 Built = 0;
    for (const FIntPoint& Coord : Missing)
    {
        if (Built >= Budget) break;
        if (!BuildChunk(Coord, Generator))
        {
            RefreshPerimeters();
            RefreshDoors(&Generator);
            RefreshWindows(&Generator);
            return false;
        }
        ++Built;
    }
    Steps.Next("RefreshAround");
    RefreshAround(Generator, WorldLocation);

    LoadedRadius = Radius;
    ActiveChunk = Center;
    bHasActiveChunk = true;
    UE_LOG(LogTemp, Display, TEXT("FrontRooms procedural preview: seed %d revision %d tier %d, chunk %s, %d active (%d loaded, %d retired)"),
        LoadedSeed, LoadedRevision, LoadedTier, *ActiveChunk.ToString(), Chunks.Num(), Built, Retired.Num());
    return true;
}

void AFrontRoomsProceduralWorld::RefreshAround(MapGenerator& Generator, FVector WorldLocation)
{
    RefreshPerimeters();
    RefreshDoors(&Generator);
    RefreshWindows(&Generator);
    if (RuntimeRunRooms) SyncRunRoomArt();
    if (bLoadedAuthoredModules) RefreshLighting(WorldLocation);
}

bool AFrontRoomsProceduralWorld::BuildChunk(FIntPoint Coord, MapGenerator& Generator)
{
    FR_STREAM_TIMER(BuildChunk);
    FFrontRoomsStreamedChunk Built(Coord);
    Built.LiveTier = GetLiveTier();
    const FFrontRoomsStreamClock Whole;
    Built.Work = BuildChunkInSteps(Built, Generator, Whole);
    while (!Built.Work.Advance()) {}
    if (Built.bFailed)
    {
        RecordLostChunk(Coord, nullptr, false);
        StreamQueue().Discard(Coord, MoveTemp(Built.Shell));
        return false;
    }
    JoinChunk(Built);
    return true;
}

void AFrontRoomsProceduralWorld::JoinChunk(FFrontRoomsStreamedChunk& Built)
{
    RecordLostChunk(Built.Coord, Built.Shell.Snapshot.Get());
    Chunks.Add(Built.Coord, MoveTemp(Built.Shell));
    if (RuntimeRunRooms) SyncRunRoomRig();
}

// Everything the chunk contains is decided before the first pause. What follows only puts it up and must not ask
// anything that can change from one frame to the next.
FFrontRoomsStreamWork AFrontRoomsProceduralWorld::BuildChunkInSteps(FFrontRoomsStreamedChunk& Into, MapGenerator& Generator,
    const FFrontRoomsStreamClock& Clock)
{
    FFrontRoomsStreamSteps Steps("BuildPlan");
    using namespace frontrooms::migration;
    const FIntPoint Coord = Into.Coord;
    const GridCoord ChunkCoord{Coord.X, Coord.Y};
    const MapCarve* Carve = Opening ? Opening->ActiveCarve() : nullptr;
    const bool bPinned = Carve && Carve->IsPinned(ChunkCoord);
    const bool bExitChunk = Opening && Opening->Reservation.IsExitChunk(ChunkCoord);
    const int32 ChunkRevision = bPinned || bExitChunk ? 0 : LostChunkRevision(Coord, LoadedRevision);
    const int32* OriginalTier = ChunkGenerationTiers.Find(Coord);
    const int32 GenerationTier = OriginalTier ? *OriginalTier : Into.LiveTier;
    MeetRunChunk(ChunkCoord, GenerationTier);
    InstallRunBorders(Generator);
    const auto Planned = MakeShared<ChunkSnapshot>(Generator.Generate(ChunkCoord, ChunkRevision, GenerationTier));
    ChunkSnapshot& Data = *Planned;
    const GridCoord OriginalKeySite = Data.keySiteCell;
    RecordFoilZones(Data);
    if (Carve) Carve->Apply(Generator, Data);
    ApplyRunChunk(Generator, Data);

    const GridCoord Origin{Coord.X * Cells, Coord.Y * Cells};
    FSurfaceBatches Floors, Ceilings, Walls, WestWalls, SouthWalls, CasedArchBacking, WallCorners;
    TArray<FTransform> CasedArchCollision, CrossingCollision, CrossingCeilings;
    TArray<FTransform> ColumnCoves, OfficeBulkheads;
    const bool bFirstFloor = Opening && LoadedFloor == 1;
    const FloorStationPlan* LowerStation = Opening && Opening->FloorStation ? &*Opening->FloorStation : nullptr;
    const auto ActiveBands = LowerStation ? LowerStation->bands : std::optional<FloorBands>{};
    const auto StreamingLayout = Opening ? Opening->StreamingStationLayout() : TOptional<StartGroupLayout>{};
    const StartGroupLayout* Layout = StreamingLayout.GetPtrOrNull();
    const bool bStartAreaReturned = bFirstFloor && Opening->bTitleStartAreaReturned;
    const bool bBorrowedTitleStrip = bFirstFloor && TitleEntrance && !bStartAreaReturned;
    const CellRect BorrowedTitleStrip = bBorrowedTitleStrip ? Layout->strip : CellRect{};
    const auto IsTitleCell = [BorrowedTitleStrip](GridCoord Cell) { return BorrowedTitleStrip.Contains(Cell.x, Cell.y); };
    const auto IsReservedStrip = [Layout](GridCoord Cell) { return Layout && Layout->InStrip(Cell); };
    const auto StairPlan = Opening ? TOptional<StairFloorReservation>(Opening->Reservation) : TOptional<StairFloorReservation>{};
    const StairFloorReservation* Stairs = StairPlan.GetPtrOrNull();
    const auto InStairArea = [&](GridCoord Cell) { return Stairs && Stairs->IsReserved(Cell); };
    const auto InStation = [Layout](GridCoord Cell) { return Layout && Layout->InStation(Cell); };
    const auto IsMappedLightCell = [&](GridCoord Cell)
    {
        return !InStairArea(Cell) && !IsReservedStrip(Cell);
    };
    const auto IsReserved = [&](GridCoord Cell) { return InStation(Cell) || !IsMappedLightCell(Cell); };
    const auto SkinAt = [&](GridCoord Cell)
    {
        if (InStation(Cell)) return EShellSkin::Station;
        if (IsRunRoomCell(Cell)) return EShellSkin::Run;
        const bool bOffice = bLoadedAuthoredModules && !IsReservedStrip(Cell) &&
            Generator.ZoneOf(Cell).theme == ZoneTheme::Office;
        return bOffice ? EShellSkin::Office : EShellSkin::Lobby;
    };
    const auto HeightAt = [&](GridCoord Cell)
    {
        return IsReserved(Cell) ? ZoneHeight::Standard : Generator.HeightOf(Cell);
    };
    FFrontRoomsProceduralChunkShell& Chunk = Into.Shell;
    const CellRect StartArea = Opening ? Opening->StartLampArea() : CellRect{};
    const CellRect FixtureStart = !Stairs || !Stairs->startAreaCleared ? StartArea : CellRect{};
    // Unity tests a closed lattice segment against reserved cell rectangles, including their outer borders.
    const auto StructureTouchesReserved = [&](int X0, int Y0, int X1, int Y1)
    {
        const auto Touches = [&](CellRect R)
        {
            return R.w > 0 && R.h > 0 && X1 >= R.x && X0 <= R.x+R.w && Y1 >= R.y && Y0 <= R.y+R.h;
        };
        return Touches(FixtureStart) || (Stairs && Stairs->exit && Touches(Stairs->exit->area));
    };
    const bool bTransitionKit = !FParse::Param(FCommandLine::Get(), TEXT("transitionsOff")) && !FParse::Param(FCommandLine::Get(), TEXT("transitionKitsOff"));
    const auto EffectiveEdge = [&](GridCoord A, GridCoord B, EdgeKind Kind)
    {
        if (InStairArea(A) || InStairArea(B)) return Stairs->EffectiveEdge(A, B, Kind);
        if (IsTitleCell(A) || IsTitleCell(B))
            return frontrooms::title_start_strip::Edge(BorrowedTitleStrip, A, B, Kind).kind;
        if (bFirstFloor && Opening->Entry == FFrontRoomsDoorEdgeKey{FIntPoint(A.x, A.y), A.x == B.x})
            return bStartAreaReturned ? EdgeKind::Wall : EdgeKind::Door;
        const bool bStripA = IsReservedStrip(A), bStripB = IsReservedStrip(B);
        if (bStripA || bStripB) return bStripA == bStripB ? EdgeKind::Open : EdgeKind::Wall;
        return Kind;
    };
    // Corner joins sample the edge owned by the canonical cell, even across the streaming perimeter.
    TMap<FIntPoint, ChunkSnapshot> AdjacentSnapshots;
    const auto EdgeAt = [&](GridCoord A, GridCoord B)
    {
        if (A.x > B.x || A.y > B.y) Swap(A, B);
        const GridCoord Owner = MapGenerator::ChunkOf(A);
        const FIntPoint OwnerKey(Owner.x, Owner.y);
        const ChunkSnapshot* Source = &Data;
        if (Owner != ChunkCoord)
        {
            Source = LoadedChunkSnapshot(FIntPoint(A.x, A.y));
            if (!Source && Stream) Source = Stream->FindPlan(OwnerKey);
            if (!Source) Source = AdjacentSnapshots.Find(OwnerKey);
            if (!Source)
            {
                const bool bFixed = (Carve && Carve->IsPinned(Owner)) || (Stairs && Stairs->IsExitChunk(Owner));
                const int32 Revision = bFixed ? 0 : LostChunkRevision(OwnerKey, LoadedRevision);
                const int32 Tier = ChunkGenerationTiers.FindOrAdd(OwnerKey, Into.LiveTier);
                MeetRunChunk(Owner, Tier);
                InstallRunBorders(Generator);
                ChunkSnapshot Neighbor = Generator.Generate(Owner, Revision, Tier);
                if (Carve) Carve->Apply(Generator, Neighbor);
                ApplyRunChunk(Generator, Neighbor);
                Source = &AdjacentSnapshots.Add(OwnerKey, MoveTemp(Neighbor));
            }
        }
        const GridCoord Corner = MapGenerator::Cell(Owner, 0, 0);
        const int32 I = LocalIndex(A.x - Corner.x, A.y - Corner.y);
        return EffectiveEdge(A, B, A.x == B.x ? Source->north[I] : Source->east[I]);
    };
    const auto ThemeAt = [&](GridCoord Cell) { return Generator.ZoneOf(Cell).theme; };
    const auto SpecialAt = [&](GridCoord Cell) { return TransitionExcluded(Cell) || IsRunRoomCell(Cell); };
    const FrontRoomsOfficeWallBase::FTopology Topology{EdgeAt, ThemeAt, SpecialAt};
    const bool bOfficeBase = bLoadedAuthoredModules && bTransitionKit;
    FrontRoomsOfficeWallBase::FBuilder WallBase(Origin, FParse::Param(FCommandLine::Get(), TEXT("transitionReduced")));
    // The lobby has no skirting. Its walls are walked in the same way, with the two themes changed over, for the carpet's edge.
    const auto OtherTheme = [&](GridCoord Cell) { return ThemeAt(Cell) == ZoneTheme::Level0 ? ZoneTheme::Office : ZoneTheme::Level0; };
    const FrontRoomsOfficeWallBase::FTopology CarpetTopology{EdgeAt, OtherTheme, SpecialAt};
    FrontRoomsOfficeWallBase::FBuilder CarpetEdge(Origin);
    WallBase.bCapAtRenovatedArch = CarpetEdge.bCapAtRenovatedArch = true;
    FrontRoomsOfficePortal::FBuilder Portal(Origin);
    const auto CeilingMetres = [&](GridCoord Cell) { return float(Ceiling(HeightAt(Cell)) * .01); };
    const auto ArchOpening = [&](GridCoord A, bool bNorth)
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        double Width = 0., Centre = 0.;
        MapCarveArch Span;
        if ((Carve && Carve->TryArch(A, B, Span)) || RunRoomArch(A, B, Span))
        {
            Width = Span.width * CentimetersPerMeter;
            Centre = Span.center * CentimetersPerMeter;
        }
        else ArchSpan(LoadedSeed, A, bNorth, Width, Centre);
        return FrontRoomsRenovation::FSpan{float((Centre - Width * .5) * .01), float((Centre + Width * .5) * .01)};
    };
    FrontRoomsRenovation::FBuilder Renovation({Data, Generator, Topology, CeilingMetres, ArchOpening, IsReserved},
        FParse::Param(FCommandLine::Get(), TEXT("transitionReduced")));
    const auto PaperAt = [&](GridCoord Cell)
    {
        return IsTitleCell(Cell) || IsReservedStrip(Cell) || InStairArea(Cell) ? int32(INDEX_NONE) : int32(SkinAt(Cell));
    };
    const auto CeilingCm = [&](GridCoord Cell) { return Ceiling(HeightAt(Cell)); };
    const FrontRoomsWallCorners::FTopology CornerTopology{EdgeAt, PaperAt, CeilingCm, SpecialAt, int32(EShellSkin::Office)};
    FrontRoomsShellRelief::FBuilder Relief;
    // What the detail asks the map has to stay within what the plain shell asks: EdgeAt settles the difficulty of a chunk it meets first.
    const bool bShellDetail = bLoadedAuthoredModules && FrontRoomsShellMeshAsset::IsDetailed();
    FrontRoomsWallEdges::FBuilder WallEdges(LoadedSeed, EdgeAt);
    // Where the worn edges take the place of a box, it stays for collision and what is drawn keeps out of the edge.
    FSurfaceBatches EdgeBacking;
    TArray<FTransform> EdgeCollision;
    TArray<FrontRoomsWallBasePieces::FRun> ColumnBases;
    const bool bCeilingTiles = bLoadedAuthoredModules && FrontRoomsCeilingCells::IsEnabled() && FrontRoomsCeilingCells::Load(0);
    TArray<FTransform> CeilingCells[UE_ARRAY_COUNT(FrontRoomsCeilingCells::Surfaces)][FrontRoomsCeilingCells::Variants], CeilingCollision;
    const auto AddEdge = [&](FSurfaceBatches& Batches, GridCoord A, bool bNorth, const FVector& At, EdgeKind Kind,
                             FrontRoomsWallRows::FCell* RowCell = nullptr)
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        const FFrontRoomsDoorEdgeKey Key{FIntPoint(A.x, A.y), bNorth};
        const bool bEntry = bFirstFloor && !bStartAreaReturned && Opening->Entry == Key;
        const auto BorrowedEdge = frontrooms::title_start_strip::Edge(BorrowedTitleStrip, A, B, Kind);
        if ((IsTitleCell(A) || IsTitleCell(B)) && !BorrowedEdge.outside) return;
        const bool bStripWall = BorrowedEdge.outside.has_value();
        const EShellSkin SkinA = SkinAt(bStripWall ? *BorrowedEdge.outside : A);
        const EShellSkin SkinB = SkinAt(bStripWall ? *BorrowedEdge.outside : B);
        MapCarveArch Span;
        const bool bHasArch = Kind == EdgeKind::Arch &&
            ((Carve && Carve->TryArch(A, B, Span)) || RunRoomArch(A, B, Span));
        const EdgeKind RawKind = Kind;
        Kind = EffectiveEdge(A, B, RawKind);

        const double Height = bStripWall ? Ceiling(HeightAt(*BorrowedEdge.outside)) :
            bEntry ? Ceiling(ZoneHeight::Standard) : FMath::Max(Ceiling(HeightAt(A)), Ceiling(HeightAt(B)));
        const double DoorHead = Kind == EdgeKind::Door && Reception->IsReceptionDoor(Key)
            ? reception_door::OpeningTopCm(float(Ceiling(Generator.ZoneOf(A).height)), float(Ceiling(Generator.ZoneOf(B).height)))
            : DoorTop;
        const bool bCanonical = &Batches == &Walls;
        if (bCanonical && bLoadedRunRooms)
        {
            MeetRunZone(Generator.ZoneOf(B).id, Into.LiveTier);
            if (Kind == EdgeKind::Window) PlanRunWindowFoil(Key);
        }
        const bool bTransition = bOfficeBase && bCanonical && !bStripWall;
        const bool bRenovated = bTransition &&
            FrontRoomsOfficeWallBase::IsRenovatedBorder(LoadedSeed, A, B, RawKind, Topology);
        frontrooms::wallfixture::Aperture OpeningSpan;
        if (Kind == EdgeKind::Arch && bCanonical && bLoadedAuthoredModules)
        {
            double Width = Span.width * CentimetersPerMeter, Centre = Span.center * CentimetersPerMeter;
            if (!bHasArch) ArchSpan(LoadedSeed, A, bNorth, Width, Centre);
            OpeningSpan = {float((Centre-Width*.5)*.01),float((Centre+Width*.5)*.01),
                0.f,float(FMath::Min(ArchTop, Height-ArchHeader)*.01)};
        }
        else if (Kind == EdgeKind::Door) OpeningSpan = {1.f,2.f,0.f,float(DoorHead*.01)};
        else if (Kind == EdgeKind::Window) OpeningSpan = {.8f,2.2f,.35f,2.f};

        if (bTransition && Kind == EdgeKind::Open)
            Portal.AddEdge(A, bNorth, float(Height * .01), bRenovated, Topology, WallBase);
        const bool bCasedArch = bTransition && Kind == EdgeKind::Arch &&
            Portal.AddCasedArch(A, bNorth, OpeningSpan.from, OpeningSpan.to, OpeningSpan.top, bRenovated, Topology);
        if (bCasedArch)
        {
            BuildEdge(CasedArchCollision, LoadedSeed, A, bNorth, At, Kind, Height,
                DoorWidth, DoorTop, bHasArch ? &Span : nullptr);
            BuildThemedEdge(CasedArchBacking, LoadedSeed, A, bNorth, At, Kind, Height, SkinA, SkinB, bEntry,
                bHasArch ? &Span : nullptr, FrontRoomsOfficePortal::FBuilder::CasedArchBackingInsetCm);
        }
        else if (Kind == EdgeKind::Arch && bCanonical && !bRenovated && OpeningSpan.to > 0.f && bShellDetail &&
            !(bTransition && Renovation.CoversWall(A, bNorth)) && WallEdges.AddArch(A, At, bNorth, OpeningSpan.from * 100., OpeningSpan.to * 100., OpeningSpan.top * 100., PaperAt(A), PaperAt(B)))
        {
            BuildEdge(EdgeCollision, LoadedSeed, A, bNorth, At, Kind, Height, DoorWidth, DoorTop, bHasArch ? &Span : nullptr);
            BuildThemedEdge(EdgeBacking, LoadedSeed, A, bNorth, At, Kind, Height, SkinA, SkinB, bEntry,
                bHasArch ? &Span : nullptr, FrontRoomsWallEdgeMesh::NotchCm);
        }
        else
            BuildThemedEdge(Batches, LoadedSeed, A, bNorth, At, Kind, Height, SkinA, SkinB, bEntry,
                bHasArch ? &Span : nullptr, 0., DoorHead);
        if (Kind == EdgeKind::Arch && !bCasedArch && !bRenovated && OpeningSpan.to > 0.f)
            Relief.AddArch(At, bNorth, OpeningSpan.from * 100., OpeningSpan.to * 100., OpeningSpan.top * 100., int32(SkinA), int32(SkinB));
        if (bLoadedAuthoredModules && bCanonical && Kind != EdgeKind::Open)
        {
            if (bTransition)
            {
                WallBase.AddEdge(A, bNorth, Kind, (OpeningSpan.from + OpeningSpan.to) * .5f,
                    OpeningSpan.to - OpeningSpan.from, bRenovated, Topology);
                const auto IsDry = [&](GridCoord Room) { return ThemeAt(Room) == ZoneTheme::Level0 || ThemeAt(Room) == ZoneTheme::Office; };
                if (bShellDetail && IsDry(A) && IsDry(B))
                    CarpetEdge.AddEdge(A, bNorth, Kind, (OpeningSpan.from + OpeningSpan.to) * .5f,
                        OpeningSpan.to - OpeningSpan.from, bRenovated, CarpetTopology);
                Renovation.AddWall({A, bNorth, Kind, {OpeningSpan.from, OpeningSpan.to}, OpeningSpan.top, OpeningSpan.bottom, float(Height * .01)});
            }
            frontrooms::wallfixture::AppendFaces(Chunk.WallDevices.Faces,Data,Generator,A,bNorth,Kind,OpeningSpan,
                FixtureStart,bTransitionKit,[&](GridCoord Cell) { return Stairs && Stairs->IsExit(Cell); });
        }
        if (RowCell)
        {
            using FrontRoomsWallRows::EEdge;
            EEdge& Encoded = bNorth ? RowCell->NorthKind : RowCell->EastKind;
            auto& SpanRecord = bNorth ? RowCell->North : RowCell->East;
            constexpr double Metres = 1.0 / CentimetersPerMeter;
            switch (Kind)
            {
            case EdgeKind::Open:
                Encoded = EEdge::Open;
                if (!InStation(A) && !InStation(B) && SkinAt(A) != SkinAt(B))
                {
                    Encoded = EEdge::Opening;
                    SpanRecord = {.12f, 2.88f, static_cast<float>(
                        FMath::Min(Ceiling(HeightAt(A)), Ceiling(HeightAt(B))) * Metres - .35), 0.f, .10f};
                }
                break;
            case EdgeKind::Arch:
            {
                double Width = Span.width * CentimetersPerMeter;
                double Center = Span.center * CentimetersPerMeter;
                if (!bHasArch) ArchSpan(LoadedSeed, A, bNorth, Width, Center);
                Encoded = Width > 5.0 ? EEdge::Opening : EEdge::Wall;
                SpanRecord = {static_cast<float>((Center - Width * .5) * Metres),
                    static_cast<float>((Center + Width * .5) * Metres),
                    static_cast<float>(FMath::Min(ArchTop, Height - ArchHeader) * Metres), 0.f, .08f};
                break;
            }
            case EdgeKind::Door:
                Encoded = EEdge::Door;
                SpanRecord = {1.f, 2.f, float(DoorHead*.01), 0.f, .10f};
                break;
            case EdgeKind::Window:
                Encoded = EEdge::Opening;
                SpanRecord = {.8f, 2.2f, 2.f, .35f, .10f};
                break;
            default:
                Encoded = EEdge::Wall;
                break;
            }
        }
        if (Kind == EdgeKind::Door && !bEntry) Chunk.DoorEdges.Add(Key);
        if (Kind == EdgeKind::Window) Chunk.WindowEdges.Add(Key);
    };

    Steps.Next("BuildEdges");
    for (int32 Y = 0; Y < Cells; ++Y)
    for (int32 X = 0; X < Cells; ++X)
    {
        const int32 Index = LocalIndex(X, Y);
        const GridCoord Cell{Origin.x + X, Origin.y + Y};
        Data.height[Index] = HeightAt(Cell);
        const double Height = Ceiling(Data.height[Index]);
        FrontRoomsWallRows::FCell* RowCell = nullptr;
        if (bLoadedAuthoredModules && IsMappedLightCell(Cell))
        {
            Chunk.Lighting.AirCells.Add({FIntPoint(Cell.x, Cell.y), static_cast<float>(Height)});
            RowCell = &Chunk.WallRowCells.AddDefaulted_GetRef();
            RowCell->X = Cell.x;
            RowCell->Y = Cell.y;
            RowCell->Built = 1;
            RowCell->Theme = static_cast<uint8>(Generator.ZoneOf(Cell).theme);
        }
        const EShellSkin Skin = SkinAt(Cell);
        // A band's lamp is dealt too, before its mode: a decayed lamp leaves no other beside it.
        if (auto* Dealer = LampDealer(); Dealer && !InStairArea(Cell) && !IsTitleCell(Cell))
            Dealer->Deal(LoadedSeed, Cell, Data.tier, Data.lamp[Index]);
        const auto RetiredLamp = RetiredLampFor(Cell, Data.revision);
        if (RetiredLamp != ModuleLamp::Auto) Data.lamp[Index] = RetiredLamp;
        if (LowerStation)
        {
            const auto Strength = static_cast<FloorBandStrength>(Opening->LowerStationData->FloorBandStrength);
            const ModuleLamp BandMode = LowerStation->BandLampAt(LoadedSeed, Cell, *Stairs, Strength, Rules.bSteadyLamps);
            if (BandMode != ModuleLamp::Auto) Data.lamp[Index] = BandMode;
        }
        if (Rules.bSteadyLamps && Stairs && Stairs->exit && lamps::HeldAtExit(Cell, Stairs->exit->front) &&
            Data.lamp[Index] != ModuleLamp::Off) Data.lamp[Index] = ModuleLamp::Steady;
        if (InStairArea(Cell) || IsTitleCell(Cell)) Data.lamp[Index] = ModuleLamp::Off;
        else
        {
            const bool bCrossing = bOfficeBase && Renovation.AddCell(Cell, float(Height * .01));
            Box(bCrossing ? CrossingCollision : Floors.ForSkin(Skin),
                CellPoint(X + 0.5, Y + 0.5, -FloorThickness * 0.5), FVector(CellSize, CellSize, FloorThickness));
            const bool bTiles = bCeilingTiles && !bCrossing && int32(Skin) < UE_ARRAY_COUNT(FrontRoomsCeilingCells::Surfaces);
            Box(bCrossing ? CrossingCollision : bTiles ? CeilingCollision : Ceilings.ForSkin(Skin),
                CellPoint(X + 0.5, Y + 0.5, Height + CeilingThickness * 0.5), FVector(CellSize, CellSize, CeilingThickness));
            if (bTiles)
            {
                int32 Variant;
                const FTransform Pose = FrontRoomsCeilingCells::Place(LoadedSeed, {Cell.x, Cell.y}, CellPoint(X + .5, Y + .5, Height), Variant);
                CeilingCells[int32(Skin)][Variant].Add(Pose);
            }
            if (bCrossing) CrossingCeilings.Add(CrossingCollision.Last());
        }
        AddEdge(Walls, Cell, false, CellPoint(X + 1, Y), Data.east[Index], RowCell);
        AddEdge(Walls, Cell, true, CellPoint(X, Y + 1), Data.north[Index], RowCell);
        if (X == 0) AddEdge(WestWalls, {Cell.x - 1, Cell.y}, false, CellPoint(0, Y), Data.west[Y]);
        if (Y == 0) AddEdge(SouthWalls, {Cell.x, Cell.y - 1}, true, CellPoint(X, 0), Data.south[X]);

        const int32 Vertex = X + Y * (Cells + 1);
        const bool bSolidColumn = Data.pillar[Vertex] && !IsReserved(Cell) &&
            !StructureTouchesReserved(Cell.x, Cell.y, Cell.x, Cell.y);
        if (bOfficeBase) Portal.AddCorner(Cell, Topology, CeilingMetres, WallBase, bSolidColumn);
        if (!bSolidColumn)
        {
            const auto Posts = FrontRoomsWallCorners::Close(Cell, CornerTopology);
            // Where a new finish lies on the walls, it was cut to the plain boxes.
            if (!bShellDetail || Posts.IsEmpty() || (bOfficeBase && Renovation.CoversPost(Cell)) || !WallEdges.AddPost(Cell, CellPoint(X, Y), Posts))
                for (const auto& Post : Posts)
                    Box(WallCorners.ForSkin(EShellSkin(Post.Paper)), CellPoint(X, Y) + Post.Centre, Post.Size);
            Relief.AddCorner(CellPoint(X, Y), Posts);
        }
        if (bSolidColumn)
        {
            const uint8 Style = Data.pillarStyle[Vertex];
            const double Width = (Style & ChunkSnapshot::ColumnLarge) ? LargeColumn : SmallColumn;
            const FVector Middle = CellPoint(X, Y, Height * .5);
            if (bShellDetail && WallEdges.AddColumn(Cell, CellPoint(X, Y), Width, Height, int32(Skin)))
            {
                constexpr double Notches = 2. * FrontRoomsWallEdgeMesh::NotchCm;
                Box(EdgeCollision, Middle, FVector(Width, Width, Height));
                Box(EdgeBacking.ForSkin(Skin), Middle, FVector(Width, Width - Notches, Height));
                Box(EdgeBacking.ForSkin(Skin), Middle, FVector(Width - Notches, Width, Height));
            }
            else Box(Walls.ForSkin(Skin), Middle, FVector(Width, Width, Height));
            Relief.AddColumn(CellPoint(X, Y), Width, Height, int32(Skin));
            if (bLoadedAuthoredModules)
            {
                Box(ColumnCoves, CellPoint(X,Y,5.), FVector(Width+1.2,Width+1.2,10.));
                const FVector Foot = CellPoint(X, Y);
                for (const FVector& Out : {FVector::ForwardVector, FVector::RightVector, FVector::BackwardVector, FVector::LeftVector})
                {
                    const FVector Side = FVector::CrossProduct(FVector::UpVector, Out);
                    ColumnBases.Add({Foot + (Out - Side) * (Width * .5), Foot + (Out + Side) * (Width * .5), Out, true, true});
                }
            }
            if (Generator.ZoneOf(Cell).theme == ZoneTheme::Office)
            {
                const double Span = CellSize*2. - Width;
                const double BeamZ = Height - BulkheadDepth*.5;
                if ((Style & ChunkSnapshot::ColumnBeamEast) && !StructureTouchesReserved(Cell.x,Cell.y,Cell.x+2,Cell.y))
                    Box(OfficeBulkheads,CellPoint(X+1,Y,BeamZ),FVector(Width,Span,BulkheadDepth));
                if ((Style & ChunkSnapshot::ColumnBeamNorth) && !StructureTouchesReserved(Cell.x,Cell.y,Cell.x,Cell.y+2))
                    Box(OfficeBulkheads,CellPoint(X,Y+1,BeamZ),FVector(Span,Width,BulkheadDepth));
            }
        }
    }

    // Chunks planned after this one read its edges here.
    Chunk.Snapshot = Planned;
    ChunkGenerationTiers.FindOrAdd(Coord, GenerationTier);
    RecordLostChunk(Coord, &Data, false);
    co_await Clock.Stop(Steps);

    Steps.Next("BuildShell");
    const FVector Offset = CellPoint(Origin.x, Origin.y);
    using FPerimeter = TArray<TObjectPtr<UInstancedStaticMeshComponent>>;
    struct FShellPart
    {
        const TArray<FTransform>* Instances;
        UMaterialInterface* Material;
        FPerimeter* Perimeter;
        bool bStation;
        bool bCollides;
        const TCHAR* Tag = nullptr;
    };
    TArray<FShellPart, TInlineAllocator<32>> ShellParts;
    TArray<TStrongObjectPtr<UMaterialInterface>, TInlineAllocator<6>> RunSurfaces;  // nothing else holds them until they are on a part
    const auto AddBatches = [&](const FSurfaceBatches& Batches, UMaterialInterface* Lobby, UMaterialInterface* Office,
                                UMaterialInterface* Station, const TCHAR* Run, FPerimeter* Perimeter = nullptr, bool bCollides = true,
                                const TCHAR* Tag = nullptr)
    {
        UMaterialInterface* RunSurface = Batches.Run.IsEmpty() ? nullptr : FindSurface(Run);
        if (RunSurface) RunSurfaces.Emplace(RunSurface);
        ShellParts.Add({&Batches.Lobby, Lobby, Perimeter, false, bCollides, Tag});
        ShellParts.Add({&Batches.Office, Office ? Office : Lobby, Perimeter, false, bCollides, Tag});
        ShellParts.Add({&Batches.Station, Station ? Station : Lobby, Perimeter, true, bCollides, Tag});
        ShellParts.Add({&Batches.Run, RunSurface ? RunSurface : Lobby, Perimeter, false, bCollides, Tag});
    };
    AddBatches(Floors, FloorSurface, OfficeFloorSurface, StationFloorSurface, TEXT("Run_Floor"));
    AddBatches(Ceilings, CeilingSurface, OfficeCeilingSurface, StationCeilingSurface, TEXT("Run_Ceiling"));
    AddBatches(Walls, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"));
    AddBatches(WestWalls, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"), &Chunk.WestPerimeter);
    AddBatches(SouthWalls, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"), &Chunk.SouthPerimeter);
    if (!CasedArchCollision.IsEmpty())
        AddBatches(CasedArchBacking, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"), nullptr, false);
    AddBatches(WallCorners, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"), nullptr, false, TEXT("FrontRooms.WallCorner"));
    AddBatches(EdgeBacking, WallSurface, OfficeWallSurface, StationWallSurface, TEXT("Run_Wall"), nullptr, false, TEXT("FrontRooms.WallEdge.Backing"));
    // The floor and ceiling of a renovated crossing are drawn in pieces and collide as whole boxes.
    using FrontRoomsRenovation::ESlab;
    for (const ESlab Slab : {ESlab::Carpet, ESlab::Bare, ESlab::Ceiling, ESlab::NewCeiling})
    {
        const TArray<FTransform>& Pieces = Renovation.Slabs(Slab);
        ShellParts.Add({&Pieces, Slab == ESlab::Carpet ? FloorSurface.Get() : Slab == ESlab::Ceiling ? CeilingSurface.Get() :
            Pieces.IsEmpty() ? nullptr : FrontRoomsRenovation::SlabSurface(Slab), nullptr, false, false});
    }
    for (const FShellPart& Part : ShellParts)
    {
        if (Part.Instances->IsEmpty()) continue;
        // An outer wall with a chunk behind it is not needed before that one leaves, see RefreshPerimeters.
        const bool bBehind = Part.Perimeter && Stream && Stream->IsWanted(Coord + (Part.Perimeter == &Chunk.WestPerimeter ? West : South));
        UInstancedStaticMeshComponent* Component = AddShellPart(Offset, *Part.Instances, Part.Material, Part.bCollides && !bBehind);
        if (!Component)
        {
            Into.bFailed = true;
            co_return;
        }
        if (bBehind)
        {
            Component->SetVisibility(false);
            Component->SetCollisionResponseToChannels(FCollisionResponseContainer::GetDefaultResponseContainer());  // of BlockAll
        }
        if (Part.bStation) Component->SetLightingChannels(true, false, true);
        if (Part.Tag) Component->ComponentTags.Add(Part.Tag);
        Chunk.Components.Add(Component);
        if (Part.Perimeter) Part.Perimeter->Add(Component);
        co_await Clock.Pause(Steps);
    }
    for (int32 Index = 0; Index < WallEdges.Num(); ++Index)
    {
        if (auto* Part = WallEdges.Create(Index, *this, *SceneRoot, Offset, [this](int32 Finish)
            { return ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(FrontRoomsWallEdges::Surfaces[Finish]))); }))
            Chunk.Components.Add(Part);
        co_await Clock.Pause(Steps);
    }
    for (int32 Finish = 0; Finish < UE_ARRAY_COUNT(CeilingCells); ++Finish)
        for (int32 Variant = 0; Variant < FrontRoomsCeilingCells::Variants; ++Variant)
        {
            const TArray<FTransform>& Cells3m = CeilingCells[Finish][Variant];
            if (Cells3m.IsEmpty()) continue;
            if (auto* Part = AddShellPart(Offset, Cells3m, nullptr, false))
            {
                Part->SetStaticMesh(FrontRoomsCeilingCells::Load(Variant));
                Part->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(FrontRoomsCeilingCells::Surfaces[Finish])));
                Part->SetMaterial(1, FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(TEXT("Plenum_Dark"))));
                if (Finish == int32(EShellSkin::Station)) Part->SetLightingChannels(true, false, true);
                Part->ComponentTags.Add(TEXT("FrontRooms.CeilingTiles"));
                Chunk.Components.Add(Part);
            }
            co_await Clock.Pause(Steps);
        }
    // Boxes that only collide, where what is drawn has another shape.
    struct FHidden { const TArray<FTransform>& Boxes; const TCHAR* Tag; };
    const FHidden HiddenBoxes[] = {{CasedArchCollision, TEXT("FrontRooms.OfficeArch.Collision")},
        {CrossingCollision, TEXT("FrontRooms.Renovation.Collision")}, {EdgeCollision, TEXT("FrontRooms.WallEdge.Collision")},
        {CeilingCollision, TEXT("FrontRooms.CeilingTiles.Collision")}};
    for (const FHidden& Hidden : HiddenBoxes)
    {
        if (Hidden.Boxes.IsEmpty()) continue;
        auto* Part = AddShellPart(Offset, Hidden.Boxes, nullptr);
        if (!Part)
        {
            Into.bFailed = true;
            co_return;
        }
        Part->ComponentTags.Add(Hidden.Tag);
        Part->SetCastShadow(false);
        Part->SetHiddenInGame(true);
        Chunk.Components.Add(Part);
        co_await Clock.Pause(Steps);
    }

    const auto AddColumnDetail = [&](const TArray<FTransform>& Instances, UMaterialInterface* Surface, const TCHAR* Tag)
    {
        if (Instances.IsEmpty()) return;
        if (auto* Part = AddShellPart(Offset,Instances,Surface,false))
        {
            Part->ComponentTags.Add(FName(Tag));
            Chunk.Components.Add(Part);
        }
    };
    Steps.Next("BuildTrim");
    if (bOfficeBase)
    {
        TArray<TObjectPtr<UPrimitiveComponent>> Lengths;
        ColumnBases.Append(WallBase.GetRuns());
        ColumnBases.Append(WallEdges.Ends(int32(EShellSkin::Office)));
        if (FrontRoomsWallBasePieces::Place(ColumnBases, LoadedSeed, *this, *SceneRoot, Offset,
            FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(TEXT("Cove_Base_Strip"))), Lengths))
        {
            Chunk.OfficeTransitionParts.Append(Lengths);
            ColumnCoves.Reset();
        }
        else if (auto* Base = WallBase.CreateComponent(*this, *SceneRoot, ColumnCoveSurface))
        {
            Base->SetRelativeLocation(Offset);
            Chunk.OfficeTransitionParts.Add(Base);
        }
        co_await Clock.Pause(Steps);
        TArray<FrontRoomsCarpetTuck::FRun> CarpetRuns(CarpetEdge.GetRuns());
        CarpetRuns.Append(WallEdges.Ends(int32(EShellSkin::Lobby)));
        FrontRoomsCarpetTuck::Cut(CarpetRuns, Renovation.BareFloor());
        Lengths.Reset();
        FrontRoomsCarpetTuck::Place(CarpetRuns, LoadedSeed, *this, *SceneRoot, Offset,
            FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(TEXT("L0_Carpet_Snap"))),
            FrontRoomsSurfaceBinding::PrepareForDraw(FindSurface(TEXT("Plenum_Dark"))), Lengths);
        Chunk.OfficeTransitionParts.Append(Lengths);
        co_await Clock.Pause(Steps);
        for (auto* Part : Portal.CreateComponents(*this, *SceneRoot, Offset, OfficeWallSurface))
            Chunk.OfficeTransitionParts.Add(Part);
        co_await Clock.Pause(Steps);
        for (auto* Post : Portal.CreateFreePostCollision(*this, *SceneRoot, Offset))
            Chunk.OfficeTransitionParts.Add(Post);
        co_await Clock.Pause(Steps);
        const int32 Parts = Renovation.BuildParts(ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(WallSurface)),
            ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(FloorSurface)));
        for (int32 Index = 0; Index < Parts; ++Index)
        {
            co_await Clock.Pause(Steps);
            if (auto* Part = Renovation.CreatePart(Index, *this, *SceneRoot, Offset)) Chunk.OfficeTransitionParts.Add(Part);
        }
    }
    AddColumnDetail(ColumnCoves,ColumnCoveSurface,TEXT("FrontRooms.ColumnCove"));
    AddColumnDetail(OfficeBulkheads,bLoadedAuthoredModules ? OfficeWallSurface.Get() : WallSurface.Get(),TEXT("FrontRooms.ColumnBulkhead"));
    co_await Clock.Pause(Steps);

    if (bLoadedAuthoredModules)
    {
        for (const frontrooms::migration::RoomModuleRef Ref : Data.roomModules)
            if (Ref.libraryIndex >= 0) ++Chunk.AuthoredRooms;
        TArray<CellRect, TInlineAllocator<4>> ExcludedAreas;
        if (bBorrowedTitleStrip) ExcludedAreas.Add(BorrowedTitleStrip);
        if (Layout) ExcludedAreas.Add(Layout->station);
        if (Stairs && !Stairs->startAreaCleared && Stairs->startArea.w > 0) ExcludedAreas.Add(Stairs->startArea);
        if (Stairs && Stairs->exit) ExcludedAreas.Add(Stairs->exit->area);
        TArray<TArray<RoomFurnishingRect>> PlacedFootprints;
        Steps.Next("BuildModuleProps");
        auto ModuleProps = AddFrontRoomsModuleProps(*this, *SceneRoot, *ModuleCatalog, Data, Generator, Offset,
            Chunk.ModuleProps, MakeArrayView(ExcludedAreas), PlacedFootprints, Clock);
        while (!ModuleProps.Advance()) co_await Clock.Stop(Steps);
        co_await Clock.Pause(Steps);
        Steps.Next("BuildLamps");
        FrontRoomsProceduralLighting::BuildChunk(*this, *SceneRoot, Data, Generator, Chunk.Lighting, Stairs, Layout, LampDealer());
        if (Opening && !ActorHasTag(FName(TEXT("FrontRooms.TitleWarmLamps"))))
        {
            for (auto& Fixture : Chunk.Lighting.Fixtures)
            {
                Fixture.StartGroup = Opening->StartLampGroup(Fixture.Cell, Fixture.Range);
                Fixture.StartGain = Opening->StartLampGain(Fixture.StartGroup);
            }
        }
        co_await Clock.Pause(Steps);
        Steps.Next("BuildMarkers");
        Chunk.RoomMarkers.Build(*this, *SceneRoot, Data, Generator, Layout, Stairs, Chunk.ModuleProps, Chunk.Lighting.Fixtures,
            Renovation.CeilingRows);
        if (Relief)
        {
            const TArray<FBox> Lamps = FrontRoomsShellRelief::LampFrames(Chunk.Lighting.Models, Offset);
            FrontRoomsShellRelief::LowerCards(Chunk.Lighting.Models);
            UMaterialInterface* const Papers[] = {WallSurface, OfficeWallSurface, StationWallSurface, FindSurface(TEXT("Run_Wall"))};
            UMaterialInterface* const Grids[] = {CeilingSurface, OfficeCeilingSurface, StationCeilingSurface, FindSurface(TEXT("Run_Ceiling"))};
            auto& Parts = Chunk.OfficeTransitionParts;
            for (int32 Skin = 0; Skin < UE_ARRAY_COUNT(Papers); ++Skin)
            {
                const int32 First = Parts.Num();
                // The grid of a renovated crossing hangs on round its missing tiles.
                TArray<FTransform> CeilingBoxes = Ceilings.ForSkin(EShellSkin(Skin));
                if (EShellSkin(Skin) == EShellSkin::Lobby) CeilingBoxes.Append(CrossingCeilings);
                FrontRoomsShellRelief::CreateCeiling(*this, *SceneRoot, Offset, CeilingBoxes, Lamps,
                    ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(Grids[Skin])), Parts);
                Relief.CreateEdges(*this, *SceneRoot, Offset, Skin, [&](bool bRound)
                    { return ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(Papers[Skin]), bRound); }, Parts);
                if (EShellSkin(Skin) != EShellSkin::Station) continue;
                for (int32 Index = First; Index < Parts.Num(); ++Index) Parts[Index]->SetLightingChannels(true, false, true);
            }
        }
        co_await Clock.Pause(Steps);
        Steps.Next("BuildFurnishPlan");
        StairFloorReservation FurnishReservation = Stairs ? *Stairs : StairFloorReservation{};
        if (bFirstFloor)
        {
            FurnishReservation.startArea = StartArea;
            FurnishReservation.startDoor = Layout->door;
        }
        RoomFurnishingInputs Inputs;
        Inputs.reservation = Opening ? &FurnishReservation : nullptr;
        Inputs.activeBands = ActiveBands ? &*ActiveBands : nullptr;
        std::vector<RoomFurnishingPlan> Plans(Data.rooms.size());
        TBitArray<> Furnishable(false, static_cast<int32>(Data.rooms.size()));
        for (size_t Index = 0; Index < Data.rooms.size(); ++Index)
        {
            if (!Data.RoomIntact(Index)) continue;
            const CellRect& Room = Data.rooms[Index];
            const CellRect WorldRoom{Origin.x + Room.x, Origin.y + Room.y, Room.w, Room.h};
            if (ExcludedAreas.ContainsByPredicate([&](const CellRect& Area) { return WorldRoom.Overlaps(Area); })) continue;
            const auto& Props = PlacedFootprints[static_cast<int32>(Index)];
            Inputs.placedFloorProps = std::span<const RoomFurnishingRect>(Props.GetData(), Props.Num());
            Plans[Index] = PlanRoomFurnishing(Generator, Data, Index, Inputs);
            Furnishable[static_cast<int32>(Index)] = true;
            co_await Clock.Pause(Steps);
        }

        Steps.Next("BuildFurniture");
        TArray<FFrontRoomsOfficeFixtureEvent> FixtureEvents;
        const auto TerminalRoom = OfficeTerminalDeck
            ? FindOfficeTerminalRoom(Data, Plans, LoadedSeed, OriginalKeySite) : std::nullopt;
        for (size_t Index = 0; Index < Plans.size(); ++Index)
        {
            if (!Furnishable[static_cast<int32>(Index)]) continue;
            const RoomFurnishingPlan& Plan = Plans[Index];
            const CellRect& Room = Data.rooms[Index];
            const CellRect WorldRoom{Origin.x + Room.x, Origin.y + Room.y, Room.w, Room.h};
            FFrontRoomsOfficeTerminalGeometry Terminal;
            auto Dressing = AddFrontRoomsOfficeDressingInSteps(Terminal, *this, *SceneRoot, Offset, Plan, Chunk.FurnishedProps,
                TerminalRoom && TerminalRoom->index == Index ? &*TerminalRoom : nullptr, &FixtureEvents, Clock);
            while (!Dressing.Advance()) co_await Clock.Stop(Steps);
            if (Terminal.Monitor && TerminalRoom)
            {
                FString Error;
                const terminal::ZoneKey Zone{LoadedFloor, LoadedSeed, TerminalRoom->zone.x, TerminalRoom->zone.y};
                Chunk.OfficeTerminal = UFrontRoomsOfficeTerminalComponent::AttachDeferred(
                    *Terminal.Monitor, OfficeTerminalDeck.ToSharedRef(), Zone, Error);
                if (Chunk.OfficeTerminal) Chunk.TerminalSequence = ++OfficeTerminalSequence;
                else UE_LOG(LogTemp, Warning, TEXT("FrontRooms Office terminal at %s: %s."), *Coord.ToString(), *Error);
            }
            if (Plan.kind == RoomFillKind::Pile && Plan.pile)
            {
                Chunk.RoomMarkers.KeepOff(*Plan.pile);
                if (const auto* Catalog = FrontRoomsFurniturePileRuntime::FCatalog::Shared())
                {
                    FString Error;
                    auto Pile = FrontRoomsFurniturePileRuntime::BuildInSteps(*this, *SceneRoot, *Catalog, Plan, Offset,
                        Chunk.FurnishedProps, Error, Clock);
                    while (!Pile.Advance()) co_await Clock.Stop(Steps);
                    if (!Error.IsEmpty()) UE_LOG(LogTemp, Warning, TEXT("%s"), *Error);
                }
            }

            const RoomModuleData* Module = Generator.ModuleOf(Data, Index);
            if (!Module) continue;
            for (const ModuleMarker& Marker : Module->markers)
            {
                if (Marker.kind != ModuleMarkerKind::RelayEntry) continue;
                Chunk.RelayEntries.Add(CellPoint(WorldRoom.x + Marker.x / MapConstants::CellSizeMeters,
                    WorldRoom.y + Marker.z / MapConstants::CellSizeMeters));
            }
            co_await Clock.Pause(Steps);
        }
        Steps.Next("BuildWallDevices");
        Chunk.WallDevices.Build(*this,*SceneRoot,Offset,Coord,LoadedSeed,Data,Generator,FixtureStart,*ModuleCatalog,Renovation.ToolSpace,FixtureEvents,
            ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(WallSurface), true),OfficeWallSurface,[&](const frontrooms::wallfixture::Fixture& Candidate)
            {
                const auto& Faces = Chunk.WallDevices.Faces;
                const FTransform Transform = FTransform(Offset) * SceneRoot->GetComponentTransform();
                const auto Hides = [&](const FFrontRoomsProceduralChunkShell& Other)
                {
                    return FrontRoomsWallFixtureVisuals::OccludesCandidate(Candidate,MakeArrayView(Faces.data(),int32(Faces.size())),
                        Transform,Other.WallDevices.Visuals);
                };
                for (const auto& Other : Chunks)
                    if ((!Into.bAhead || Stream->IsWanted(Other.Key)) && Hides(Other.Value)) return true;
                // Chunks waiting to join the map were put up before this one.
                if (Stream)
                    for (const auto& Other : Stream->Waiting)
                        if (Hides(Other->Shell)) return true;
                return false;
            });
        co_await Clock.Pause(Steps);
    }

    Steps.Next("BuildGrades");
    // Office cells carry the Office grade. The rooms kept from the title and the stairwell keep their own look.
    TBitArray<> Graded(false, Cells * Cells);
    for (int32 Index = 0; Index < Graded.Num(); ++Index)
    {
        const GridCoord Cell{Origin.x + Index % Cells, Origin.y + Index / Cells};
        const bool bByStart = FixtureStart.w > 0 && Cell.x >= FixtureStart.x - 1 && Cell.x <= FixtureStart.x + FixtureStart.w &&
            Cell.y >= FixtureStart.y - 1 && Cell.y <= FixtureStart.y + FixtureStart.h;
        Graded[Index] = !bByStart && !InStairArea(Cell) && Generator.ZoneOf(Cell).theme == ZoneTheme::Office;
    }
    for (const FIntRect& Area : MergeCells(MoveTemp(Graded), Cells))
    {
        constexpr double HalfHeight = 145., Blend = 250.;
        const FVector Half(Area.Height() * CellSize * .5, Area.Width() * CellSize * .5, HalfHeight);
        const FVector Corner = CellPoint(Origin.x + Area.Min.X, Origin.y + Area.Min.Y);
        Chunk.OfficeGrades.Add(UFrontRoomsGradeVolume::Attach(*this, *SceneRoot, TEXT("OfficeGrade"),
            FrontRoomsGrade::EZone::Office, FTransform(Corner + Half), Half, Blend, 1.f));
    }

    if (!Into.bAhead) co_return;
    co_await Clock.Pause(Steps);
    Steps.Next("BuildDoorsAhead");
    for (const FFrontRoomsDoorEdgeKey& Edge : Chunk.DoorEdges)
    {
        // The light through a broken door comes from the loaded map, so that one is made when the chunk joins.
        const auto* Rest = DoorRest.Find(Edge);
        if (LoadedDoors.Contains(Edge) || Stream->DoorsAhead.Contains(Edge) || (Rest && Rest->RelayDamage >= 1)) continue;
        if (auto* Door = SpawnDoor(Edge, &Generator)) Stream->DoorsAhead.Add(Edge, Door);
        co_await Clock.Pause(Steps);
    }
    for (const FFrontRoomsDoorEdgeKey& Edge : Chunk.WindowEdges)
    {
        if (LoadedWindows.Contains(Edge) || Stream->WindowsAhead.Contains(Edge)) continue;
        if (auto* Window = SpawnWindow(Edge, Generator)) Stream->WindowsAhead.Add(Edge, Window);
        co_await Clock.Pause(Steps);
    }
}

UInstancedStaticMeshComponent* AFrontRoomsProceduralWorld::AddShellPart(FVector Offset, const TArray<FTransform>& Instances,
    UMaterialInterface* Material, bool bCollides)
{
    UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
    if (!Component) return nullptr;
    Component->SetupAttachment(SceneRoot);
    Component->SetRelativeLocation(Offset);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetStaticMesh(ShellCube);
    Component->SetCollisionProfileName(bCollides ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
    Component->SetCanEverAffectNavigation(false);
    Component->SetGenerateOverlapEvents(false);     // nothing listens, and a move of the level would ask for every cube
    if (bCollides && bPreparingTitleSlot)
    {
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        StreamQueue().Hollow.Emplace(FIntPoint(FMath::RoundToInt32(Offset.Y / ChunkSize), FMath::RoundToInt32(Offset.X / ChunkSize)), Component);
    }
    if (Material) Component->SetMaterial(0, ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(Material)));
    Component->RegisterComponent();
    Component->AddInstances(Instances, false, false, false);
    return Component;
}

void AFrontRoomsProceduralWorld::RemoveChunk(FIntPoint Coord)
{
    FR_STREAM_TIMER(RemoveChunk);
    RecordLostChunk(Coord, nullptr);
    FFrontRoomsProceduralChunkShell Chunk;
    if (!Chunks.RemoveAndCopyValue(Coord, Chunk)) return;
    if (RuntimeRunRooms) SyncRunRoomRig();
    StreamQueue().Discard(Coord, MoveTemp(Chunk));
}

FFrontRoomsStreamWork AFrontRoomsProceduralWorld::TakeDownChunk(FFrontRoomsProceduralChunkShell& Chunk,
    const FFrontRoomsStreamClock& Clock)
{
    FFrontRoomsStreamSteps Steps("RemoveLive");
    // First everything that gives light, colours the picture or can be used.
    FrontRoomsProceduralLighting::DestroyChunk(*this, Chunk.Lighting);
    for (UFrontRoomsGradeVolume* Grade : Chunk.OfficeGrades) UFrontRoomsGradeVolume::Remove(Grade);
    if (Chunk.OfficeTerminal) Chunk.OfficeTerminal->Detach();
    for (const auto* Props : {&Chunk.ModuleProps, &Chunk.FurnishedProps})
        for (UStaticMeshComponent* Component : *Props)
            if (IsValid(Component)) Phone->UnregisterOutlet(Component->GetFName());
    Chunk.WallDevices.Reset(*this);
    co_await Clock.Pause(Steps);
    Steps.Next("RemoveParts");
    Chunk.RoomMarkers.Destroy(*this);
    TArray<TWeakObjectPtr<UPrimitiveComponent>> Parts;
    for (UPrimitiveComponent* Part : Chunk.OfficeTransitionParts) Parts.Add(Part);
    for (UPrimitiveComponent* Part : Chunk.ModuleProps) Parts.Add(Part);
    for (UPrimitiveComponent* Part : Chunk.FurnishedProps) Parts.Add(Part);
    for (UPrimitiveComponent* Part : Chunk.Components) Parts.Add(Part);
    for (const auto& Part : Parts)
    {
        co_await Clock.Pause(Steps);
        if (Part.IsValid()) Part->DestroyComponent();
    }
}

int32 AFrontRoomsProceduralWorld::GetLoadedAuthoredRoomCount() const
{
    int32 Count = 0;
    for (const auto& Entry : Chunks) Count += Entry.Value.AuthoredRooms;
    return Count;
}

int32 AFrontRoomsProceduralWorld::GetLoadedModulePropCount() const
{
    int32 Count = 0;
    for (const auto& Entry : Chunks) Count += Entry.Value.ModuleProps.Num();
    return Count;
}

TArray<FFrontRoomsRoomMarkerPlacement> AFrontRoomsProceduralWorld::GetLoadedRoomMarkers() const
{
    TArray<FFrontRoomsRoomMarkerPlacement> Result;
    for (const auto& Entry : Chunks) Result.Append(Entry.Value.RoomMarkers.Placements);
    Result.Sort([](const FFrontRoomsRoomMarkerPlacement& A, const FFrontRoomsRoomMarkerPlacement& B)
    {
        if (A.Room.Y != B.Room.Y) return A.Room.Y < B.Room.Y;
        return A.Room.X < B.Room.X;
    });
    return Result;
}

FFrontRoomsLoadedLighting AFrontRoomsProceduralWorld::GetLoadedLighting() const
{
    FFrontRoomsLoadedLighting Totals;
    for (const auto& Entry : Chunks)
    {
        const FrontRoomsProceduralLighting::FChunk& Lights = Entry.Value.Lighting;
        Totals.Fixtures += Lights.Fixtures.Num();
        Totals.MeshInstances += Lights.MeshInstances;
        Totals.MissingModels += Lights.MissingModelFixtures;
        Totals.ActiveLights += Lights.CountActiveLights();
    }
    return Totals;
}

TOptional<FIntPoint> AFrontRoomsProceduralWorld::WalkableExitShadowCell() const
{
    if (!Opening || !Opening->StairExit) return {};
    const auto Cell = Opening->StairExit->exit;
    return FIntPoint(Cell.x, Cell.y);
}

bool AFrontRoomsProceduralWorld::NeedsLighting(FVector WorldLocation) const
{
    constexpr double RefreshLightDistance = 50.0;
    return bLoadedAuthoredModules && (Air.NeedsRefresh() || bLampsTraced != FrontRoomsTracedLight::IsLive() ||
        FVector::DistSquaredXY(WorldLocation, LastLightingFocus) >= FMath::Square(RefreshLightDistance));
}

void AFrontRoomsProceduralWorld::RefreshLighting(FVector WorldLocation)
{
    FR_STREAM_TIMER(RefreshLighting);
    TArray<FrontRoomsProceduralLighting::FChunk*> LoadedLights;
    LoadedLights.Reserve(Chunks.Num());
    for (auto& Entry : Chunks) LoadedLights.Add(&Entry.Value.Lighting);
    FrontRoomsProceduralLighting::RefreshNearLights(*this, *SceneRoot, WorldLocation, LoadedLights, Air);
    const bool bTraced = FrontRoomsTracedLight::IsLive();
    if (!DirectLighting.bStarted || !HasActorBegunPlay() || bLampsTraced != bTraced)
        FrontRoomsProceduralLighting::UpdateDirectLights(*this, *SceneRoot, WorldLocation, LoadedLights,
            Air, DirectLighting, WalkableExitShadowCell(), 0.f);
    bLampsTraced = bTraced;
    LastLightingFocus = WorldLocation;
    if (!Stream || !(Stream->bInTick || Stream->IsResting())) RefreshWallRows();   // otherwise the tick does it at its end
}

void AFrontRoomsProceduralWorld::SetTitleRoomToneMask(const frontrooms::migration::TitleLightGate& Gate)
{
    WallRows.SetTitleRoomToneMask(Gate);
}

void AFrontRoomsProceduralWorld::RefreshWallRows()
{
    FR_STREAM_TIMER(RefreshWallRows);
    if (!FApp::CanEverRender()) return;
    TArray<FrontRoomsWallRows::FCell> CellRecords;
    CellRecords.Reserve(Chunks.Num() * frontrooms::migration::MapConstants::CellsPerChunk);
    TArray<FrontRoomsWallRows::FLamp> Lamps;
    TArray<FrontRoomsWallRows::FDesktopFixture> Desktop;
    const UWorld* World = GetWorld();
    const bool bDesktopAir = FrontRoomsProceduralAir::GetQuality() == FrontRoomsProceduralAir::EQuality::High &&
        World && World->GetFeatureLevel() >= ERHIFeatureLevel::SM6;
    const auto IsOpen = [&](FIntPoint Key, bool bNorth)
    {
        const auto* Door = FindLoadedDoor({Key, bNorth});
        return Door && (Door->IsPassable() || Door->IsBroken());
    };
    for (const auto& Entry : Chunks)
    {
        for (auto Cell : Entry.Value.WallRowCells)
        {
            const FIntPoint Key(Cell.X, Cell.Y);
            if (Cell.EastKind == FrontRoomsWallRows::EEdge::Door) Cell.EastOpen = IsOpen(Key, false);
            if (Cell.NorthKind == FrontRoomsWallRows::EEdge::Door) Cell.NorthOpen = IsOpen(Key, true);
            CellRecords.Add(Cell);
        }
        for (const auto& Fixture : Entry.Value.Lighting.Fixtures)
            if (USpotLightComponent* Light = Fixture.Light.Get())
                Lamps.Add({Light, Fixture.Cell, Fixture.Range, Fixture.Lumens, Fixture.LogicalPower, Fixture.IsPair()});
        if (bDesktopAir)
            FrontRoomsProceduralLighting::AppendDesktopAirFixtures(Entry.Value.Lighting, *SceneRoot, LastFocus, Desktop);
    }
    if (bDesktopAir)
        if (const auto* Player = World->GetFirstPlayerController(); Player && Player->PlayerCameraManager)
        {
            const auto& Camera = Player->PlayerCameraManager->GetCameraCacheView();
            if (Camera.ProjectionMode == ECameraProjectionMode::Perspective && Camera.FOV > 0.f && Camera.AspectRatio > 0.f)
            {
                const FRotationMatrix Basis(Camera.Rotation);
                const FVector Forward = Basis.GetScaledAxis(EAxis::X);
                const FVector Right = Basis.GetScaledAxis(EAxis::Y);
                const FVector Up = Basis.GetScaledAxis(EAxis::Z);
                const double H = FMath::Tan(FMath::DegreesToRadians(Camera.FOV * .5));
                const double V = H / Camera.AspectRatio;
                Desktop.RemoveAll([&](const FrontRoomsWallRows::FDesktopFixture& Light)
                {
                    const FVector Relative = Light.WorldPosition - Camera.Location;
                    const double Depth = FVector::DotProduct(Relative, Forward);
                    const double Radius = Light.RangeCm;
                    return Depth < -Radius ||
                        FMath::Abs(FVector::DotProduct(Relative, Right)) > Depth * H + Radius * FMath::Sqrt(1. + H * H) ||
                        FMath::Abs(FVector::DotProduct(Relative, Up)) > Depth * V + Radius * FMath::Sqrt(1. + V * V);
                });
            }
        }
    // The Low air shader uses the first 32 rows. Keep each group in grid order so
    // movement that does not change group membership preserves the wall-row cache.
    constexpr int32 LowAirSlots = static_cast<int32>(frontrooms::migration::air::PortableLampSlots);
    const auto ByCell = [](const FrontRoomsWallRows::FLamp& A, const FrontRoomsWallRows::FLamp& B)
    {
        if (A.Cell.X != B.Cell.X) return A.Cell.X < B.Cell.X;
        return A.Cell.Y < B.Cell.Y;
    };
    if (Lamps.Num() > LowAirSlots)
    {
        Lamps.Sort([&](const FrontRoomsWallRows::FLamp& A, const FrontRoomsWallRows::FLamp& B)
        {
            const double DA = FVector::DistSquaredXY(A.Light->GetComponentLocation(), LastLightingFocus);
            const double DB = FVector::DistSquaredXY(B.Light->GetComponentLocation(), LastLightingFocus);
            return DA != DB ? DA < DB : ByCell(A, B);
        });
        MakeArrayView(Lamps.GetData(), LowAirSlots).Sort(ByCell);
        MakeArrayView(Lamps.GetData() + LowAirSlots, Lamps.Num() - LowAirSlots).Sort(ByCell);
    }
    else Lamps.Sort(ByCell);

    WallRows.Refresh(*SceneRoot, CellRecords, MakeArrayView(Lamps));
    WallRows.RefreshDesktopAir(*SceneRoot, CellRecords, MakeArrayView(Desktop));
    Air.ApplyRoomTone(WallRows);
}

void AFrontRoomsProceduralWorld::ClearChunks()
{
    StreamQueue().Clear();
    TArray<FIntPoint> Loaded;
    Chunks.GetKeys(Loaded);
    for (const FIntPoint& Coord : Loaded) RemoveChunk(Coord);
    Air.Reset(*this);
    DirectLighting.Shadows.Tick(0.f, {});
    DirectLighting.StairCell.Reset();
    DirectLighting.ForcedRefreshFrames = 0;
    DirectLighting.bStarted = false;
    WallRows.Reset();
    RefreshDoors();
    RefreshWindows();
    bHasActiveChunk = false;
}

void AFrontRoomsProceduralWorld::RefreshWallDevices(bool bRecheckOcclusion)
{
    FR_STREAM_TIMER(RefreshWallDevices);
    if (!bLoadedAuthoredModules) return;
    const auto* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const auto* Manager = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
    FVector Eye = PlayerWorldLocation(LastFocus);
    float VerticalFov = 76.f;
    if (Manager)
    {
        const auto& Camera = Manager->GetCameraCacheView();
        Eye = Manager->GetCameraLocation();
        if (Camera.FOV>0 && Camera.AspectRatio>0)
            VerticalFov = FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Camera.FOV*.5f))/Camera.AspectRatio));
    }
    constexpr float Bias[] = {.4f,.7f,1.f,2.f};
    const float LodBias = Bias[FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality,0,3)];
    for (auto& Pair : Chunks)
    {
        auto& Devices = Pair.Value.WallDevices;
        if (!Devices.Root.IsValid()) continue;
        if (bRecheckOcclusion)
        {
            TArray<const FrontRoomsWallFixtureVisuals::FChunk*, TInlineAllocator<49>> Near;
            for (const auto& Other : Chunks)
                if (FrontRoomsWallFixtureVisuals::MayOcclude(Devices.Visuals,Other.Value.WallDevices.Visuals))
                    Near.Add(&Other.Value.WallDevices.Visuals);
            for (int32 I=0; I<Devices.Hidden.Num(); ++I)
                Devices.Hidden[I]=Near.ContainsByPredicate([&](const auto* Other)
                {
                    return FrontRoomsWallFixtureVisuals::IsOccludedBy(Devices.Visuals,I,*Other);
                });
        }
        FrontRoomsWallFixtureVisuals::Refresh(Devices.Visuals,Eye,VerticalFov,LodBias,
            [&](int32 Index) { return Devices.Hidden[Index]; },Phone);
    }
}

void AFrontRoomsProceduralWorld::RefreshPerimeters()
{
    FR_STREAM_TIMER(RefreshPerimeters);
    RefreshWallDevices(true);
    for (const auto& Entry : Chunks)
    {
        const bool bShowWest = !Chunks.Contains(Entry.Key + West);
        const bool bShowSouth = !Chunks.Contains(Entry.Key + South);
        for (UInstancedStaticMeshComponent* Component : Entry.Value.WestPerimeter) ShowPerimeter(Component, bShowWest, !bPreparingTitleSlot);
        for (UInstancedStaticMeshComponent* Component : Entry.Value.SouthPerimeter) ShowPerimeter(Component, bShowSouth, !bPreparingTitleSlot);
    }
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::FindLoadedDoor(FFrontRoomsDoorEdgeKey Key) const
{
    const TObjectPtr<AFrontRoomsStreamedDoor>* Door = LoadedDoors.Find(Key);
    return Door ? Door->Get() : nullptr;
}

void AFrontRoomsProceduralWorld::RetireDoor(FFrontRoomsDoorEdgeKey Key)
{
    TObjectPtr<AFrontRoomsStreamedDoor> Door;
    if (!LoadedDoors.RemoveAndCopyValue(Key, Door) || !IsValid(Door)) return;
    if (Door->HasRestChange()) DoorRest.Add(Key, Door->CaptureStreamedRest());
    StreamQueue().Discard(Key, *Door);
}

bool AFrontRoomsProceduralWorld::TransitionExcluded(GridCoord Cell) const
{
    if (!Opening) return false;
    const auto Near = [Cell](GridCoord At)
    {
        return FMath::Max(FMath::Abs(Cell.x - At.x), FMath::Abs(Cell.y - At.y)) <= 2;
    };
    const auto& Reservation = Opening->Reservation;
    if (Reservation.IsReserved(Cell) || (Reservation.exit && Near(Reservation.exit->front)) ||
        (Opening->Floor > 1 && Near(Reservation.startDoor)))
        return true;
    const auto* Station = Opening->Floor == 1 ? &Opening->Plan.layout :
        Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;
    return Station && Station->station.w > 0 &&
        (Station->Protected(Cell) || ((Opening->Floor > 1 || !Opening->bTitleStartAreaReturned) && Station->InStrip(Cell)));
}

EFrontRoomsDoorFinish AFrontRoomsProceduralWorld::DoorFinishForEdge(const FFrontRoomsDoorEdgeKey& Key, MapGenerator* Generator) const
{
    using frontrooms::migration::ZoneTheme;
    if (IsRunGoalEdge(Key)) return EFrontRoomsDoorFinish::RunGoal;
    if (!Generator) return EFrontRoomsDoorFinish::Lobby;
    const GridCoord First{Key.Cell.X, Key.Cell.Y};
    const GridCoord Second{Key.Cell.X + (Key.bNorth ? 0 : 1), Key.Cell.Y + (Key.bNorth ? 1 : 0)};
    const auto A = Generator->ZoneOf(First);
    const auto B = Generator->ZoneOf(Second);
    const bool bBothLow = A.height == ZoneHeight::Low && B.height == ZoneHeight::Low;
    if ((A.theme == ZoneTheme::Office && (bBothLow || A.height != ZoneHeight::Low)) ||
        (B.theme == ZoneTheme::Office && (bBothLow || B.height != ZoneHeight::Low)))
        return EFrontRoomsDoorFinish::Office;
    if (A.theme != ZoneTheme::Level0 || B.theme != ZoneTheme::Level0) return EFrontRoomsDoorFinish::Lobby;
    const auto& Low = A.height == ZoneHeight::Low ? A : B;
    const auto& Higher = A.height == ZoneHeight::Low ? B : A;
    if (Low.height != ZoneHeight::Low || Higher.height != ZoneHeight::Standard) return EFrontRoomsDoorFinish::Lobby;

    // FrontRoomsMapWorld.BackOfHouseDoor: the shipped Level 0 service-zone rule.
    if (TransitionExcluded(First) || TransitionExcluded(Second)) return EFrontRoomsDoorFinish::Lobby;
    constexpr int32 ServiceZoneSalt = 0x424F4831;
    const float Roll = MapHash::Unit(MapHash::Hash(Generator->Seed(), Low.id.x, Low.id.y, ServiceZoneSalt));
    return Roll < 1.f / 3.f ? EFrontRoomsDoorFinish::BackOfHouse : EFrontRoomsDoorFinish::Lobby;
}

void AFrontRoomsProceduralWorld::RefreshDoors(MapGenerator* Generator)
{
    FR_STREAM_TIMER(RefreshDoors);
    TSet<FFrontRoomsDoorEdgeKey> Desired;
    for (const auto& Chunk : Chunks)
    {
        for (const FFrontRoomsDoorEdgeKey& Edge : Chunk.Value.DoorEdges) Desired.Add(Edge);
    }

    TArray<FFrontRoomsDoorEdgeKey> Retired;
    for (const auto& Loaded : LoadedDoors)
    {
        if (!Desired.Contains(Loaded.Key) || !IsValid(Loaded.Value)) Retired.Add(Loaded.Key);
    }
    for (const auto& Edge : Retired) RetireDoor(Edge);
    if (Desired.IsEmpty() || !GetWorld()) return;

    for (const auto& Key : Desired)
    {
        if (LoadedDoors.Contains(Key)) continue;
        auto* Door = StreamQueue().TakeDoor(Key);
        if (!Door) Door = SpawnDoor(Key, Generator);
        if (!Door) continue;

        const bool bCurrentExit = Opening && (LoadedFloor == 1 || Opening->StairExit) && Opening->ExitEdge == Key;
        const bool bPlayableExit = ExitInteraction->IsExitDoor(Key);
        const bool bSealedExit = bCurrentExit && !bPlayableExit;
        Door->SetOpeningLock(bSealedExit || Reception->IsDoorLocked(Key) || ExitInteraction->IsDoorLocked(Key),
            Reception->IsReceptionDoor(Key) || bPlayableExit);
        Door->OnDoorCue.AddUObject(this, &AFrontRoomsProceduralWorld::OnStreamedDoorCue);
        LoadedDoors.Add(Key, Door);
    }
    if (RuntimeRunRooms)
        for (const auto& Loaded : LoadedDoors)
        {
            auto* Door = Loaded.Value.Get();
            if (!Door || !Door->IsRunGoal()) continue;
            const auto& Edge = Loaded.Key;
            const FIntPoint Other = Edge.Cell + (Edge.bNorth ? FIntPoint(0,1) : FIntPoint(1,0));
            Door->SetRunGoalLiteReady(LoadedChunkSnapshot(Edge.Cell) && LoadedChunkSnapshot(Other));
        }
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::SpawnDoor(const FFrontRoomsDoorEdgeKey& Key, MapGenerator* Generator)
{
    FR_STREAM_TIMER(SpawnDoor);
    StreamQueue().MakeRoomFor(Key);
    if (!DoorSurface) DoorSurface = FindSurface(TEXT("Door_Veneer"));
    const FVector EdgeStart = CellPoint(Key.Cell.X + (Key.bNorth ? 0 : 1), Key.Cell.Y + (Key.bNorth ? 1 : 0));
    const FVector Along = Key.bNorth ? FVector::RightVector : FVector::ForwardVector;

    // BodyDoorReverseHinge: neighboring perpendicular leaves must not share a hinge corner.
    const bool bOdd = ((Key.Cell.X + Key.Cell.Y) & 1) != 0;
    const bool bCurrentExit = Opening && (LoadedFloor == 1 || Opening->StairExit) && Opening->ExitEdge == Key;
    const bool bReverse = bBodyDoors && !bCurrentExit && (Key.bNorth ? !bOdd : bOdd);
    const FVector ClosedDirection = bReverse ? -Along : Along;
    const FVector HingeLocation = EdgeStart + Along * (CellSize * 0.5) - ClosedDirection * (DoorWidth * 0.5);
    const FTransform LocalPose(ClosedDirection.Rotation(), HingeLocation);

    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = GetWorld()->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
        LocalPose * GetActorTransform(), Params);
    if (!Door)
    {
        UE_LOG(LogTemp, Warning, TEXT("Could not spawn FrontRooms door on %s (north=%d)"), *Key.Cell.ToString(), Key.bNorth);
        return nullptr;
    }

    // FrontRoomsMapWorld.FixedSwing, salt 89. A latched leaf can still
    // choose the far side of its actual opener.
    const auto Hash = MapHash::Hash(LoadedSeed, Key.Cell.X * 2 + (Key.bNorth ? 1 : 0), Key.Cell.Y, 89);
    const bool bIntoHigh = MapHash::Unit(Hash) < 0.5f;
    const FVector High = Key.bNorth ? FVector::ForwardVector : FVector::RightVector;
    const FVector InitialSwingNormal = FVector::CrossProduct(FVector::UpVector, ClosedDirection);
    const FFrontRoomsStreamedDoorRest Initial{0.0f, FVector::DotProduct(InitialSwingNormal, High) * (bIntoHigh ? 1.0f : -1.0f) >= 0.0f ? 1.0f : -1.0f};
    const bool bReceptionDoor = Reception->IsReceptionDoor(Key);
    const auto Finish = bReceptionDoor ? EFrontRoomsDoorFinish::Reception : DoorFinishForEdge(Key, Generator);
    const GridCoord A{Key.Cell.X, Key.Cell.Y};
    const GridCoord B{A.x + (Key.bNorth ? 0 : 1), A.y + (Key.bNorth ? 1 : 0)};
    const float OpeningTop = bReceptionDoor && Generator
        ? reception_door::OpeningTopCm(float(Ceiling(Generator->ZoneOf(A).height)), float(Ceiling(Generator->ZoneOf(B).height)))
        : reception_door::RegularTopCm;
    const auto ReceptionFace = bReceptionDoor && Opening
        ? reception_door::StationFace(A, Key.bNorth, bReverse,
            Key == Opening->ReceptionEdges[0] ? Opening->Plan.layout.e1In : Opening->Plan.layout.e2In)
        : reception_door::Face::None;
    if (const FFrontRoomsStreamedDoorRest* Rest = DoorRest.Find(Key))
    {
        FFrontRoomsStreamedDoorRest Reloaded = *Rest;
        if (Rest->RelayDamage >= 1)
        {
            const FVector Local = GetActorTransform().InverseTransformPosition(Door->RelayBreachLampPosition(*Rest));
            Reloaded.FarLampLevel = FMath::Clamp(RelayLampLevel({FMath::FloorToInt32(Local.Y / CellSize),
                FMath::FloorToInt32(Local.X / CellSize)}), 0.f, 1.f);
        }
        Door->InitializeDoor(Key, DoorSurface, Reloaded, Finish, OpeningTop, ReceptionFace);
    }
    else Door->InitializeDoor(Key, DoorSurface, Initial, Finish, OpeningTop, ReceptionFace);
    if (FrontRoomsShellMeshAsset::IsDetailed() && !bReceptionDoor && !Door->IsRunGoal())
        FrontRoomsDoorUse::Dress(*Door, FrontRoomsVariation::Unit(LoadedSeed, Key.Cell, FrontRoomsVariation::EKind::DoorFrame, int32(Key.bNorth)));
    if (bCurrentExit && bUseExitSequence && !Door->UseExitAppearance(Opening->ExitEnvironment))
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms EXIT could not resolve its authored door art."));

    // The plate belongs to the real maze EXIT even on a later C22 floor.
    if (Opening && bUseExitSequence && Opening->ExitEdge == Key &&
        (LoadedFloor == 1 || Opening->PlannedExit.has_value()))
    {
        const GridCoord Inside = Opening->Reservation.exit ? Opening->Reservation.exit->exit : Opening->Plan.layout.exit;
        const FVector IntoStair = Key.bNorth
            ? (Inside.y > Key.Cell.Y ? FVector::ForwardVector : -FVector::ForwardVector)
            : (Inside.x > Key.Cell.X ? FVector::RightVector : -FVector::RightVector);
        Door->AttachAuthoredExitDestinationPlate(LoadedFloor, GetActorTransform().TransformVectorNoScale(IntoStair));
    }
    Door->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
    return Door;
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::TryBodyOpenDoor(FVector Feet, FVector Move, FVector ViewForward,
    float DeltaSeconds, bool bBarge, float RawTilt)
{
    BodyDoorClock += DeltaSeconds;
    if (!bBodyDoors || Move.IsNearlyZero()) return nullptr;
    AFrontRoomsStreamedDoor* Best = nullptr;
    float BestDistance = TNumericLimits<float>::Max();
    if (Opening && Opening->IncomingVestibule)
    {
        if (auto* NorthDoor = Opening->IncomingVestibule->Scene.NorthDoor())
        {
            if (const auto Contact = NorthDoor->BodyOpenContact(Feet, Move, DeltaSeconds, bBarge, RawTilt); Contact.IsSet())
            {
                Best = NorthDoor;
                BestDistance = Contact.GetValue();
            }
        }
    }
    for (const auto& Entry : LoadedDoors)
    {
        AFrontRoomsStreamedDoor* Door = Entry.Value;
        if (!IsValid(Door) || FVector::DistSquared2D(Feet, Door->GetActorLocation()) > FMath::Square(240.0)) continue;
        if (ExitInteraction->IsExitDoor(Entry.Key) && ExitInteraction->IsHoldingExit()) continue;
        const TOptional<float> Distance = Door->BodyOpenContact(Feet, Move, DeltaSeconds, bBarge, RawTilt);
        if (Distance.IsSet() && Distance.GetValue() < BestDistance)
        {
            BestDistance = Distance.GetValue();
            Best = Door;
        }
    }
    return Best && Best->PressBodyOpen(Feet, Move, ViewForward, DeltaSeconds, bBarge, RawTilt, BodyDoorClock) ? Best : nullptr;
}

void AFrontRoomsProceduralWorld::ResetBodyDoorStep()
{
    if (auto* Door = ActiveBodyDoor.Get()) Door->ReleaseBodyContact(true);
    if (auto* Door = BodyShutDoor.Get(); Door && Door != ActiveBodyDoor.Get()) Door->ReleaseBodyContact(true);
    ActiveBodyDoor.Reset();
    BodyShutDoor.Reset();
}

float AFrontRoomsProceduralWorld::ResolveBodyDoorStep(FFrontRoomsBodyDoorInput Input)
{
    using frontrooms::migration::PlayerGait;
    Input.ClockSeconds = BodyDoorClock + Input.DeltaSeconds;
    if (RelayLayer && RelayLayer->IsReleased() && RelayLayer->ReadRigFrame().bEnableBodyCollision)
        Input.RelayFeet = RelayLayer->ReadRigFrame().Feet;

    const FVector Move = Input.PredictedFeet - Input.Feet;
    const bool bSlow = Input.Gait == PlayerGait::Slow;
    const bool bMayPress = !bSlow && (Input.bBarge || Input.RawTilt >= .7f);
    AFrontRoomsStreamedDoor* Selected = nullptr;
    TOptional<FFrontRoomsBodyDoorContact> Best;
    float BestDistance = TNumericLimits<float>::Max();
    bool bSelectedCanShut = false;
    const auto Offer = [&](AFrontRoomsStreamedDoor* Door, bool bCanShut)
    {
        if (!IsValid(Door)) return;
        const bool bNearActor = FVector::DistSquared2D(Input.Feet, Door->GetActorLocation()) <= FMath::Square(240.);
        Door->RefreshLockedBodyApproach(Input, bNearActor);
        if (!bNearActor) return;
        Input.bAllowShut = bCanShut;
        const auto Contact = Door->ProbeBodyContact(Input);
        const TOptional<float> Distance = Contact ? TOptional<float>(Contact->DistanceCm) :
            bMayPress ? Door->BodyOpenContact(Input.Feet, Move, Input.DeltaSeconds, Input.bBarge, Input.RawTilt) : TOptional<float>{};
        if (!Distance || Distance.GetValue() >= BestDistance) return;
        Selected = Door;
        Best = Contact;
        BestDistance = Distance.GetValue();
        bSelectedCanShut = bCanShut;
    };
    if (Opening && Opening->IncomingVestibule) Offer(Opening->IncomingVestibule->Scene.NorthDoor(), false);
    for (const auto& Entry : LoadedDoors)
    {
        const bool bExit = ExitInteraction->IsExitDoor(Entry.Key);
        if (!bExit || !ExitInteraction->IsHoldingExit()) Offer(Entry.Value, !bExit);
    }

    const bool bLockedContact = Best && Best->Action == EFrontRoomsBodyDoorAction::Locked;
    auto* Following = Best && !bLockedContact ? Selected : nullptr;
    if (auto* Prior = ActiveBodyDoor.Get(); Prior && Prior != Following) Prior->ReleaseBodyContact();
    ActiveBodyDoor = Following;
    if (auto* Closing = BodyShutDoor.Get(); Closing && Closing != Following) Closing->UpdateBodyShutHold(Input);
    BodyDoorClock = Input.ClockSeconds;
    if (!Best)
    {
        const bool bPressed = Selected && Selected->PressBodyOpen(Input.Feet, Move, Input.ViewForward, Input.DeltaSeconds,
            Input.bBarge, Input.RawTilt, BodyDoorClock);
        const bool bDeliberate = !bPressed && Input.RawTilt >= .2f && Move.SizeSquared() >= FMath::Square(100. * Input.DeltaSeconds);
        TickTitleEntranceContact(Input.Feet, Move, bDeliberate, bSlow);
        TickRunSideDoorContact(Input.Feet, Move, bDeliberate, bSlow);
        return 1.f;
    }

    Input.bAllowShut = bSelectedCanShut;
    if (Best->Action == EFrontRoomsBodyDoorAction::SqueezeShut) BodyShutDoor = Selected;
    TickTitleEntranceContact(Input.Feet, Move, false, bSlow);
    TickRunSideDoorContact(Input.Feet, Move, false, bSlow);
    bool bMayRattle = false;
    if (bLockedContact && GetRelayBreakingDoor() != Selected)
    {
        const auto Edge = Selected->GetEdgeKey();
        if (LoadedDoors.FindRef(Edge) == Selected)
        {
            bMayRattle = ExitInteraction->IsExitDoor(Edge)
                ? ExitInteraction->IsDoorLocked(Edge) && !ExitInteraction->HasStairKey()
                : Reception->IsDoorLocked(Edge) && !Reception->HasKey() && !Reception->IsUnlockInProgress();
        }
    }
    return Selected->ApplyBodyContact(Input, Best.GetValue(), bMayRattle);
}

AFrontRoomsProceduralPreviewCharacter::AFrontRoomsProceduralPreviewCharacter()
{
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    WalkSpeed = 320.0f;
    SprintSpeed = 550.0f;
    GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
    EnableAuthoredMovement();
    GetCapsuleComponent()->SetCapsuleSize(30.0f, 87.5f);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.0, 0.0, 74.5));
    // Unity uses a 76-degree vertical FOV. Match the title lens at the handoff.
    FrontRoomsCamera->SetFieldOfView(108.5f);
    FrontRoomsCamera->bOverrideAspectRatioAxisConstraint = true;
    FrontRoomsCamera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PhoneVisuals = CreateDefaultSubobject<UFrontRoomsPhoneVisualsComponent>(TEXT("PhoneVisuals"));
    ChargerShot = CreateDefaultSubobject<UFrontRoomsPhoneChargerShotComponent>(TEXT("ChargerShot"));
    PreviewLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("PreviewInspectionLight"));
    PreviewLight->SetupAttachment(FrontRoomsCamera);
    PreviewLight->SetIntensity(500.0f);
    PreviewLight->SetAttenuationRadius(1000.0f);
    PreviewLight->SetOuterConeAngle(55.0f);
    PreviewLight->SetCastShadows(false);
    PreviewLight->SetVisibility(false);
}

void AFrontRoomsProceduralPreviewCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindAxisKey(EKeys::MouseX, this, &AFrontRoomsProceduralPreviewCharacter::TurnPreview);
    PlayerInputComponent->BindAxisKey(EKeys::MouseY, this, &AFrontRoomsProceduralPreviewCharacter::LookPreview);
    for (int32 Index = PlayerInputComponent->GetNumActionBindings() - 1; Index >= 0; --Index)
    {
        if (PlayerInputComponent->GetActionBinding(Index).GetActionName() == TEXT("Interact"))
            PlayerInputComponent->RemoveActionBinding(Index);
    }
    PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::UsePreviewDoor).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("Interact"), IE_Released, this, &AFrontRoomsProceduralPreviewCharacter::ReleasePreviewUse).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("FrontRoomsPadInteract"), IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::UsePreviewDoor).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("FrontRoomsPadInteract"), IE_Released, this, &AFrontRoomsProceduralPreviewCharacter::ReleasePreviewUse).bExecuteWhenPaused = true;
    for (const FKey& Key : {EKeys::Tab, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Left})
    {
        PlayerInputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::PressPhoneInput).bExecuteWhenPaused = true;
        PlayerInputComponent->BindKey(Key, IE_Released, this, &AFrontRoomsProceduralPreviewCharacter::ReleasePhoneInput).bExecuteWhenPaused = true;
    }
    PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::ShowPhoneMap).bExecuteWhenPaused = true;
    PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::ShowPhoneNotes).bExecuteWhenPaused = true;
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::ShowPhoneDocuments).bExecuteWhenPaused = true;
    for (const FKey& Key : {EKeys::LeftMouseButton, EKeys::RightMouseButton})
    {
        auto& Press = PlayerInputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::PressPhonePointer);
        Press.bExecuteWhenPaused = true;
        Press.bConsumeInput = false;
        auto& Release = PlayerInputComponent->BindKey(Key, IE_Released, this, &AFrontRoomsProceduralPreviewCharacter::ReleasePhonePointer);
        Release.bExecuteWhenPaused = true;
        Release.bConsumeInput = false;
    }
    PlayerInputComponent->BindAction(TEXT("FrontRoomsPadZoom"), IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::PressLandingFullView).bExecuteWhenPaused = true;
    auto& KeyboardZoom = PlayerInputComponent->BindAction(TEXT("FrontRoomsKeyboardZoom"), IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::PressKeyboardCloseUpZoom);
    KeyboardZoom.bExecuteWhenPaused = true;
    KeyboardZoom.bConsumeInput = false;
    PlayerInputComponent->BindKey(EKeys::Android_Back, IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::PressAndroidLandingBack).bExecuteWhenPaused = true;
    for (const FKey& Key : {EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::PageUp, EKeys::PageDown,
        EKeys::Q, EKeys::LeftBracket, EKeys::RightBracket,
        EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top})
    {
        PlayerInputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::HandlePhoneNavigation).bExecuteWhenPaused = true;
    }
    PlayerInputComponent->BindAction(TEXT("FrontRoomsPadCloseUpBack"), IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::CancelReceptionWithBack).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("FrontRoomsPadCloseUpBack"), IE_Released, this,
        &AFrontRoomsProceduralPreviewCharacter::ReleaseReceptionBack).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("FrontRoomsKeyboardCloseUpBack"), IE_Pressed, this,
        &AFrontRoomsProceduralPreviewCharacter::CancelReceptionWithBack).bExecuteWhenPaused = true;
    PlayerInputComponent->BindAction(TEXT("FrontRoomsKeyboardCloseUpBack"), IE_Released, this,
        &AFrontRoomsProceduralPreviewCharacter::ReleaseReceptionBack).bExecuteWhenPaused = true;
    PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AFrontRoomsProceduralPreviewCharacter::CloseReceptionCloseUp).bExecuteWhenPaused = true;
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralPreviewCharacter::AimDoor(FVector Eye, FVector Forward, FHitResult& Hit) const
{
    if (!GetWorld()) return nullptr;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsDoorAim), false, this);
    return GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * AFrontRoomsStreamedDoor::Reach, ECC_Visibility, Query)
        ? Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()) : nullptr;
}

namespace
{
    namespace PhoneHints = frontrooms::migration::phone_hints;

    PhoneHints::Device PhoneHintDevice(const FKey& Key)
    {
        if (!Key.IsValid()) return PhoneHints::Device::None;
        return Key.IsGamepadKey() ? PhoneHints::Device::Pad : PhoneHints::Device::Keyboard;
    }
}

void AFrontRoomsProceduralPreviewCharacter::UsePreviewDoor(FKey Key)
{
    DispatchPreviewUse(true, Key);
}

void AFrontRoomsProceduralPreviewCharacter::DispatchPreviewUse(bool bPhysicalPhoneInput, FKey Key)
{
    const auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>() : nullptr;
    AFrontRoomsProceduralWorld* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
    if (!Runtime || Runtime->IsRelayCaught() || ActiveVault || WindowGlassShot.IsShattered()) return;
    if (const auto* Campaign = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>(); Campaign && Campaign->IsCampaignPaused()) return;
    auto* Tv = GetStationTelevision(Runtime);
    if (Tv && Tv->TryCloseWatch()) return;
    if (CloseLostSheet()) return;
    if (DoorPeek.Close() || DoorPeek.IsPresenting() || ChargerShot->TryCloseShot()) return;
    if (Runtime->GetPhone()->IsRaised())
    {
        if (!bPhysicalPhoneInput || PhoneVisuals->CanUsePhysicalRecords())
            PhoneVisuals->HandleRecordUse(PhoneStillSeconds >= 0.15f,
                bPhysicalPhoneInput ? PhoneHintDevice(Key) : PhoneHints::Device::None);
        return;
    }
    const FVector Eye = FrontRoomsCamera->GetComponentLocation();
    const FVector Forward = FrontRoomsCamera->GetForwardVector();
    FHitResult Hit;
    AFrontRoomsStreamedDoor* Door = AimDoor(Eye, Forward, Hit);
    APlayerController* Player = Cast<APlayerController>(GetController());
    UFrontRoomsReceptionComponent* Gate = Runtime->GetReception();
    if (Gate && (Gate->IsCloseUpOpen() || Gate->IsUnlockInProgress()) && Gate->HandleUse(Player, Eye, Forward, Hit)) return;
    if (BeginDoorPeek(*Runtime,Eye,Forward,Hit)) return;
    if (UFrontRoomsExitInteractionComponent* Exit = Runtime->GetExitInteraction())
    {
        if (Door && Door->IsOpeningLocked() &&
            ((Gate && Gate->IsDoorLocked(Door->GetEdgeKey()) && !Gate->HasKey()) ||
             (Exit->IsDoorLocked(Door->GetEdgeKey()) && !Exit->HasStairKey())))
            Door->ReportLockedAttempt(Eye);
        if (Exit->HandleUse(Player, Eye, Hit)) return;
    }
    if (Gate && Gate->HandleUse(Player, Eye, Forward, Hit)) return;
    if (Runtime->TryRunSideDoorUse(Hit.GetComponent())) return;
    const double Reach = Hit.bBlockingHit ? Hit.Distance : AFrontRoomsStreamedDoor::Reach;
    if (const auto Leaf = Runtime->FindTitleEntranceLeaf(Eye, Forward, Reach))
    {
        Runtime->RattleTitleEntranceLeaf(Leaf.GetValue(), Eye);
        return;
    }
    if (ShowLostSheet(*Runtime, Eye, Forward)) return;
    if (Player && !AimingWindow.IsValid() && Runtime->TryReadOfficeTerminal(*Player, Eye, Forward))
    {
        GetCharacterMovement()->StopMovementImmediately();
        ClearWindowUse();
        return;
    }
    if (!AimingWindow.IsValid() && Runtime->AimDeskPhone(Eye, Forward, this))
    {
        Runtime->TakeDeskPhone();
        return;
    }
    if (Tv && Player && !AimingWindow.IsValid() && !Runtime->RelayInterruptsWatch() &&
        Tv->OpenWatch(*FrontRoomsCamera, *Player, Runtime->GetActorLocation().Z))
    {
        GetCharacterMovement()->StopMovementImmediately();
        ClearWindowUse();
        return;
    }
    if (auto* Window = Cast<AFrontRoomsStreamedWindow>(Hit.GetActor()); Window && BeginWindowUse(*Window, Hit, Eye, Forward)) return;
    if (!Door || Runtime->bBodyDoors)
    {
        auto* Phone = Runtime->GetPhone();
        Phone->TryPresentCharger.BindUObject(this, &AFrontRoomsProceduralPreviewCharacter::PresentPickedUpCharger);
        if (Phone->HandleUse(this, Eye, Forward)) return;
    }
    if (Door && !Runtime->bBodyDoors) Door->TryLegacyUse(GetActorLocation(), bSprinting || SinceSprint <= 0.5f);
}

void AFrontRoomsProceduralWorld::NotifyPlayerDoorLocked(FVector LockPoint, bool bRattle)
{
    const auto* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (auto* Pawn = Player ? Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn()) : nullptr)
        Pawn->NotifyDoorLocked(LockPoint, bRattle);
}

void AFrontRoomsProceduralPreviewCharacter::NotifyDoorLocked(FVector LockPoint, bool bRattle)
{
    if (bRattle)
    {
        DoorCamera.Schedule(LockPoint.X, LockPoint.Y);
        FrontRoomsMobileHaptics::PlayNear(GetWorld(), LockPoint, FrontRoomsMobileHaptics::FMoment::DoorRattle);
    }
    LockedNoticeEnds = GetWorld()->GetTimeSeconds() + 1.5;
}

void AFrontRoomsProceduralPreviewCharacter::CalcCamera(float DeltaSeconds, FMinimalViewInfo& OutView)
{
    Super::CalcCamera(DeltaSeconds, OutView);
    const float Pitch = DoorCamera.PitchDegrees();
    if (!FMath::IsNearlyZero(Pitch))
        OutView.Rotation = (OutView.Rotation.Quaternion() * FRotator(Pitch, 0., 0.).Quaternion()).Rotator();
    DoorPeek.Apply(OutView);
    WindowGlassShot.Apply(OutView);
    UFrontRoomsUnlockShot::Apply(*this, OutView);
    ApplyLandingReadCamera(OutView);
}

void AFrontRoomsProceduralPreviewCharacter::TickDoorCamera(float MapSeconds, float RigSeconds, bool bTickMap, bool bTickRig,
    bool bPlaying)
{
    const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const FVector PlayerAt = GetActorLocation();
    DoorCamera.Tick({PlayerAt.X, PlayerAt.Y, FMath::Min(MapSeconds, .1f), RigSeconds, Motion ? Motion->GetFloat() : 1.f,
        bTickMap, bTickRig, bPlaying});
}

void AFrontRoomsProceduralPreviewCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AFrontRoomsProceduralWorld* Runtime = RuntimeForPlayer();
    if (!Runtime || !IsLocallyControlled()) return;
    const bool bInspectionPreview = !Runtime->bUseAuthoredModules;
    if (PreviewLight->IsVisible() != bInspectionPreview) PreviewLight->SetVisibility(bInspectionPreview);
    if (auto* Player = Cast<AFrontRoomsCampaignController>(GetController())) Player->SubmitGameplayTouchFrame(*this);
    auto* Phone = Runtime->GetPhone();
    auto* Tv = GetStationTelevision(Runtime);
    const bool bRawSprint = IsSprintInputHeld();
    const bool bWinded = IsPlayerWinded();
    if (Runtime->IsRelayCaught())
    {
        Runtime->ResetBodyDoorStep();
        DoorPeek.Reset();
        WindowGlassShot.Reset();
        DoorCamera.Reset();
        UFrontRoomsEnvironmentAudioSubsystem::SetReadingMix(GetWorld(), false, false);
        if (Tv) Tv->AbortWatch();
        Phone->PutAwayForCatch();
        const float RealSeconds = static_cast<float>(FApp::GetDeltaTime());
        Phone->TickPhone({}, 0.f, RealSeconds, false);
        PhoneVisuals->RefreshPhone(Phone, FrontRoomsCamera, Cast<APlayerController>(GetController()),
            true, false, Runtime->GetOpeningFloor(), FrontRoomsProceduralLighting::GetReduceFlashing());
        return;
    }
    if (const auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>(); Mode && Mode->IsCampaignPaused())
    {
        Phone->UpdateSprintInput(bRawSprint, bWinded, false);
        return;
    }
    TurnWithStick();
    if (ActiveVault)
    {
        if (Tv) Tv->AbortWatch();
        Phone->UpdateSprintInput(bRawSprint, bWinded, false);
        TickWindowGlassShot(*Runtime,DeltaSeconds);
        TickWindowVault(DeltaSeconds);
        TickDoorCamera(DeltaSeconds, DeltaSeconds, true, true, true);
        return;
    }

    const float Dt = FMath::Min(DeltaSeconds, 0.25f);
    const float RealDt = static_cast<float>(FApp::GetDeltaTime());
    if (const auto* Door=DoorPeek.Target()) DoorPeek.Tick(RealDt,Runtime->CanPeekDoor(*Door));
    else DoorPeek.Tick(RealDt,false);
    TickWindowGlassShot(*Runtime,DeltaSeconds);
    ChargerShot->TickShot(RealDt);
    TickLostSheetRead(RealDt, *Runtime);
    const FVector Feet = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Eye = FrontRoomsCamera->GetComponentLocation();
    const FVector Forward = FrontRoomsCamera->GetForwardVector();
    APlayerController* Player = Cast<APlayerController>(GetController());
    auto* Gate = Runtime->GetReception();
    auto* Exit = Runtime->GetExitInteraction();
    GetPlayerAudio()->BindPhone(Phone);
    const bool bRelayThreat = Runtime->RelayInterruptsWatch();
    if (Tv && bRelayThreat && Tv->IsWatching()) Tv->TryCloseWatch(true);
    const bool bWatchingTv = Tv && Tv->IsWatching();

    const bool bStill = LastMoveInput.IsNearlyZero() && GetVelocity().SizeSquared2D() < FMath::Square(25.0) &&
        !bWatchingTv && !Gate->IsCloseUpOpen() && !IsReadingCharger() && !Gate->IsUnlockInProgress() && !Exit->IsUnlockInProgress();
    PhoneStillSeconds = bStill ? PhoneStillSeconds + RealDt : 0.0f;
    const bool bReadingPlan = Gate->IsCloseUpOpen();
    const bool bReadingCharger = IsReadingCharger();
    const bool bReadingLostSheet = LostRead.IsValid();
    const bool bCanUsePhone = !DoorPeek.IsOpen() && !WindowGlassShot.IsActive() && !bWatchingTv && !bReadingPlan && !bReadingCharger && !bReadingLostSheet &&
        !Gate->IsUnlockInProgress() && !Exit->IsUnlockInProgress();
    const bool bSetAside = Phone->UpdateSprintInput(bRawSprint, bWinded, bCanUsePhone);
    if (bSetAside) PhoneVisuals->HandleRecordBack();
    const bool bPhoneReader = PhoneVisuals->IsReaderOpen();
    const bool bReadingInWorld = bReadingPlan || bReadingCharger || bReadingLostSheet;
    const bool bReading = bReadingInWorld || bPhoneReader;
    // A terminal holds the world too, by a pause of its own: this tick still comes, and none of the game's clocks may run in it.
    const bool bTerminal = IsReadingTerminal(), bHeld = bReading || bTerminal;
    UFrontRoomsEnvironmentAudioSubsystem::SetReadingMix(GetWorld(), bHeld, bReadingInWorld || bTerminal);
    Runtime->TickLostHelpForPlayer(Player, Feet, Eye, Forward, GetVelocity(), bHeld ? 0.f : DeltaSeconds,
        RealDt, bReading || bWatchingTv, AimingWindow.IsValid() || WindowGlassShot.IsPresenting(), false);
    SyncReadingPause(Player, bReading);
    TickDoorCamera(DeltaSeconds, bReadingInWorld ? RealDt : DeltaSeconds, !bReading, !bPhoneReader, !bReading && !bWatchingTv);
    Phone->TickPhone(Feet, bHeld ? 0.f : DeltaSeconds, RealDt, bCanUsePhone, bPhoneReader);
    const bool bWorldInputHeld = DoorPeek.IsOpen() || WindowGlassShot.MoveLocked() || Gate->IsUnlockInProgress() || Exit->IsUnlockInProgress() || Runtime->IsVestibuleMovementHeld() ||
        (GetController() && GetController()->IsMoveInputIgnored());
    const float MovementDt = bSetAside && Dt <= 0.f ? FMath::Min(RealDt, .25f) : Dt;
    AdvanceAuthoredMovement(MovementDt, Phone->ShouldSlowWorldInput(), bWorldInputHeld, bHeld);
    PhoneVisuals->SetPlayerLost(Runtime->GetLostHelp() && Runtime->GetLostHelp()->LostStage() >= 1);
    PhoneVisuals->RefreshPhone(Phone, FrontRoomsCamera, Player, !bReadingPlan && !bReadingCharger, false, Runtime->GetOpeningFloor(),
        FrontRoomsProceduralLighting::GetReduceFlashing());
    const bool bEffectiveSprint = bSprinting && !Phone->ShouldSlowWorldInput();
    SinceSprint = bEffectiveSprint ? 0.0f : SinceSprint + (bHeld ? 0.f : DeltaSeconds);

    FHitResult Hit;
    const bool bPhoneRaised = Phone->IsRaised();
    AFrontRoomsStreamedDoor* AimedDoor = bPhoneRaised || bWatchingTv ? nullptr : AimDoor(Eye, Forward, Hit);
    Exit->TickPlayer(Player, bHeld ? 0.0f : DeltaSeconds);
    Gate->SetHasPhone(Phone->IsActive());
    Gate->TickPlayer(Player, Eye, Forward, Hit, bHeld ? 0.f : DeltaSeconds, RealDt);
    const bool bActiveInteraction = !bReading && !bWatchingTv && !bPhoneRaised &&
        !Gate->IsUnlockInProgress() && !Exit->IsUnlockInProgress();
    AimedPeek=bActiveInteraction && !DoorPeek.IsPresenting() ? AimDoorPeek(*Runtime,Eye,Forward,Hit) : nullptr;
    const auto WindowPrompt = UpdateWindowUse(bActiveInteraction && !DoorPeek.IsOpen() ? Cast<AFrontRoomsStreamedWindow>(Hit.GetActor()) : nullptr,
        Hit, Eye, DeltaSeconds);
    if (Runtime->bUseReceptionOpening || !WindowPrompt.IsEmpty())
    {
        FText Prompt = Exit->DescribeAim(Eye, Hit);
        if (DoorPeek.IsOpen()) Prompt=NSLOCTEXT("FrontRoomsDoorPeek","Back","E  ·  BACK");
        else if (AimedPeek.IsValid()) Prompt=NSLOCTEXT("FrontRoomsDoorPeek","Peek","E  ·  PEEK");
        if (Prompt.IsEmpty()) Prompt = WindowPrompt;
        const double UseReach = Hit.bBlockingHit ? Hit.Distance : AFrontRoomsStreamedDoor::Reach;
        if (Prompt.IsEmpty() && bActiveInteraction &&
            (GetWorld()->GetTimeSeconds() < LockedNoticeEnds || Runtime->FindTitleEntranceLeaf(Eye, Forward, UseReach)))
            Prompt = NSLOCTEXT("FrontRoomsStationEntrance", "LockedDoor", "LOCKED");
        if (Prompt.IsEmpty() && bActiveInteraction && Player && !AimingWindow.IsValid())
        {
            if (const auto* Terminal = Runtime->AimOfficeTerminal(*Player, Eye, Forward))
            {
                const FStringView Use = Runtime->DescribeTerminalUse(*Terminal);
                Prompt = FText::FromString((Use == TEXTVIEW("HOLD UP THE VISITOR PHONE") ? TEXT("PHONE  ·  ") : TEXT("E  ·  ")) + FString(Use));
            }
            else if (Runtime->AimDeskPhone(Eye, Forward, this)) Prompt = FText::FromString(TEXT("E  ·  TAKE PHONE"));
        }
        if (Prompt.IsEmpty() && bActiveInteraction &&
            (Runtime->AimLandingPrint(Eye, Forward, this) || Runtime->AimLostSheet(Eye, Forward)))
            Prompt = FText::FromString(TEXT("E  ·  READ PLAN"));
        const bool bEligibleTv = Tv && Player && bActiveInteraction && !AimingWindow.IsValid() && !bRelayThreat;
        if (Tv && !bEligibleTv) Tv->ResetWatchAim();
        if (bWatchingTv)
            Prompt = FText::FromString(TEXT("E  ·  BACK"));
        else if (Prompt.IsEmpty() && bEligibleTv && Tv->CanWatch(*FrontRoomsCamera, *Player, Runtime->GetActorLocation().Z))
            Prompt = FText::FromString(TEXT("E  ·  WATCH TV"));
        if (Prompt.IsEmpty() && !bWatchingTv) Prompt = Phone->FindAim(this, Eye, Forward).GetPrompt();
        Gate->UpdateKeyHud(Exit->IsStairKeyReadyForHud(), Runtime->GetOpeningFloor(), RealDt);
        // A terminal that is read has the whole view, and names its own keys.
        Gate->SetWorldPrompt(Player, MoveTemp(Prompt), Exit->IsUnlockInProgress(), bPhoneRaised || bReadingCharger || IsReadingTerminal(),
            VisibleWindowProgress);
    }
    if (DeltaSeconds <= 0.0f || DoorPeek.IsOpen() || WindowGlassShot.MoveLocked() || bHeld ||
        (GetController() && GetController()->IsMoveInputIgnored())) return;

    const FVector Input = (GetActorForwardVector() * LastMoveInput.X + GetActorRightVector() * LastMoveInput.Y).GetClampedToMaxSize(1.0);
    if (auto Vault = Runtime->FindWindowVault(Feet, Input))
    {
        Runtime->ResetBodyDoorStep();
        ClearWindowUse();
        WindowGlassShot.Climb();
        ActiveVault = MoveTemp(Vault);
        FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Foley/Player/Cloth"), ActiveVault->CrossingPoint);
        VaultElapsed = 0.f;
        CameraBeforeVault = FrontRoomsCamera->GetRelativeLocation();
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->SetMovementMode(MOVE_None);
        return;
    }
    if (!Runtime->bBodyDoors) return;
    const float RawTilt = Input.Size();
    const FVector Move = Input * GetCurrentMoveSpeed() * Dt;
    const FVector Direction = Move.GetSafeNormal2D();

    if (AimedDoor && AimedDoor->CanAimBodyPull(Feet, Eye, Hit.ImpactPoint))
    {
        if (PullDoor.Get() != AimedDoor)
        {
            PullDoor = AimedDoor;
            PullLookSeconds = PullBackSeconds = 0.0f;
        }
        PullLookSeconds += Dt;
        if (PullLookSeconds >= 0.30f)
        {
            const bool bIntentionalBack = RawTilt >= 0.2f && Move.Size() / Dt >= 100.0f &&
                FVector::DotProduct(Direction, -Forward) >= FMath::Cos(FMath::DegreesToRadians(40.0f));
            PullBackSeconds = bIntentionalBack ? PullBackSeconds + Dt : 0.0f;
            if (PullBackSeconds + 1.e-5f >= 0.12f && AimedDoor->TryBodyPull(Feet, Eye, Hit.ImpactPoint))
            {
                PullDoor.Reset();
                PullLookSeconds = PullBackSeconds = 0.0f;
                return;
            }
        }
    }
    else
    {
        PullDoor.Reset();
        PullLookSeconds = PullBackSeconds = 0.0f;
    }

}

float AFrontRoomsProceduralPreviewCharacter::AdjustAuthoredMove(const frontrooms::migration::PlayerMoveFrame& Frame,
    float DeltaSeconds, bool bHeld)
{
    using frontrooms::migration::PlayerGait;
    using frontrooms::migration::PlayerMovement;
    auto* Runtime = RuntimeForPlayer();
    if (!Runtime) return 1.f;
    if (!Runtime->bBodyDoors || bHeld)
    {
        Runtime->ResetBodyDoorStep();
        return 1.f;
    }

    const FVector Direction = GetActorForwardVector() * Frame.forward + GetActorRightVector() * Frame.right;
    FFrontRoomsBodyDoorInput Input;
    Input.Feet = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Input.PredictedFeet = Input.Feet + Direction * Frame.speedCm * DeltaSeconds;
    Input.ViewForward = FrontRoomsCamera->GetForwardVector();
    Input.DeltaSeconds = DeltaSeconds;
    Input.RawTilt = LastMoveInput.Size();
    Input.Gait = Frame.gait;
    if (Frame.gait == PlayerGait::Walk && Frame.speedCm < .7f * PlayerMovement::WalkCm) Input.Gait = PlayerGait::Slow;
    Input.bBarge = Frame.gait == PlayerGait::Run || (SinceSprint + DeltaSeconds <= .15f && Frame.speedCm >= 319.f &&
        FVector::DotProduct(Direction, Input.ViewForward) >= FMath::Cos(FMath::DegreesToRadians(70.f)));
    return Runtime->ResolveBodyDoorStep(Input);
}

bool AFrontRoomsProceduralPreviewCharacter::IsReadingCharger() const
{
    return ChargerShot && ChargerShot->IsReading();
}

bool AFrontRoomsProceduralPreviewCharacter::PresentPickedUpCharger(const FTransform& DeskPose)
{
    auto* Runtime = RuntimeForPlayer();
    if (!Runtime || !ChargerShot->BeginShot(Runtime->GetPhone(), FrontRoomsCamera,
        Cast<APlayerController>(GetController()), DeskPose)) return false;
    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Inspect);
    return true;
}

void AFrontRoomsProceduralPreviewCharacter::SyncReadingPause(APlayerController* Player, bool bNeedsPause)
{
    if (APlayerController* Previous = ReadingPauseOwner.Get(); Previous && (Previous != Player || !bNeedsPause))
    {
        Previous->SetPause(false);
        ReadingPauseOwner.Reset();
    }
    if (bNeedsPause && Player && !ReadingPauseOwner.IsValid() && !UGameplayStatics::IsGamePaused(this) && Player->SetPause(true))
    {
        ReadingPauseOwner = Player;
    }
}

void AFrontRoomsProceduralPreviewCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Tv = GetStationTelevision(RuntimeForPlayer())) Tv->AbortWatch();
    CloseLostSheet(true);
    DoorPeek.Reset();
    WindowGlassShot.Reset();
    if (ChargerShot) ChargerShot->ShutdownShot();
    UFrontRoomsEnvironmentAudioSubsystem::SetReadingMix(GetWorld(), false, false);
    SyncReadingPause(nullptr, false);
    Super::EndPlay(Reason);
}

void AFrontRoomsProceduralPreviewCharacter::PressPhoneInput(FKey Key)
{
    if (DoorPeek.IsOpen() || WindowGlassShot.IsActive()) return;
    if (auto* Runtime = RuntimeForPlayer())
    {
        if (const auto* Tv = GetStationTelevision(Runtime); Tv && Tv->IsWatching()) return;
        if (TryPhoneFromLostSheet(*Runtime)) return;
        if (ChargerShot->TryCloseShot() || PhoneVisuals->HandleRecordBack()) return;
        ApplyPhysicalPhoneButton(Key, true, *Runtime->GetPhone());
    }
}

void AFrontRoomsProceduralPreviewCharacter::ReleasePhoneInput(FKey Key)
{
    if (auto* Runtime = RuntimeForPlayer())
        ApplyPhysicalPhoneButton(Key, false, *Runtime->GetPhone());
    else if (const auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>(); Mode && Mode->GetRuntimeWorld())
        Mode->GetRuntimeWorld()->GetPhone()->NoteInputReleased();
}

void AFrontRoomsProceduralPreviewCharacter::ApplyPhysicalPhoneButton(FKey Key, bool bPressed,
    UFrontRoomsPlayerPhoneComponent& Phone)
{
    const bool bWasRaised = Phone.IsRaised();
    Phone.HandlePhoneInput(bPressed, bPressed);
    if (bWasRaised && !Phone.IsRaised() && (Key == EKeys::Tab || Key == EKeys::Gamepad_RightShoulder))
        PhoneVisuals->NotifyPhoneHintUsed(PhoneHintDevice(Key), PhoneHints::Hint::Phone);
    RefreshPhoneGait(&Phone);
}

void AFrontRoomsProceduralPreviewCharacter::PressKeyboardCloseUpZoom(FKey Key)
{
    // The left mouse button still zooms through the original pointer path.
    if (Key != EKeys::LeftMouseButton) ToggleLandingFullView();
}

void AFrontRoomsProceduralPreviewCharacter::PressPhonePointer(FKey Key)
{
    if (Key == EKeys::RightMouseButton)
    {
        if (!HasLandingRead()) PhoneVisuals->BeginPhonePointer();
        return;
    }
    if (ToggleLandingFullView()) return;
    if (PhoneVisuals->CanUsePhysicalRecords()) PhoneVisuals->PressPhonePointer();
}

void AFrontRoomsProceduralPreviewCharacter::ReleasePhonePointer(FKey Key)
{
    if (HasLandingRead()) return;
    if (Key == EKeys::RightMouseButton) PhoneVisuals->EndPhonePointer();
    else PhoneVisuals->ReleasePhonePointer(PhoneStillSeconds >= 0.15f);
}

void AFrontRoomsProceduralPreviewCharacter::HandlePhoneNavigation(FKey Key)
{
    if (!PhoneVisuals->CanUsePhysicalRecords()) return;
    const auto Device = PhoneHintDevice(Key);
    if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown)
        PhoneVisuals->HandleRecordWheel(Key == EKeys::MouseScrollUp ? 1 : -1, Device);
    else if (Key == EKeys::Q || Key == EKeys::Gamepad_FaceButton_Left)
        PhoneVisuals->HandleMapStampCycle(Device);
    else if (Key == EKeys::Gamepad_FaceButton_Top)
        PhoneVisuals->CyclePage(Device);
    else if (Key == EKeys::PageUp || Key == EKeys::PageDown)
        PhoneVisuals->HandleRecordPageStep(Key == EKeys::PageDown ? 1 : -1, Device);
    else if (Key == EKeys::LeftBracket || Key == EKeys::RightBracket ||
        Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right)
        PhoneVisuals->HandleRecordFloorStep(Key == EKeys::RightBracket || Key == EKeys::Gamepad_DPad_Right ? 1 : -1, Device);

}

void AFrontRoomsProceduralPreviewCharacter::ShowPhoneMap()
{
    ShowPhonePage(EFrontRoomsPhonePage::Map);
}

void AFrontRoomsProceduralPreviewCharacter::ShowPhoneNotes()
{
    ShowPhonePage(EFrontRoomsPhonePage::Notes);
}

void AFrontRoomsProceduralPreviewCharacter::ShowPhoneDocuments()
{
    ShowPhonePage(EFrontRoomsPhonePage::Documents);
}

void AFrontRoomsProceduralPreviewCharacter::ShowPhonePage(EFrontRoomsPhonePage Page)
{
    if (PhoneVisuals->CanUsePhysicalRecords()) PhoneVisuals->SetPage(Page, PhoneHints::Device::Keyboard);
}

void AFrontRoomsProceduralPreviewCharacter::RefreshPhoneGait(const UFrontRoomsPlayerPhoneComponent* InPhone)
{
    GetCharacterMovement()->MaxWalkSpeed = InPhone->ShouldSlowWorldInput() ? WalkSpeed * 0.45f :
        (bSprinting ? SprintSpeed : WalkSpeed);
}

namespace
{
    /** The degrees that the engine makes of one unit of mouse input. A close-up turns by the same ones as the view would. */
    FVector2f MouseDegrees(const AController* Controller)
    {
        PRAGMA_DISABLE_DEPRECATION_WARNINGS     // the project keeps the engine's old scales, see DefaultInput.ini
        const auto* Player=Cast<APlayerController>(Controller);
        return Player ? FVector2f(Player->GetDeprecatedInputYawScale(),Player->GetDeprecatedInputPitchScale()) : FVector2f::ZeroVector;
        PRAGMA_ENABLE_DEPRECATION_WARNINGS
    }
}

void AFrontRoomsProceduralPreviewCharacter::TurnPreview(float Value)
{
    const float Degrees=Value*PreviewLookScale()*MouseDegrees(GetController()).X;
    if (DoorPeek.Look(FVector2D(Degrees,0.)) || WindowGlassShot.CaptureLook(Degrees)) return;
    if (!PhoneVisuals->MovePhonePointer(FVector2D(Value, 0)))
        AddControllerYawInput(Value * PreviewLookScale());
}

void AFrontRoomsProceduralPreviewCharacter::ApplyControlPreferences(float Scale, bool bInvert, bool bTapToBreak)
{
    LookPreference = FMath::Clamp(Scale, .25f, 2.f);
    bInvertPitch = bInvert;
    bTapWindows = bTapToBreak;
}

void AFrontRoomsProceduralPreviewCharacter::LookPreview(float Value)
{
    const float Pitch=(bInvertPitch ? Value : -Value)*PreviewLookScale()*FrontRoomsLookPreferences::VerticalScale();
    const float Degrees=Pitch*MouseDegrees(GetController()).Y;
    if (DoorPeek.Look(FVector2D(0.,Degrees)) || WindowGlassShot.CaptureLook(Degrees)) return;
    if (!PhoneVisuals->MovePhonePointer(FVector2D(0, Value)))
        AddControllerPitchInput(Pitch);
}

AFrontRoomsProceduralWorld* AFrontRoomsProceduralPreviewCharacter::RuntimeForPlayer() const
{
    const auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>() : nullptr;
    if (const auto* Campaign = Cast<AFrontRoomsCampaignMode>(Mode); Campaign && Campaign->IsCampaignPaused()) return nullptr;
    return Mode ? Mode->GetRuntimeWorld() : nullptr;
}

float AFrontRoomsProceduralPreviewCharacter::PreviewLookScale() const
{
    const auto* Runtime = RuntimeForPlayer();
    if (HasLandingRead() || IsReadingCharger() || (PhoneVisuals && PhoneVisuals->IsReaderOpen())) return 0.0f;
    if (!Runtime) return 1.0f;
    const auto* Gate = Runtime->GetReception();
    const auto* Exit = Runtime->GetExitInteraction();
    return LookPreference * FMath::Min(Gate && Gate->IsActive() ? Gate->GetLookScale() : 1.0f, Exit ? Exit->GetLookScale() : 1.0f);
}

void AFrontRoomsProceduralPreviewCharacter::MoveForward(float Value)
{
    const auto* Runtime = RuntimeForPlayer();
    const UFrontRoomsReceptionComponent* Gate = Runtime ? Runtime->GetReception() : nullptr;
    Super::MoveForward(ActiveVault || IsReadingCharger() || (PhoneVisuals && PhoneVisuals->IsReaderOpen()) || (Value < 0 && (bPhoneBackLatched || (Gate && Gate->IsBackLatched()))) ? 0.0f : Value);
}

void AFrontRoomsProceduralPreviewCharacter::MoveRight(float Value)
{
    Super::MoveRight(ActiveVault || IsReadingCharger() || (PhoneVisuals && PhoneVisuals->IsReaderOpen()) ? 0.0f : Value);
}

void AFrontRoomsProceduralPreviewCharacter::CancelReceptionWithBack(FKey Key)
{
    if (const auto* Campaign = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>(); Campaign && Campaign->IsCampaignPaused()) return;
    if (DoorPeek.Close()) return;
    if (auto* Tv = GetStationTelevision(RuntimeForPlayer()); Tv && Tv->IsWatching() && Tv->TryCloseWatch()) return;
    if (CloseLostSheet()) { bPhoneBackLatched = true; return; }
    if (ChargerShot->TryCloseShot() || (PhoneVisuals->CanUsePhysicalRecords() &&
        (PhoneVisuals->HandleRecordBack(PhoneHintDevice(Key)) || PhoneVisuals->HandleMapStampCancel())))
    {
        bPhoneBackLatched = true;
        return;
    }
    if (auto* Runtime = RuntimeForPlayer())
    {
        if (auto* Gate = Runtime->GetReception(); Gate && Gate->HandleBack()) return;
        if (auto* Exit = Runtime->GetExitInteraction()) Exit->HandleBack();
    }
}

void AFrontRoomsProceduralPreviewCharacter::ReleaseReceptionBack()
{
    bPhoneBackLatched = false;
    if (auto* Runtime = RuntimeForPlayer())
        if (auto* Gate = Runtime->GetReception()) Gate->ReleaseBack();
}

void AFrontRoomsProceduralPreviewCharacter::CloseReceptionCloseUp()
{
    auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>();
    auto* Player = Cast<APlayerController>(GetController());
    if (Mode && Player && Mode->IsCampaignPaused())
    {
        Mode->ToggleCampaignPause(*Player);
        return;
    }
    if (DoorPeek.Close()) return;
    if (auto* Tv = GetStationTelevision(RuntimeForPlayer()); Tv && Tv->IsWatching() && Tv->TryCloseWatch()) return;
    if (CloseLostSheet()) return;
    if (ChargerShot->TryCloseShot() ||
        (PhoneVisuals->CanUsePhysicalRecords() && PhoneVisuals->HandleRecordBack())) return;
    if (auto* Runtime = RuntimeForPlayer())
        if (auto* Gate = Runtime->GetReception(); Gate && Gate->HandleEscape()) return;
    if (Mode && Player) Mode->ToggleCampaignPause(*Player);
}

AFrontRoomsReceptionPreviewMode::AFrontRoomsReceptionPreviewMode()
{
    bReceptionPreview = true;
    PreviewSeed = 20656951;
}

AFrontRoomsExitPreviewMode::AFrontRoomsExitPreviewMode()
{
    bExitPreview = true;
}

AFrontRoomsProceduralPreviewMode::AFrontRoomsProceduralPreviewMode()
{
    DefaultPawnClass = AFrontRoomsProceduralPreviewCharacter::StaticClass();
}

void AFrontRoomsProceduralPreviewMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const FString SeedOption = UGameplayStatics::ParseOption(Options, TEXT("Seed"));
    int32 Override = 0;
    bHasSeedOverride = !SeedOption.IsEmpty() && LexTryParseString(Override, *SeedOption);
    if (bHasSeedOverride) PreviewSeed = Override;
}

void AFrontRoomsProceduralPreviewMode::StartPlay()
{
    EnsureRuntimeWorld();
    Super::StartPlay();
}

AActor* AFrontRoomsProceduralPreviewMode::ChoosePlayerStart_Implementation(AController* Player)
{
    EnsureRuntimeWorld();
    return RuntimeStart ? RuntimeStart.Get() : Super::ChoosePlayerStart_Implementation(Player);
}

void AFrontRoomsProceduralPreviewMode::DiscardUnstartedRuntime()
{
    if (!RuntimeStart && RuntimeWorld)
    {
        RuntimeWorld->Destroy();
        RuntimeWorld = nullptr;
    }
}

void AFrontRoomsProceduralPreviewMode::AdoptPreparedTitleWorld(AFrontRoomsProceduralWorld& World)
{
    if (!RuntimeWorld)
    {
        World.SetOwner(this);
        RuntimeWorld = &World;
    }
}

bool AFrontRoomsProceduralPreviewMode::EnsureRuntimeWorld()
{
    if (RuntimeStart) return true;
    UWorld* World = GetWorld();
    if (!World || !CanCreateRuntimeWorld()) return false;
    FR_STREAM_TIMER(EnsureRuntimeWorld);

    if (!RuntimeWorld)
    {
        for (TActorIterator<AFrontRoomsProceduralWorld> It(World); It; ++It)
        {
            if ((*It)->ActorHasTag(TEXT("FrontRooms.TitleWarmLamps"))) continue;
            RuntimeWorld = *It;
            break;
        }
        if (RuntimeWorld && bHasSeedOverride) RuntimeWorld->SetMapSeed(PreviewSeed);
        if (!RuntimeWorld)
        {
            const FTransform Transform = FTransform::Identity;
            RuntimeWorld = World->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(), Transform,
                this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (!RuntimeWorld) return false;
            RuntimeWorld->Seed = PreviewSeed;
            RuntimeWorld->bUseAuthoredModules = true;
            RuntimeWorld->bUseReceptionOpening = bReceptionPreview;
            RuntimeWorld->bUseExitSequence = bExitPreview;
            RuntimeWorld->Rules = FFrontRoomsGameRules::Current();
            if (!bExitPreview)
            {
                // Without the EXIT there is no stair key, and the newer reception lets nobody out without one.
                auto& Rules = RuntimeWorld->Rules;
                Rules.bOneDoor = Rules.bDeskTerminal = Rules.bRaiseSignsIn = Rules.bHallScene = false;
            }
            ConfigureRuntimeWorld(*RuntimeWorld);
            RuntimeWorld->FinishSpawning(Transform);
        }
    }

    if (!RuntimeWorld->PrepareOpening()) return false;
    const FVector Start = RuntimeWorld->GetPreviewSpawnWorldLocation();
    if (!RuntimeWorld->ContinueAt(Start) && !RuntimeWorld->RefreshAtWorldLocation(Start)) return false;

    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    RuntimeStart = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Start, RuntimeWorld->GetActorRotation(), Params);
    return IsValid(RuntimeStart);
}
