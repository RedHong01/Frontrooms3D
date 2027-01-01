#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsStationPaperDateOverlay.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsPlanningZoneVisits.hpp"
#include "Engine/World.h"
#include "../../../UnrealCore/FrontRoomsVestibuleSeed.hpp"
#include "../../../UnrealCore/FrontRoomsTerminalDeck.hpp"
#include "../../../UnrealCore/FrontRoomsTitleStartStrip.hpp"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsFurniturePileRuntime.h"
#include "FrontRoomsOfficeDressingRuntime.h"
#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsProceduralStreaming.h"
#include "FrontRoomsRoomAssets.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsSurfaceBinding.h"

namespace
{
    using namespace frontrooms::migration;

    bool IsWalkable(EdgeKind Kind)
    {
        return Kind != EdgeKind::Wall && Kind != EdgeKind::Window;
    }

    bool IsCrossCorridor(MapGenerator& Generator, const StartGroupPlan& Plan)
    {
        Plan.carve.InstallBorders(Generator);
        const GridCoord Front = Plan.layout.front;
        const GridCoord Coord = MapGenerator::ChunkOf(Front);
        const GridCoord Base = MapGenerator::Cell(Coord, 0, 0);
        const int32 X = Front.x - Base.x;
        const int32 Y = Front.y - Base.y;
        ChunkSnapshot Chunk = Generator.Generate(Coord);
        Plan.carve.Apply(Generator, Chunk);
        const EdgeKind West = X == 0 ? Chunk.west[Y] : Chunk.east[LocalIndex(X - 1, Y)];
        return IsWalkable(West) && IsWalkable(Chunk.east[LocalIndex(X, Y)]);
    }

    FVector LocalDoorPoint(GridCoord Door)
    {
        constexpr double CellCentimetres = MapConstants::CellSizeMeters * 100.0;
        return FVector(Door.y * CellCentimetres, (Door.x + 0.5) * CellCentimetres, 0);
    }

    FFrontRoomsDoorEdgeKey OpeningEdge(GridCoord A, GridCoord B)
    {
        return {FIntPoint(FMath::Min(A.x, B.x), FMath::Min(A.y, B.y)), A.x == B.x};
    }

    // The title has time for this. Later every room would wait for the disk whenever it places a kit for the first time.
    void LoadKitsAhead(const FFrontRoomsModuleCatalog& Catalog)
    {
        TArray<FSoftObjectPath> Kits;
        for (const auto& Prop : Catalog.PropKits) Kits.Add(Prop.Value.Mesh);
        if (const auto* Piles = FrontRoomsFurniturePileRuntime::FCatalog::Shared()) Kits.Append(Piles->GetMeshes());
        FFrontRoomsStationEnvironmentData Lower;
        FString Error;
        if (FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::LowerPath(), Lower, Error, true))
            for (const auto& Prop : Lower.Catalog.PropKits) Kits.Add(Prop.Value.Mesh);
        FrontRoomsRoomAssets::LoadAhead(Kits);
        FrontRoomsRoomAssets::LoadOfficeAhead(GetFrontRoomsOfficeKits());
        FrontRoomsRoomAssets::LoadBuildingAhead();
    }
}

void FFrontRoomsOpeningState::PlanAhead(const TSharedPtr<const FFrontRoomsModuleCatalog>& Catalog, int32 Tier, int32 LiveTier,
    bool bZones, bool bExitOnFoot)
{
    const WalkableStairExit& Exit = *Reservation.exit;
    // As soon as the next floor has its seed, its EXIT and its station can be planned as well.
    const auto PlanFrom = [&](auto SeedTask)
    {
        const FFrontRoomsLowerFloorPlan::FQuestion Question{0, Tier, LiveTier, Exit.area, Exit.NextDoor(), bVestibuleRun, false, bZones};
        NextFloorPlan = UE::Tasks::Launch(TEXT("FrontRoomsNextFloorPlan"),
            [Asked = Question, Catalog, Station = LowerStationData, SeedTask]() mutable
            {
                Asked.Seed = SeedTask.GetResult().seed;
                return FFrontRoomsLowerFloorPlan(Asked, *Catalog, MoveTemp(Station));
            }, UE::Tasks::Prerequisites(SeedTask));
    };
    // Up to 256 tries of a quarter of a millisecond. The door takes longer to fall shut.
    if (OutgoingVestibule)
    {
        NextVestibuleFloor = UE::Tasks::Launch(TEXT("FrontRoomsNextFloor"),
            [Catalog, RunSeed = Seed, Next = Floor + 1, Cell = Exit.exit, Tier, bExitOnFoot]
            {
                return PlanVestibuleFloorSeed(Catalog->Settings(RunSeed), Catalog->Modules, RunSeed, Next, Cell, Tier, bExitOnFoot);
            });
        PlanFrom(NextVestibuleFloor);
    }
    else
    {
        NextStairFloor = UE::Tasks::Launch(TEXT("FrontRoomsNextFloor"),
            [Catalog, RunSeed = Seed, Next = Floor + 1, Cell = Exit.exit, Tier, bExitOnFoot]
            {
                return PlanStairFloorSeed(Catalog->Settings(RunSeed), Catalog->Modules, RunSeed, Next, Cell, Tier, bExitOnFoot);
            });
        PlanFrom(NextStairFloor);
    }
}

bool AFrontRoomsProceduralWorld::EnsureModuleCatalog()
{
    if ((bUseAuthoredModules || bUseReceptionOpening) && !bCheckedModuleCatalog)
    {
        bCheckedModuleCatalog = true;
        const TSharedRef<FFrontRoomsModuleCatalog> Loaded = MakeShared<FFrontRoomsModuleCatalog>();
        FString Error;
        if (FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), *Loaded, Error))
        {
            Loaded->Generation.doorRooms = Rules.bDoorRooms;
            ModuleCatalog = Loaded;
            if (bPreparingTitleSlot) LoadKitsAhead(*Loaded);
        }
        else
            UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
    }
    return (!bUseAuthoredModules && !bUseReceptionOpening) || ModuleCatalog.IsValid();
}

void AFrontRoomsProceduralWorld::ConfigureTitleHandoff(FVector Eye, float DoorNorth, float RearNorth, FVector Parking)
{
    check(!Opening);
    TitleEntrance = FTitleEntrance{Eye, DoorNorth, RearNorth, Parking};
    bPreparingTitleSlot = !Parking.IsNearlyZero();
}

bool AFrontRoomsProceduralWorld::AdvanceTitlePrebuild()
{
    return bPreparingTitleSlot && PrepareOpening() && RefreshAtWorldLocation(GetPreviewSpawnWorldLocation());
}

bool AFrontRoomsProceduralWorld::AreTitleWarmDoorsReady() const
{
    if (!bPreparingTitleSlot || !Opening || !Opening->Entrance.AreMeshProxiesReady()) return false;
    for (const auto& Edge : Opening->ReceptionEdges)
    {
        const auto* Door = FindLoadedDoor(Edge);
        if (!Door) return false;
        TInlineComponentArray<UStaticMeshComponent*> Meshes;
        Door->GetComponents(Meshes);
        bool bHasVisibleMesh = false;
        for (auto* Mesh : Meshes)
        {
            if (!Mesh->IsVisible() || !Mesh->GetStaticMesh()) continue;
            bHasVisibleMesh = true;
            if (Mesh->CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest) ||
                !Mesh->GetSceneProxy()) return false;
        }
        if (!bHasVisibleMesh) return false;
    }
    return true;
}

bool AFrontRoomsProceduralWorld::ActivateTitlePrebuild(FVector Eye, float DoorNorth, float RearNorth)
{
    const int32 Side = 2 * ChunkRadius + 1;
    if (!bPreparingTitleSlot || !TitleEntrance || !Opening || !bHasActiveChunk ||
        GetLoadedChunkCount() != Side * Side) return false;

    constexpr double TileCm = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
    constexpr double ChunkCm = frontrooms::migration::MapConstants::ChunkSizeMeters * 100.;
    constexpr double PrintLatticeCm = 600.;
    const auto OnPrintLattice = [](double Cm)
    {
        const double Steps = Cm / PrintLatticeCm;
        return FMath::IsFinite(Steps) && FMath::IsNearlyEqual(Steps, FMath::RoundToDouble(Steps), .0001);
    };

    const auto& Layout = Opening->Plan.layout;
    const double OfferedSpan = static_cast<double>(DoorNorth) - RearNorth;
    if (Eye.ContainsNaN() || !FMath::IsFinite(OfferedSpan) || OfferedSpan <= 0. ||
        OfferedSpan > Layout.strip.h * TileCm || Eye.X < RearNorth || Eye.X > DoorNorth) return false;

    // Match the actual offered door to the retained plan's anchor on the print lattice.
    const FVector ParkedDoor = GetActorTransform().TransformPosition(LocalDoorPoint(Layout.door));
    const FVector ExpectedParkedDoor = FVector(TitleEntrance->DoorNorth, TitleEntrance->Eye.Y, 0.) + TitleEntrance->Parking;
    const FVector Shift(DoorNorth - ParkedDoor.X, Eye.Y - ParkedDoor.Y, 0.);
    if (!ParkedDoor.Equals(ExpectedParkedDoor, .01) || !OnPrintLattice(Shift.X) || !OnPrintLattice(Shift.Y)) return false;

    // The actual crawl eye may be in a loaded neighbouring chunk. Keep the old centre until the
    // normal first streaming refresh can retain the overlap and build the missing row.
    const FVector Local = GetActorTransform().InverseTransformPosition(Eye - Shift);
    const double East = Local.Y / ChunkCm, North = Local.X / ChunkCm;
    if (!FMath::IsFinite(East) || !FMath::IsFinite(North) || East < ActiveChunk.X - ChunkRadius ||
        East >= ActiveChunk.X + ChunkRadius + 1. || North < ActiveChunk.Y - ChunkRadius ||
        North >= ActiveChunk.Y + ChunkRadius + 1. ||
        !Chunks.Contains(FIntPoint(FMath::FloorToInt32(East), FMath::FloorToInt32(North)))) return false;

    FR_STREAM_TIMER(ShiftTitleWorld);
    AddActorWorldOffset(Shift, false, nullptr, ETeleportType::TeleportPhysics);
    ShiftFrontRoomsStationEnvironment(Opening->Station, Shift);
    if (auto* Detail = GetWorld()->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>()) Detail->ForgetView();
    TitleEntrance->Eye = Eye;
    TitleEntrance->DoorNorth = DoorNorth;
    TitleEntrance->RearNorth = RearNorth;
    TitleEntrance->Parking = FVector::ZeroVector;
    bPreparingTitleSlot = false;
    Tags.Remove(TEXT("FrontRooms.TitleWarmLamps"));
    // The title drew these lamps lit. From here on those by the entrance wait for its doors, as on a floor that is put up in place.
    for (auto& Entry : Chunks)
        for (auto& Fixture : Entry.Value.Lighting.Fixtures)
        {
            Fixture.StartGroup = Opening->StartLampGroup(Fixture.Cell, Fixture.Range);
            Fixture.StartGain = Opening->StartLampGain(Fixture.StartGroup);
        }
    bFollowPlayer = true;
    SetActorTickEnabled(true);
    return true;
}

bool AFrontRoomsProceduralWorld::PrepareOpening()
{
    if (Opening && (!bUseReceptionOpening || Opening->Seed != Seed)) ResetOpening();
    if (!bUseReceptionOpening || Opening) return true;
    if (!EnsureModuleCatalog()) return false;
    FR_STREAM_TIMER(PrepareOpening);

    FString Error;
    FFrontRoomsStationEnvironmentData Data;
    if (!FFrontRoomsStationEnvironmentData::Load(Rules.bDeskTerminal ? FFrontRoomsStationEnvironmentData::FirstRoomPath() :
        FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms station inputs: %s"), *Error);
        return false;
    }

    const auto StationTemplate = MakeStartGroupTemplate(Data.Catalog.Modules.front());
    if (!StationTemplate) return false;
    constexpr double Tile = MapConstants::CellSizeMeters * 100.0;
    const GridCoord TerminalDoorWorldCell = TitleEntrance ?
        GridCoord{FMath::FloorToInt32(TitleEntrance->Eye.Y / Tile), FMath::RoundToInt32(TitleEntrance->DoorNorth / Tile)} :
        GridCoord{85, 2};
    MapGenerator Generator(ModuleCatalog->Settings(Seed), ModuleCatalog->Modules);
    PlanningZoneVisits Visits;
    PlanningZoneVisits* Trace = WantsRunRooms() ? &Visits : nullptr;
    auto Plan = PlanStartGroup(Generator, *StationTemplate, TerminalDoorWorldCell, 20, Trace, Rules.bStartGallery);
    if (!Plan || (Data.bReceptionDoors && !Plan->SetReceptionDoors(true, Rules.bOneDoor)))
    {
        UE_LOG(LogTemp, Error, TEXT("No usable Floor 1 start group for seed %d."), Seed);
        return false;
    }

    if (TitleEntrance)
    {
        SetActorLocation(FVector(Plan->root.y * Tile, Plan->root.x * Tile, 0) + TitleEntrance->Parking, false, nullptr, ETeleportType::TeleportPhysics);
        const int32 Rows = FMath::RoundToInt32((TitleEntrance->DoorNorth - TitleEntrance->RearNorth) / Tile);
        Plan->layout.strip.y = Plan->layout.door.y - Rows;
        Plan->layout.strip.h = Rows;
    }

    TSharedRef<FFrontRoomsOpeningState> State = MakeShared<FFrontRoomsOpeningState>();
    State->Seed = Seed;
    State->FloorSeed = Seed;
    State->ExitAudioRandom.GenerateNewSeed();
    State->Plan = MoveTemp(*Plan);
    const StartGroupLayout& Layout = State->Plan.layout;
    if (!Data.Catalog.Modules.empty())
    {
        for (const auto& Marker : Data.Catalog.Modules.front().markers)
        {
            if (Marker.kind != ModuleMarkerKind::StationBeacon) continue;
            State->StationBeacon = GridCoord{Layout.station.x + FMath::FloorToInt32(Marker.x / MapConstants::CellSizeMeters),
                Layout.station.y + FMath::FloorToInt32(Marker.z / MapConstants::CellSizeMeters)};
            break;
        }
    }
    State->Entry = OpeningEdge(Layout.door, {Layout.door.x, Layout.door.y - 1});
    State->ReceptionEdges = {OpeningEdge(Layout.e1In, Layout.e1Out)};
    TOptional<FFrontRoomsDoorEdgeKey> SideDoor;
    if (!Rules.bOneDoor) SideDoor = State->ReceptionEdges.Add_GetRef(OpeningEdge(Layout.e2In, Layout.e2Out));
    State->ExitEdge = OpeningEdge(Layout.front, Layout.exit);

    Phone->StartPhoneRun();
    const GridCoord Glass = Layout.GalleryWindowIn();
    if (!BuildFrontRoomsStationEnvironment(*this, *SceneRoot, Data,
            FIntPoint(Layout.station.x, Layout.station.y), State->Station, TitleEntrance.IsSet(),
            Layout.HasGallery() ? TOptional<FIntPoint>(FIntPoint(Glass.x, Glass.y)) : TOptional<FIntPoint>(),
            Rules.bOneDoor, Rules.bDeskTerminal) ||
        !State->Entrance.Build(*this, *SceneRoot, LocalDoorPoint(Layout.door)) ||
        (Data.bReceptionDoors && !Reception->StartReception(State->ReceptionEdges[0], SideDoor,
            Data.bReceptionReadGate && !Rules.bDeskTerminal && !FParse::Param(FCommandLine::Get(), TEXT("readGateOff")),
            Data.ReceptionReadMode != 0 || FParse::Param(FCommandLine::Get(), TEXT("readGateLook")),
            Data.ReceptionReadRepeat != 0 || FParse::Param(FCommandLine::Get(), TEXT("readGateEveryRun")), bBodyDoors)))
    {
        DestroyFrontRoomsStationEnvironment(*this, State->Station);
        State->Entrance.Destroy(*this);
        Reception->ResetReception();
        Phone->EndPhoneRun();
        UE_LOG(LogTemp, Error, TEXT("Could not build the Floor 1 reception for seed %d."), Seed);
        return false;
    }

    if (bUseExitSequence)
    {
        const RoomModuleData& AuthoredStation = Data.Catalog.Modules.front();
        const bool bFloorKey = std::any_of(AuthoredStation.markers.begin(), AuthoredStation.markers.end(),
            [](const ModuleMarker& Marker) { return Marker.kind == ModuleMarkerKind::KeySpot; });
        const FTransform ExitThreshold = FTransform(LocalDoorPoint(Layout.exit)) * GetActorTransform();
        State->StairExit = PlanWalkableStairExit(Generator, State->Plan, nullptr, Trace);
        State->Reservation.exit = State->StairExit;
        bool bStairBuilt = State->StairExit && ShellCube &&
            State->Stair.Build(*this, *SceneRoot, *ShellCube, ExitThreshold, MapConstants::CeilingMeters(ZoneHeight::Standard), State->Floor);
        if (!bStairBuilt)
        {
            State->bVestibuleRun = State->StairExit.has_value();
            bStairBuilt = BuildOutgoingVestibule(*State, Layout.exit, ExitThreshold);
        }
        if (!bStairBuilt || !BuildFrontRoomsExitEnvironment(*this, *SceneRoot, State->Station.FloorKeyPose, ExitThreshold,
            IsCrossCorridor(Generator, State->Plan), State->ExitEnvironment))
        {
            State->Stair.Destroy(*this);
            if (State->OutgoingVestibule) State->OutgoingVestibule->Scene.Destroy(*this);
            DestroyFrontRoomsExitEnvironment(*this, State->ExitEnvironment);
            DestroyFrontRoomsStationEnvironment(*this, State->Station);
            State->Entrance.Destroy(*this);
            Reception->ResetReception();
            Phone->EndPhoneRun();
        UE_LOG(LogTemp, Error, TEXT("Could not build the Floor 1 EXIT and stair key for seed %d."), Seed);
            return false;
        }
        ExitInteraction->StartExit(State->ExitEdge, bFloorKey, bBodyDoors);
        ExitInteraction->SetStairKeyTargets(State->ExitEnvironment.StairKeyTarget.Get(),
            State->ExitEnvironment.StairKeyPresentation.Get(), State->Station.TakePoint(GetActorLocation().Z));
    }

    const bool bExitLocked = ExitInteraction->IsDoorLocked(State->ExitEdge);
    State->Station.PlacardGlow.SelectStationSheet(bExitLocked);
    Reception->SetTargets(State->Station.PlacardPose, State->Station.PlacardTarget.Get(),
        State->Station.KeyTarget.Get(), State->Station.KeyPresentation.Get());
    Reception->SetPlanArtwork(State->Station.PlacardAnchor, State->Station.PlacardGlow.GetMaterial(), bExitLocked);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms opening generated: seed %d, root %d,%d, door %d,%d, station props %d"),
        Seed, State->Plan.root.x, State->Plan.root.y, Layout.door.x, Layout.door.y, State->Station.AuthoredPropsBuilt);
    Opening = State;
    RefreshStationPaperDateStamp(FDateTime::Now());
    if (Trace)
    {
        PrepareRunRooms(false);
        for (const auto& Visit : Visits.Ordered()) MeetRunZone(Visit.zone, Visit.tier);
    }
    OfficeTerminalDeck = MakeShared<frontrooms::migration::terminal::Deck>(Seed);
    OfficeTerminalSequence = 0;
    if (Rules.bDeskTerminal) OpenDesk();
    if (Rules.bHallScene) OpenHall();
    return true;
}

void AFrontRoomsProceduralWorld::ResetOpening()
{
    if (Stream) Stream->Clear();
    ResetBodyDoorStep();
    ResetLostHelp();
    ResetRelay(true);
    RuntimeRunRooms.Reset();
    OfficeTerminalDeck.Reset();
    if (!Opening) return;
    CloseHall();
    CloseDesk();
    FrontRoomsAudioBridge::StopVoice(Opening->ExitAirLeak);
    Phone->EndPhoneRun();
    ExitInteraction->ResetExit();
    Reception->ResetReception();
    Opening->Stair.Destroy(*this);
    if (Opening->Incoming) Opening->Incoming->Scene.Destroy(*this);
    if (Opening->IncomingVestibule) Opening->IncomingVestibule->Scene.Destroy(*this);
    if (Opening->OutgoingVestibule) Opening->OutgoingVestibule->Scene.Destroy(*this);
    DestroyFrontRoomsExitEnvironment(*this, Opening->ExitEnvironment);
    DestroyFrontRoomsStationEnvironment(*this, Opening->Station);
    Opening->Entrance.Destroy(*this);
    Opening->Landing.Destroy(*this);
    Opening.Reset();
}

void AFrontRoomsProceduralWorld::SyncReceptionDoors()
{
    if (!Opening) return;
    for (const FFrontRoomsDoorEdgeKey& Key : Opening->ReceptionEdges)
        if (AFrontRoomsStreamedDoor* Door = FindLoadedDoor(Key)) Door->SetOpeningLock(Reception->IsDoorLocked(Key), true);
}

void AFrontRoomsProceduralWorld::SyncExitDoor(bool bLocked)
{
    if (!Opening) return;
    if (AFrontRoomsStreamedDoor* Door = FindLoadedDoor(Opening->ExitEdge)) Door->SetOpeningLock(bLocked, true);
}

void AFrontRoomsProceduralWorld::CrackOpeningDoor(FFrontRoomsDoorEdgeKey Edge, FVector Feet, bool bBodyMode)
{
    if (AFrontRoomsStreamedDoor* Door = FindLoadedDoor(Edge)) Door->CrackAfterKeyTurn(Feet, bBodyMode);
}

FFrontRoomsDoorEdgeKey AFrontRoomsProceduralWorld::GetReceptionEdge(int32 Which) const
{
    return Opening && Opening->ReceptionEdges.IsValidIndex(Which) ? Opening->ReceptionEdges[Which] : FFrontRoomsDoorEdgeKey{};
}

FVector AFrontRoomsProceduralWorld::GetEntranceWorldLocation() const
{
    return Opening ? GetActorTransform().TransformPosition(LocalDoorPoint(Opening->Plan.layout.door)) : GetActorLocation();
}

void AFrontRoomsProceduralWorld::UpdateOpeningEntrance(FVector WorldFeet, float DeltaSeconds)
{
    if (!Opening || Opening->Floor != 1 || Opening->bTitleStartAreaReturned) return;
    const FVector LocalFeet = GetActorTransform().InverseTransformPosition(WorldFeet);
    auto& Entrance = Opening->Entrance;
    const bool bWasOpening = Entrance.HasStartedOpening();
    Entrance.Update(LocalFeet, DeltaSeconds);
    constexpr double CellCm = MapConstants::CellSizeMeters * 100.0;
    const bool bInside = Opening->StartLampArea().Contains(
        FMath::FloorToInt32(LocalFeet.Y / CellCm), FMath::FloorToInt32(LocalFeet.X / CellCm));
    Opening->TickStartLamps(DeltaSeconds, bInside, bWasOpening, Entrance.IsSealed());
}

bool AFrontRoomsProceduralWorld::IsEntrancePassable() const
{
    return Opening && Opening->Entrance.IsPassable();
}

bool AFrontRoomsProceduralWorld::IsEntranceLightGateOpen() const
{
    return Opening && Opening->Entrance.IsLightGateOpen();
}

bool AFrontRoomsProceduralWorld::IsEntranceSealed() const
{
    return Opening && (Opening->bTitleStartAreaReturned || Opening->Entrance.IsSealed());
}

bool AFrontRoomsProceduralWorld::IsTitleStartAreaBuilt() const
{
    if (!TitleEntrance || !Opening || Opening->Floor != 1 || Opening->bTitleStartAreaReturned) return false;
    const auto Touches = [this](FIntPoint Coord)
    {
        return frontrooms::title_start_strip::TouchesChunk(Opening->Plan.layout.strip, {Coord.X, Coord.Y});
    };
    for (const auto& Entry : Chunks)
        if (Touches(Entry.Key) && (!Stream || Stream->Stays(Entry.Key))) return true;
    return Stream && Stream->Waiting.ContainsByPredicate([&](const auto& Chunk) { return Touches(Chunk->Coord); });
}

void AFrontRoomsProceduralWorld::ReturnTitleStartArea()
{
    if (!TitleEntrance || !Opening || Opening->Floor != 1 || Opening->bTitleStartAreaReturned ||
        !Opening->Entrance.IsSealed() || IsTitleStartAreaBuilt()) return;
    StreamQueue().LetGo();
    Opening->bTitleStartAreaReturned = true;
    Opening->Station.RoomTrim.ReturnToDataWall();
    Opening->Entrance.Destroy(*this);
}

TOptional<int32> AFrontRoomsProceduralWorld::FindTitleEntranceLeaf(FVector Eye, FVector Forward, double Reach) const
{
    if (!Opening || Opening->Floor != 1 || !Opening->bTitleStartAreaReturned || Reach <= 0.) return {};
    const auto Leaves = Opening->Station.RoomTrim.GetEntranceDress().GetLockedLeaves();
    const FVector End = Eye + Forward.GetSafeNormal() * Reach;
    TOptional<int32> Best;
    float BestTime = 1.f;
    for (int32 Index = 0; Index < Leaves.Num(); ++Index)
    {
        const auto& Leaf = Leaves[Index];
        const auto* Frame = Leaf.Frame.Get();
        if (!Frame) continue;
        const auto& Transform = Frame->GetComponentTransform();
        const FBox Bounds(Leaf.Center - Leaf.HalfExtent, Leaf.Center + Leaf.HalfExtent);
        FVector Point, Normal;
        float Time = 0.f;
        if (FMath::LineExtentBoxIntersection(Bounds, Transform.InverseTransformPosition(Eye),
                Transform.InverseTransformPosition(End), FVector::ZeroVector, Point, Normal, Time) && Time < BestTime)
        {
            BestTime = Time;
            Best = Index;
        }
    }
    return Best;
}

bool AFrontRoomsProceduralWorld::RattleTitleEntranceLeaf(int32 Leaf, FVector From)
{
    if (!Opening || Opening->Floor != 1 || !Opening->bTitleStartAreaReturned ||
        Leaf < 0 || Leaf >= UE_ARRAY_COUNT(Opening->EntranceTries)) return false;
    auto& Art = Opening->Station.RoomTrim.GetEntranceDress();
    const auto Leaves = Art.GetLockedLeaves();
    if (!Leaves.IsValidIndex(Leaf) || !Leaves[Leaf].LockPoint.IsValid()) return false;
    auto& Try = Opening->EntranceTries[Leaf];
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - Try.LastRattle < .50 || !Art.StartLockedRattle(Leaf, From)) return false;

    Try.LastRattle = Now;
    const FVector Position = Leaves[Leaf].LockPoint->GetComponentLocation();
    RecordPhoneLockedDoor(Position);
    FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Mechanism/Door/Locked"), Position);
    if (RelayLayer)
    {
        RelayLayer->ReportNoise(Position, frontrooms::migration::relay::NoiseKind::Rattle);
        RelayLayer->ReportDisturbance(frontrooms::migration::relay::Disturbance::Rattle, Position);
    }
    NotifyPlayerDoorLocked(Position, true);
    return true;
}

void AFrontRoomsProceduralWorld::TickTitleEntranceContact(FVector Feet, FVector Move, bool bPress, bool bSlow)
{
    if (!Opening || Opening->Floor != 1 || !Opening->bTitleStartAreaReturned) return;
    const auto Leaves = Opening->Station.RoomTrim.GetEntranceDress().GetLockedLeaves();
    const FVector Hip = Feet + FVector::UpVector * 90.;
    const FVector Next = Hip + Move;
    const FVector Direction = Move.GetSafeNormal2D();
    const double Now = GetWorld()->GetTimeSeconds();
    for (int32 Index = 0; Index < Leaves.Num(); ++Index)
    {
        const auto& Leaf = Leaves[Index];
        const auto* Frame = Leaf.Frame.Get();
        if (!Frame || Index >= UE_ARRAY_COUNT(Opening->EntranceTries)) continue;
        const auto& Transform = Frame->GetComponentTransform();
        const FBox Bounds(Leaf.Center - Leaf.HalfExtent, Leaf.Center + Leaf.HalfExtent);
        const auto ClosestPoint = [&Transform, &Bounds](FVector WorldPosition)
        {
            return Transform.TransformPosition(Bounds.GetClosestPointTo(Transform.InverseTransformPosition(WorldPosition)));
        };
        auto& Try = Opening->EntranceTries[Index];
        if (FVector::DistSquared(ClosestPoint(Hip), Hip) > FMath::Square(50.))
        {
            if (Now - Try.LastNearby > .50) Try.bBumped = false;
            continue;
        }
        Try.LastNearby = Now;
        if (!bPress || Try.bBumped) continue;
        FVector To = ClosestPoint(Next) - Next;
        To.Z = 0.;
        if (To.SizeSquared() > FMath::Square(35.5) ||
            (!To.IsNearlyZero(.01) && FVector::DotProduct(Direction, To.GetSafeNormal()) < .50)) continue;
        Try.bBumped = true;
        if (!bSlow) RattleTitleEntranceLeaf(Index, Feet);
        else NotifyPlayerDoorLocked(Feet, false);
        bPress = false;
    }
}

const FFrontRoomsStationEnvironment* AFrontRoomsProceduralWorld::GetOpeningStation() const
{
    return Opening ? &Opening->Station : nullptr;
}

uint64 AFrontRoomsProceduralWorld::GetOpeningPlanHash() const
{
    if (!Opening) return 0;
    return Opening->Floor == 1 ? Opening->Plan.hash : Opening->FloorStation ? Opening->FloorStation->hash : 0;
}

const FFrontRoomsExitEnvironment* AFrontRoomsProceduralWorld::GetExitEnvironment() const
{
    return Opening && bUseExitSequence ? &Opening->ExitEnvironment : nullptr;
}

FFrontRoomsDoorEdgeKey AFrontRoomsProceduralWorld::GetExitDoorEdge() const
{
    return Opening ? Opening->ExitEdge : FFrontRoomsDoorEdgeKey{};
}

const FFrontRoomsWalkableStairScene* AFrontRoomsProceduralWorld::GetWalkableStair() const
{
    return Opening && Opening->Incoming ? &Opening->Incoming->Scene : GetOutgoingStair();
}

const FFrontRoomsWalkableStairScene* AFrontRoomsProceduralWorld::GetOutgoingStair() const
{
    return Opening && Opening->StairExit ? &Opening->Stair : nullptr;
}

int32 AFrontRoomsProceduralWorld::GetOpeningFloor() const
{
    return Opening ? Opening->Floor : 1;
}

int32 AFrontRoomsProceduralWorld::GetOpeningFloorSeed() const
{
    return Opening ? Opening->FloorSeed : Seed;
}

void AFrontRoomsProceduralWorld::RefreshStationPaperDateStamp(FDateTime Clock)
{
    if (!Opening) return;
    auto& Dates = Opening->StationPaperDates;
    if (Dates.Stamp != FrontRoomsStationPaperDates::DateStamp(Clock))
    {
        FString Error;
        if (!FrontRoomsStationPaperDates::Compose(Clock, Dates, Error))
        {
            UE_LOG(LogTemp, Warning, TEXT("%s"), *Error);
            return;
        }
    }
    FrontRoomsStationPaperDateOverlay::Mount(Opening->Station, Dates);
}

bool FFrontRoomsLowerFloorPlan::FQuestion::operator==(const FQuestion& Other) const
{
    return Seed == Other.Seed && Tier == Other.Tier && LiveTier == Other.LiveTier &&
        StartArea.x == Other.StartArea.x && StartArea.y == Other.StartArea.y &&
        StartArea.w == Other.StartArea.w && StartArea.h == Other.StartArea.h && StartDoor == Other.StartDoor &&
        bVestibule == Other.bVestibule && bNoStair == Other.bNoStair && bZones == Other.bZones;
}

FFrontRoomsLowerFloorPlan::FFrontRoomsLowerFloorPlan(const FQuestion& Question, const FFrontRoomsModuleCatalog& Catalog,
    TSharedPtr<const FFrontRoomsStationEnvironmentData> Station)
    : Asked(Question), StationData(MoveTemp(Station))
{
    FR_STREAM_TIMER(PlanLowerFloor);
    if (!StationData)
    {
        const TSharedRef<FFrontRoomsStationEnvironmentData> Loaded = MakeShared<FFrontRoomsStationEnvironmentData>();
        FString Error;
        if (FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::LowerPath(), *Loaded, Error, true) &&
            Loaded->Catalog.SourceCommit == Catalog.SourceCommit)
            StationData = Loaded;
        else
            UE_LOG(LogTemp, Error, TEXT("FrontRooms lower station inputs: %s. Expected source %s."), *Error, *Catalog.SourceCommit);
    }

    MapGenerator Generator(Catalog.Settings(Asked.Seed), Catalog.Modules);
    PlanningZoneVisits* Trace = Asked.bZones ? &Visits : nullptr;
    if (Trace) Trace->ReadZone(Generator, Asked.StartDoor, Asked.Tier);
    if (!Asked.bVestibule)
        Exit = ChooseStairExit(Generator, Asked.StartArea, Asked.StartDoor, Asked.Tier, {}, nullptr, nullptr, nullptr, Trace);
    if (Asked.bVestibule || Asked.bNoStair)
        Exit = ChooseVestibuleExit(Generator, Asked.StartArea, Asked.StartDoor, Asked.Tier, {}, nullptr, nullptr, nullptr, Trace);
    if (!Exit || !StationData) return;

    std::optional<FloorStationTemplate> Waiting, Desk;
    for (const RoomModuleData& Module : StationData->Catalog.Modules)
    {
        if (Module.theme == ZoneTheme::Office) Desk = MakeFloorStationTemplate(Module);
        else if (Module.theme == ZoneTheme::Level0) Waiting = MakeFloorStationTemplate(Module);
    }
    this->Station = PlanFloorStation(Generator, Waiting ? &*Waiting : nullptr, Desk ? &*Desk : nullptr, Asked.StartArea,
        Asked.StartDoor, *Exit, Asked.LiveTier, StationData->bFloorBands, StationData->bFloorBandStation, nullptr, nullptr, Trace);
}

void AFrontRoomsProceduralWorld::PrepareLowerFloorExit()
{
    FR_STREAM_TIMER(PrepareLowerExit);
    FFrontRoomsOpeningState& State = *Opening;
    FFrontRoomsLowerFloorPlan::FQuestion Asked{State.FloorSeed, Tier, GetLiveTier(), State.Reservation.startArea,
        State.Reservation.startDoor, State.bVestibuleRun, false, WantsRunRooms()};
    FFrontRoomsStreamSteps Steps("ReadLowerPlan");
    FFrontRoomsLowerFloorPlan Planned;
    auto Ahead = MoveTemp(State.NextFloorPlan);
    if (Ahead.IsValid() && Ahead.GetResult().Asked == Asked) Planned = MoveTemp(Ahead.GetResult());
    else Planned = FFrontRoomsLowerFloorPlan(Asked, *ModuleCatalog, State.LowerStationData);
    State.LowerStationData = Planned.StationData;
    ON_SCOPE_EXIT
    {
        if (Asked.bZones)
        {
            PrepareRunRooms(false);
            for (const auto& Visit : Planned.Visits.Ordered()) MeetRunZone(Visit.zone, Visit.tier);
        }
    };
    const auto& Plan = Planned.Exit;
    if (!Plan)
    {
        UE_LOG(LogTemp, Display, TEXT("No EXIT on floor %d, seed %d."), State.Floor, State.FloorSeed);
        return;
    }

    Steps.Next("BuildLowerExit");
    if (Plan->walkable && (!ShellCube || !State.Stair.Build(*this, *SceneRoot, *ShellCube,
        FTransform(LocalDoorPoint(Plan->stair.exit)) * GetActorTransform(), MapConstants::CeilingMeters(ZoneHeight::Standard), State.Floor)))
    {
        State.bVestibuleRun = Asked.bNoStair = true;
        Planned = FFrontRoomsLowerFloorPlan(Asked, *ModuleCatalog, State.LowerStationData);
        if (!Plan) return;
    }
    const WalkableStairExit& Exit = Plan->stair;
    const FTransform Threshold = FTransform(LocalDoorPoint(Exit.exit)) * GetActorTransform();
    if ((!Plan->walkable && !BuildOutgoingVestibule(State, Exit.exit, Threshold)) ||
        !BuildFrontRoomsExitEnvironment(*this, *SceneRoot, {}, Threshold, Plan->corridor, State.ExitEnvironment))
    {
        State.Stair.Destroy(*this);
        if (State.OutgoingVestibule) State.OutgoingVestibule->Scene.Destroy(*this);
        State.OutgoingVestibule.reset();
        State.Reservation.exit.reset();
        DestroyFrontRoomsExitEnvironment(*this, State.ExitEnvironment);
        UE_LOG(LogTemp, Error, TEXT("Could not build the EXIT on floor %d, seed %d."), State.Floor, State.FloorSeed);
        return;
    }

    if (Plan->walkable) State.StairExit = Exit;
    State.PlannedExit = *Plan;
    State.Reservation.exit = Exit;
    State.ExitEdge = OpeningEdge(Exit.front, Exit.exit);
    if (const auto* StationData = State.LowerStationData.Get())
    {
        Steps.Next("BuildLowerStation");
        auto& Result = Planned.Station;
        if (Result.plan && BuildFrontRoomsLowerStationEnvironment(*this, *SceneRoot, *StationData, *Result.plan, State.Station))
        {
            FrontRoomsStationPaperDateOverlay::Mount(State.Station, State.StationPaperDates);
            State.FloorStation = MoveTemp(Result.plan);
            State.ExitEnvironment.StairKeyTarget = State.Station.KeyTarget;
            State.ExitEnvironment.StairKeyPresentation = State.Station.KeyPresentation;
            Phone->SetChargerPickup(State.Station.ChargerPresentation.Get(), State.Station.ChargerAimPoint);
            const auto& LowerPlan = *State.FloorStation;
            for (const auto& Marker : LowerPlan.module.markers)
            {
                if (Marker.kind != ModuleMarkerKind::StationBeacon) continue;
                State.StationBeacon = GridCoord{LowerPlan.layout.station.x + FMath::FloorToInt32(Marker.x / MapConstants::CellSizeMeters),
                    LowerPlan.layout.station.y + FMath::FloorToInt32(Marker.z / MapConstants::CellSizeMeters)};
                break;
            }
            UE_LOG(LogTemp, Display, TEXT("FrontRooms floor %d station: %s at %d,%d, %d props, %d carved tries, hash %016llx."),
                State.Floor, LowerPlan.theme == ZoneTheme::Office ? TEXT("Desk") : TEXT("Waiting"), LowerPlan.layout.station.x,
                LowerPlan.layout.station.y, State.Station.AuthoredPropsBuilt, Result.report.tries, LowerPlan.hash);
        }
        else if (Result.plan)
        {
            UE_LOG(LogTemp, Error, TEXT("FrontRooms floor %d: could not build the authored station and floor key."), State.Floor);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("FrontRooms floor %d: no station fit, EXIT unlocked (reason %d)."),
                State.Floor, static_cast<int32>(Result.report.miss));
        }
    }

    ExitInteraction->StartExit(State.ExitEdge, State.FloorStation.has_value(), bBodyDoors);
    if (State.FloorStation)
        ExitInteraction->SetStairKeyTargets(State.Station.KeyTarget.Get(),
            State.Station.KeyPresentation.Get(), State.Station.TakePoint(GetActorLocation().Z));
    UE_LOG(LogTemp, Display, TEXT("FrontRooms floor %d EXIT: N %d,%d, X %d,%d, distance %d."),
        State.Floor, Exit.front.x, Exit.front.y, Exit.exit.x, Exit.exit.y, Plan->distance);
}

void AFrontRoomsProceduralWorld::ChangeFloorFromStair(APawn& Player)
{
    if (!Opening || !Opening->StairExit) return;
    FFrontRoomsOpeningState& State = *Opening;
    if (State.NextStairFloor.IsValid())
    {
        FR_STREAM_TIMER(PlanNextSeed);
        State.NextFloor = State.NextStairFloor.GetResult();
        State.NextStairFloor = {};
    }
    const FVector Offset = State.Stair.Rebase();
    if (State.Incoming) State.Incoming->Scene.Destroy(*this);
    if (State.IncomingVestibule) State.IncomingVestibule->Scene.Destroy(*this);
    State.IncomingVestibule.reset();
    State.Incoming = FFrontRoomsIncomingStair{*State.StairExit, State.Transition, MoveTemp(State.Stair)};
    State.Stair = {};
    State.Transition = {};
    State.Reservation = {State.Incoming->Exit.area, State.Incoming->Exit.NextDoor(), {}, false};
    State.Incoming->Transition.OnFloorStarted();
    MapGenerator NextMap(ModuleCatalog->Settings(State.NextFloor.seed), ModuleCatalog->Modules);
    const auto Zone = NextMap.ZoneOf(State.Incoming->Exit.NextDoor());
    // The map's own shared paper: its print moves and gives the way cue with the walls beside it.
    State.Incoming->Scene.JoinNextFloor(MapConstants::CeilingMeters(Zone.height), ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(
        Zone.theme == ZoneTheme::Office ? OfficeWallSurface.Get() : WallSurface.Get())));
    BeginNextFloor(Player, State.NextFloor.seed, State.NextFloor.tries, Offset);
}

void AFrontRoomsProceduralWorld::BeginNextFloor(APawn& Player, int32 FloorSeed, int32 SeedTries, FVector Offset)
{
    FR_STREAM_TIMER(BeginNextFloor);
    Reception->FinishDoorKeyPickup();
    ExitInteraction->FinishStairKeyPickup();
    ResetRelay(false);
    FFrontRoomsOpeningState& State = *Opening;
    if (!Offset.IsNearlyZero())
        Player.SetActorLocation(Player.GetActorLocation() + Offset, false, nullptr, ETeleportType::TeleportPhysics);
    Phone->MarkStairDoorUsed(State.Floor);
    ++State.Floor;
    CampaignRunStats.EnterFloor(State.Floor);
    State.StartLampsNorth = State.StartLampsSouth = 0.f;
    State.bLeftStartArea = false;
    State.bArrivalDoorSealed = false;
    Phone->SetRecordFloor(State.Floor);
    LastPhoneCell.Reset();
    State.FloorSeed = FloorSeed;
    State.StairExit.reset();
    State.PlannedExit.reset();
    State.StationBeacon.Reset();
    State.FloorStation.reset();

    ExitInteraction->ResetExit();
    Phone->SetChargerPickup(nullptr, FVector::ZeroVector);
    Reception->ResetReception();
    CloseHall();
    CloseDesk();
    DestroyFrontRoomsExitEnvironment(*this, State.ExitEnvironment);
    DestroyFrontRoomsStationEnvironment(*this, State.Station);
    State.Entrance.Destroy(*this);
    State.Landing.Destroy(*this);
    ClearChunks();
    DoorRest.Reset();
    WindowRest.Reset();
    PrepareLowerFloorExit();
    if (State.Incoming || State.IncomingVestibule)
    {
        const bool bWalkable = State.Incoming.has_value();
        const FVector Threshold = bWalkable
            ? State.Incoming->Scene.ToWorld(WalkableStairGeometry::FarDoorPoint) : State.IncomingVestibule->Scene.NorthThreshold();
        const auto Door = State.Reservation.startDoor;
        const FIntPoint StartDoor(Door.x, Door.y);
        State.Landing.SetMount(State.Floor, bWalkable, State.FloorStation.has_value() && !ExitInteraction->IsUnlocked(),
            StartDoor, Threshold, GetActorTransform());
        Phone->AddMapMark(State.Floor, EFrontRoomsPhoneMapMark::StairDoor, StartDoor);
    }
    RefreshStream(WalkableStairStreamFocus(Player.GetActorLocation()), 1);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms descended to floor %d (seed %d, try %d, rebase Z=%.1f cm)."),
        State.Floor, State.FloorSeed, SeedTries, Offset.Z);
}

FVector AFrontRoomsProceduralWorld::WalkableStairStreamFocus(FVector PlayerLocation) const
{
    if (!Opening || !Opening->Incoming || Opening->Incoming->Transition.LeftStartArea()) return PlayerLocation;
    const auto Cell = Opening->Incoming->Exit.NextDoor();
    constexpr double CellSize = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
    const FVector Local((Cell.y + .5) * CellSize, (Cell.x + .5) * CellSize,
        GetActorTransform().InverseTransformPosition(PlayerLocation).Z);
    return GetActorTransform().TransformPosition(Local);
}

void AFrontRoomsProceduralWorld::UpdateWalkableStair(APawn& Player, float DeltaSeconds)
{
    if (!Opening) return;
    FFrontRoomsOpeningState& State = *Opening;
    const ACharacter* Character = Cast<ACharacter>(&Player);
    const double CentreHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0;
    const FVector Feet = Player.GetActorLocation() - FVector::UpVector * CentreHeight;
    const int32 PreviousFloor = State.Floor;
    UpdateVestibules(Player, Feet, DeltaSeconds);
    if (PreviousFloor != State.Floor) return;
    const auto IsInside = [](StairPoint Local)
    {
        return FMath::Abs(Local.x) < WalkableStairGeometry::Half &&
            Local.z >= 0 && Local.z < MapConstants::CellSizeMeters * 2;
    };

    if (auto& Incoming = State.Incoming)
    {
        auto& Scene = Incoming->Scene;
        auto& Transition = Incoming->Transition;
        if (Scene.FarDoorLatched()) Transition.OnFarDoorLatched();
        const auto AllReady = [&](FIntPoint Centre)
        {
            // A chunk is furnished before it joins the map; the lower station is also built in BeginNextFloor.
            const int32 Radius = FMath::Clamp(ChunkRadius, 0, 3);
            if (!bHasActiveChunk || LoadedFloor != State.Floor || ActiveChunk != Centre || LoadedRadius != Radius) return false;
            for (int32 Y = -Radius; Y <= Radius; ++Y)
                for (int32 X = -Radius; X <= Radius; ++X)
                    if (!IsChunkLoaded(Centre + FIntPoint(X, Y))) return false;
            return true;
        };
        const auto HasStartAreaChunks = [&]()
        {
            // Unity StartAreaBuilt includes the closed ring of chunks touching the reservation perimeter.
            const CellRect Area = Incoming->Exit.area;
            const auto First = MapGenerator::ChunkOf({Area.x - 1, Area.y - 1});
            const auto Last = MapGenerator::ChunkOf({Area.x + Area.w, Area.y + Area.h});
            for (int32 Y = First.y; Y <= Last.y; ++Y)
                for (int32 X = First.x; X <= Last.x; ++X)
                    if (StreamQueue().Stays(FIntPoint(X, Y))) return true;
            return false;
        };
        const StairPoint Local = Scene.ToShell(Feet);
        const auto DoorChunk = MapGenerator::ChunkOf(Incoming->Exit.NextDoor());
        const bool bStartAreaBuilt = HasStartAreaChunks();
        const bool bReady = AllReady(FIntPoint(DoorChunk.x, DoorChunk.y));
        State.TickStartLamps(DeltaSeconds, IsInside(Local), Transition.Phase() >= StairPhase::FarDoorOpen,
            Transition.Phase() >= StairPhase::FarDoorShut);
        const StairEvent Event = Transition.TickStart(DeltaSeconds, Local, IsInside(Local), bReady, bStartAreaBuilt);
        State.bArrivalDoorSealed |= Transition.Phase() >= StairPhase::FarDoorShut;
        switch (Event)
        {
        case StairEvent::HoldFarDoor:
            Scene.HoldFarDoor();
            StreamQueue().HurryFloor();
            break;
        case StairEvent::OpenFarDoor:
            Scene.OpenFarDoor();
            break;
        case StairEvent::CloseFarDoor:
            Scene.CloseFarDoor();
            break;
        case StairEvent::ReleaseStartArea:
            StreamQueue().LetGo();
            Scene.Destroy(*this);
            Incoming.reset();
            State.Reservation.ClearStartArea();
            State.Landing.Destroy(*this);
            break;
        default:
            break;
        }
    }

    if (!State.StairExit) return;
    const StairPoint Local = State.Stair.ToShell(Feet);
    const bool bInside = IsInside(Local);
    AFrontRoomsStreamedDoor* Door = FindLoadedDoor(State.ExitEdge);
    const bool bMaySeal = Door && Door->IsPassable() && ExitInteraction->IsUnlocked() &&
        !ExitInteraction->IsUnlockInProgress() && !Reception->IsCloseUpOpen() && !ShouldDeferExitSeal();
    if (State.Transition.CanSeal(bMaySeal, bInside, Local.z, 0.0f))
    {
        State.Stair.SealUpperExit(*this);
        Door->SealForTransition();
        State.Transition.OnSealRequested(true);
        State.PlanAhead(ModuleCatalog, Tier, GetLiveTier(), WantsRunRooms(), Rules.bExitOnFoot);
    }
    if (Door && Door->GetDoorMotion() == EFrontRoomsDoorMotion::Rest && Door->GetDoorOpenAngle() < 0.5f)
        State.Transition.OnExitLatched();
    if (State.Transition.TickExit(DeltaSeconds, bInside) == StairEvent::ChangeFloor)
        ChangeFloorFromStair(Player);
}

void AFrontRoomsProceduralWorld::UpdateStairwellAudio(const APlayerController& Player)
{
    if (!Opening) return;
    auto& State = *Opening;
    FVector Eye;
    FRotator Rotation;
    Player.GetPlayerViewPoint(Eye, Rotation);
    const FVector Local = GetActorTransform().InverseTransformPosition(Eye);
    constexpr double Tile = MapConstants::CellSizeMeters * 100;
    const GridCoord Cell{FMath::FloorToInt32(Local.Y / Tile), FMath::FloorToInt32(Local.X / Tile)};
    const bool bInside = !IsRelayCaught() && State.Reservation.IsExit(Cell);
    const double Now = GetWorld()->GetTimeSeconds();
    if (bInside)
    {
        const auto X = State.Reservation.exit->exit;
        const FVector Gap = GetActorTransform().TransformPosition(LocalDoorPoint({X.x, X.y + 1})) + FVector::UpVector * 120;
        if (!State.ExitAirLeak.IsSet())
        {
            FrontRoomsAudioBridge::FPlayOptions Options;
            Options.Emitter = FrontRoomsAudioBridge::FEmitter{Gap};
            State.ExitAirLeak = FrontRoomsAudioBridge::StartVoice(GetWorld(), TEXT("event:/Ambience/NorthDoorLeak"), Options);
            State.NextWhistle = Now + State.ExitAudioRandom.FRandRange(9.f, 20.f);
        }
        if (Now >= State.NextWhistle)
        {
            State.NextWhistle = Now + State.ExitAudioRandom.FRandRange(9.f, 20.f);
            FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Ambience/NorthDoorWhistle"), Gap);
        }
        if (!State.LastSlamCell.IsSet() || State.LastSlamCell.GetValue() != X)
        {
            State.LastSlamCell = X;
            State.FarSlamAt = State.ExitAudioRandom.FRand() < .6f ? Now + State.ExitAudioRandom.FRandRange(5.f, 12.f) : -1.0;
        }
    }
    else if (State.ExitAirLeak.IsSet())
    {
        FrontRoomsAudioBridge::StopVoice(State.ExitAirLeak);
    }
    if (State.FarSlamAt >= 0.0 && Now >= State.FarSlamAt)
    {
        State.FarSlamAt = -1.0;
        if (bInside) FrontRoomsAudioBridge::EmitEvent(GetWorld(), TEXT("event:/Ambience/FarDoorSlam"));
    }
}

bool AFrontRoomsProceduralWorld::BuildOutgoingVestibule(FFrontRoomsOpeningState& State,
    frontrooms::migration::GridCoord ExitCell, const FTransform& Threshold)
{
    State.StairExit.reset();
    State.Reservation.exit.reset();
    if (!ShellCube) return false;
    auto& Vestibule = State.OutgoingVestibule.emplace();
    if (!Vestibule.Scene.Build(*this, *SceneRoot, *ShellCube, Threshold, State.Floor))
    {
        State.OutgoingVestibule.reset();
        return false;
    }
    const GridCoord North{ExitCell.x, ExitCell.y + 1};
    State.Reservation.exit = WalkableStairExit{{ExitCell.x, ExitCell.y - 1}, ExitCell, North, {ExitCell.x, ExitCell.y, 1, 1}};
    return true;
}

bool AFrontRoomsProceduralWorld::IsVestibuleMovementHeld() const
{
    return Opening && Opening->OutgoingVestibule && Opening->OutgoingVestibule->Transition.BlocksMovement();
}

void AFrontRoomsProceduralWorld::ChangeFloorFromVestibule(APawn& Player)
{
    auto& State = *Opening;
    const auto Exit = *State.Reservation.exit;
    FFrontRoomsStreamSteps Steps("PlanNextSeed");
    const auto Next = State.NextVestibuleFloor.GetResult();
    State.NextVestibuleFloor = {};
    Steps.Stop();
    if (State.Incoming) State.Incoming->Scene.Destroy(*this);
    if (State.IncomingVestibule) State.IncomingVestibule->Scene.Destroy(*this);
    State.Incoming.reset();
    State.IncomingVestibule = MoveTemp(State.OutgoingVestibule);
    State.OutgoingVestibule.reset();
    State.Reservation = {Exit.area, Exit.NextDoor(), {}, false};
    auto& Incoming = *State.IncomingVestibule;
    Incoming.Transition.OnFloorStarted();
    MapGenerator NextMap(ModuleCatalog->Settings(Next.seed), ModuleCatalog->Modules);
    const auto Zone = NextMap.ZoneOf(Exit.NextDoor());
    UMaterialInterface* Paper = ResolveWallpaper(FrontRoomsSurfaceBinding::PrepareForDraw(
        Zone.theme == ZoneTheme::Office ? OfficeWallSurface.Get() : WallSurface.Get()));
    Incoming.Scene.JoinNextFloor(*this, *ShellCube, MapConstants::CeilingMeters(Zone.height), Paper);
    BeginNextFloor(Player, Next.seed, Next.tries, FVector::ZeroVector);
}

void AFrontRoomsProceduralWorld::UpdateVestibules(APawn& Player, FVector Feet, float DeltaSeconds)
{
    auto& State = *Opening;
    constexpr double CellCm = MapConstants::CellSizeMeters * 100.0;
    const FVector LocalFeet = GetActorTransform().InverseTransformPosition(Feet);
    const GridCoord Cell{FMath::FloorToInt32(LocalFeet.Y / CellCm), FMath::FloorToInt32(LocalFeet.X / CellCm)};
    const auto Loaded = [this](GridCoord Coord)
    {
        const auto Chunk = MapGenerator::ChunkOf(Coord);
        return IsChunkLoaded(FIntPoint(Chunk.x, Chunk.y));
    };
    if (auto& Arrival = State.IncomingVestibule)
    {
        auto& Transition = Arrival->Transition;
        const bool bInside = State.Reservation.IsStart(Cell);
        auto* Door = Arrival->Scene.NorthDoor();
        if (Door && Door->GetDoorMotion() == EFrontRoomsDoorMotion::Rest && Door->GetDoorOpenAngle() < .5f)
            Transition.OnArrivalDoorLatched();
        const auto Phase = Transition.Phase();
        State.bArrivalDoorSealed |= Phase == VestibulePhase::ExitSealed;
        State.TickStartLamps(DeltaSeconds, bInside, Phase >= VestibulePhase::ExitOpen, State.bArrivalDoorSealed);
        const bool bReady = bHasActiveChunk && LoadedFloor == State.Floor && Loaded(State.Reservation.startDoor);
        const auto StartChunk = MapGenerator::ChunkOf({State.Reservation.startArea.x, State.Reservation.startArea.y});
        const bool bStartBuilt = StreamQueue().Stays(FIntPoint(StartChunk.x, StartChunk.y));
        const float Distance = FVector::Dist2D(Feet, Arrival->Scene.NorthThreshold()) * .01f;
        const StairEvent Event = Transition.TickStart(DeltaSeconds, bInside, Distance, bReady, bStartBuilt);
        Arrival->Scene.SetLampGain(Transition.ArrivalLampGain());
        switch (Event)
        {
        case StairEvent::OpenFarDoor:
            if (Door)
            {
                Door->SetOpeningLock(false, true);
                if (!bBodyDoors) Door->CrackAfterKeyTurn(Feet, false);
            }
            break;
        case StairEvent::CloseFarDoor:
            if (Door) Door->SealForTransition();
            break;
        case StairEvent::ReleaseStartArea:
            StreamQueue().LetGo();
            Arrival->Scene.Destroy(*this);
            Arrival.reset();
            State.Reservation.ClearStartArea();
            State.Landing.Destroy(*this);
            break;
        default:
            break;
        }
    }

    if (auto& Departure = State.OutgoingVestibule)
    {
        auto& Transition = Departure->Transition;
        auto* Door = FindLoadedDoor(State.ExitEdge);
        const bool bMaySeal = Door && ExitInteraction->IsUnlocked() &&
            !ExitInteraction->IsUnlockInProgress() && !Reception->IsCloseUpOpen() && !GetWorld()->IsPaused() && !ShouldDeferExitSeal();
        if (Transition.CanSeal(bMaySeal, State.Reservation.IsExit(Cell), Departure->Scene.SouthDepth(Feet), .7f))
        {
            Transition.OnSealRequested(!Door->IsBroken());
            if (Door->IsBroken()) return;
            if (auto* Character = Cast<ACharacter>(&Player)) Character->GetCharacterMovement()->StopMovementImmediately();
            Door->SealForTransition();
            State.PlanAhead(ModuleCatalog, Tier, GetLiveTier(), WantsRunRooms(), Rules.bExitOnFoot);
        }

        if (Transition.Phase() == VestibulePhase::Sealing && Door &&
            Door->GetDoorMotion() == EFrontRoomsDoorMotion::Rest && Door->GetDoorOpenAngle() < .5f)
        {
            Departure->Scene.SealSouth();
            State.Entrance.Destroy(*this);
            Transition.OnExitLatched();
            return;
        }

        const StairEvent Event = Transition.TickExit(DeltaSeconds);
        Departure->Scene.SetLampGain(Transition.ExitLampGain());
        if (Event == StairEvent::ChangeFloor)
            ChangeFloorFromVestibule(Player);
    }
}
