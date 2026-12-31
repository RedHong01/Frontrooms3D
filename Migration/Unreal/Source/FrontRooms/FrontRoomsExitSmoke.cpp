#include "FrontRoomsExitSmoke.h"

#if WITH_EDITOR
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralRun.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsWalkableStairScene.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"

struct FFrontRoomsExitSmokeAccess
{
    static void BindRelay(AFrontRoomsProceduralWorld& Runtime) { Runtime.BindRelay(); }
    static void TickRelay(AFrontRoomsProceduralWorld& Runtime, APawn& Pawn) { Runtime.TickRelay(Pawn, .02f); }
    static void SendRelayOnce(AFrontRoomsProceduralWorld& Runtime) { Runtime.LatchRunRoomFirstSend(true); }
    static const frontrooms::migration::run_rooms::PlainCorridor* RunRoom(const AFrontRoomsProceduralWorld& Runtime)
    {
        return Runtime.RuntimeRunRooms && Runtime.RuntimeRunRooms->Floor ? Runtime.RuntimeRunRooms->Floor->Planner.Room() : nullptr;
    }
    static const FFrontRoomsProceduralChunkShell* ChunkHolding(const AFrontRoomsProceduralWorld& Runtime,
        frontrooms::migration::GridCoord Cell)
    {
        const auto Chunk = frontrooms::migration::MapGenerator::ChunkOf(Cell);
        return Runtime.Chunks.Find(FIntPoint(Chunk.x, Chunk.y));
    }
    static AFrontRoomsStreamedDoor* VestibuleNorthDoor(const AFrontRoomsProceduralWorld& Runtime)
    {
        return Runtime.Opening && Runtime.Opening->IncomingVestibule
            ? Runtime.Opening->IncomingVestibule->Scene.NorthDoor() : nullptr;
    }
};

namespace
{
    using namespace frontrooms::migration;
    using Geometry = WalkableStairGeometry;

    struct FTarget
    {
        FVector Eye = FVector::ZeroVector;
        FVector Aim = FVector::ZeroVector;
        FHitResult Hit;
    };

    FTarget TargetFrom(UWorld& World, FVector Eye, FVector Point)
    {
        FTarget Result;
        Result.Eye = Eye;
        Result.Aim = (Point - Eye).GetSafeNormal();
        World.LineTraceSingleByChannel(Result.Hit, Eye, Eye + Result.Aim * AFrontRoomsStreamedDoor::Reach, ECC_Visibility);
        return Result;
    }

    FTarget AimAtKey(UWorld& World, const UPrimitiveComponent& Target, FVector Forward)
    {
        const FVector Point = Target.Bounds.Origin;
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
        const FVector Directions[] = {Forward, -Forward, Right, -Right};
        for (const FVector Direction : Directions)
        {
            FVector Eye = Point + Direction * 75;
            Eye.Z = 162;
            const FTarget Aim = TargetFrom(World, Eye, Point);
            if (Aim.Hit.GetComponent() == &Target) return Aim;
        }
        return {};
    }

    void FinishMotion(AFrontRoomsStreamedDoor& Door)
    {
        for (int32 Step = 0; Step < 240 && Door.GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Step)
            Door.AdvanceMotion(1.0f / 60);
    }

    bool PushExit(AFrontRoomsStreamedDoor& Door)
    {
        const FTransform Hinge = Door.GetActorTransform();
        for (const double Side : {1.0, -1.0})
        {
            const FVector Feet = Hinge.TransformPosition(FVector(50, Side * 40, 0));
            const FVector Motion = Hinge.TransformVectorNoScale(FVector(0, -Side * 25, 0));
            if (Door.TryBodyOpen(Feet, Motion, 0.10f, false, 1))
            {
                FinishMotion(Door);
                return Door.IsPassable();
            }
        }
        return false;
    }

    bool RampCollides(UWorld& World, const FFrontRoomsWalkableStairScene& Stair, const AActor& Runtime)
    {
        for (const StairFlight& Flight : Geometry::Flights)
        {
            const FVector At = Stair.ToWorld(Flight.top + StairPoint{0, -Geometry::Drop * 0.5f, Flight.direction * Geometry::Run * 0.5f});
            FHitResult Hit;
            if (!World.LineTraceSingleByChannel(Hit, At + FVector::UpVector * 25, At - FVector::UpVector * 25, ECC_Visibility) ||
                Hit.GetActor() != &Runtime || !FMath::IsNearlyEqual(Hit.ImpactPoint.Z, At.Z, 1.0)) return false;
        }
        return true;
    }

    struct FOracleFloor
    {
        int32 Floor = 0;
        int32 Seed = 0;
        FIntPoint Front = FIntPoint::ZeroValue;
        bool bExit = false;
        bool bWalkable = false;
        bool bStation = false;
        FString StationHash;
    };

    bool LoadFloorOracle(const FString& Path, int32 RunSeed, TArray<FOracleFloor>& Floors, FJsonObject& Report)
    {
        if (Path.IsEmpty()) return true;
        FString Json;
        TSharedPtr<FJsonObject> Object;
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!FFileHelper::LoadFileToString(Json, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object ||
            Object->GetStringField(TEXT("schema")) != TEXT("frontrooms.unity.deep-floor-oracle") ||
            Object->GetIntegerField(TEXT("runSeed")) != RunSeed || Object->GetIntegerField(TEXT("tier")) != 1 ||
            !Object->TryGetArrayField(TEXT("floors"), Rows) || Rows->Num() < 4)
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid Unity floor oracle: %s."), *Path);
            return false;
        }
        for (const auto& Value : *Rows)
        {
            const auto Row = Value->AsObject();
            const auto* Front = Row ? Row->TryGetField(TEXT("exitFront")).Get() : nullptr;
            if (!Row || !Front || Front->Type != EJson::Object ||
                Row->GetIntegerField(TEXT("floor")) != Floors.Num() + 1)
            {
                UE_LOG(LogTemp, Error, TEXT("Unity floor oracle has a missing or unordered row at floor %d."), Floors.Num() + 1);
                return false;
            }
            const auto Coordinates = Front->AsObject();
            Floors.Add({Row->GetIntegerField(TEXT("floor")), Row->GetIntegerField(TEXT("seed")),
                {Coordinates->GetIntegerField(TEXT("x")), Coordinates->GetIntegerField(TEXT("y"))},
                Row->GetBoolField(TEXT("exitFound")), Row->GetBoolField(TEXT("walkable")),
                Row->GetBoolField(TEXT("stationFit")), Row->GetStringField(TEXT("stationHash"))});
        }
        Report.SetStringField(TEXT("unityFloorOracleSource"), Object->GetStringField(TEXT("sourceCommit")));
        Report.SetStringField(TEXT("unityFloorOracleEngine"), Object->GetStringField(TEXT("unityVersion")));
        return true;
    }

    bool TestOfficeStationLighting(const AFrontRoomsProceduralWorld& Runtime, FJsonObject& Report)
    {
        // Unity 25746aff, run 20656951, tier 1, Floor 7 Desk plan 3e0dda28509e44cf.
        // The source floor oracle gives the 3x3 footprint, incoming X1-X2 and outgoing X1-X2.
        const CellRect Station{139, 68, 3, 3};
        int32 WallCells = 0, AirCells = 0, Steady = 0, Dim = 0, Off = 0;
        bool bValid = true;
        for (int32 Y = Station.y; Y < Station.y + Station.h; ++Y)
        for (int32 X = Station.x; X < Station.x + Station.w; ++X)
        {
            const FIntPoint Point(X, Y);
            const auto* Chunk = FFrontRoomsExitSmokeAccess::ChunkHolding(Runtime, {X, Y});
            if (!Chunk)
            {
                bValid = false;
                continue;
            }
            const auto Rows = Chunk->WallRowCells.FilterByPredicate([Point](const auto& Row)
            {
                return Row.X == Point.X && Row.Y == Point.Y;
            });
            const auto Air = Chunk->Lighting.AirCells.FilterByPredicate([Point](const auto& Cell) { return Cell.Cell == Point; });
            const auto Lights = Chunk->Lighting.Fixtures.FilterByPredicate([Point](const auto& Lamp) { return Lamp.Cell == Point; });
            if (Rows.Num() == 1 && Rows[0].Built && Rows[0].Theme == static_cast<uint8>(ZoneTheme::Office)) ++WallCells;
            if (Air.Num() == 1 && FMath::IsNearlyEqual(Air[0].CeilingCm, 290.f, .01f)) ++AirCells;
            if (Lights.IsEmpty()) ++Off;
            else if (Lights.Num() == 1 && Lights[0].State.mode == ModuleLamp::Steady) ++Steady;
            else if (Lights.Num() == 1 && Lights[0].State.mode == ModuleLamp::Dim) ++Dim;
            else bValid = false;
        }

        const GridCoord Protected[] = {{133, 73}, {133, 74}, {125, 67}, {125, 68}};
        int32 ReservedDark = 0;
        for (const auto Cell : Protected)
            if (const auto* Chunk = FFrontRoomsExitSmokeAccess::ChunkHolding(Runtime, Cell))
            {
                const FIntPoint Point(Cell.x, Cell.y);
                if (!Chunk->WallRowCells.ContainsByPredicate([Point](const auto& Row) { return Row.X == Point.X && Row.Y == Point.Y; }) &&
                    !Chunk->Lighting.AirCells.ContainsByPredicate([Point](const auto& Air) { return Air.Cell == Point; }) &&
                    !Chunk->Lighting.Fixtures.ContainsByPredicate([Point](const auto& Lamp) { return Lamp.Cell == Point; })) ++ReservedDark;
            }

        Report.SetNumberField(TEXT("deskStationOfficeWallRowCells"), WallCells);
        Report.SetNumberField(TEXT("deskStationAirCells"), AirCells);
        Report.SetNumberField(TEXT("deskStationSteadyFixtures"), Steady);
        Report.SetNumberField(TEXT("deskStationDimFixtures"), Dim);
        Report.SetNumberField(TEXT("deskStationOffCells"), Off);
        Report.SetNumberField(TEXT("reservedStairCellsWithoutMapLighting"), ReservedDark);
        return bValid && WallCells == 9 && AirCells == 9 && Steady == 2 && Dim == 6 && Off == 1 &&
            ReservedDark == UE_ARRAY_COUNT(Protected);
    }

    bool CompareFloor(const AFrontRoomsProceduralWorld& Runtime, const FOracleFloor& Expected, FJsonObject& Report)
    {
        const auto* Gate = Runtime.GetExitInteraction();
        const auto* Stair = Runtime.GetOutgoingStair();
        const FString Hash = Runtime.GetOpeningPlanHash() ? FString::Printf(TEXT("%016llx"), Runtime.GetOpeningPlanHash()) : FString();
        const auto Edge = Runtime.GetExitDoorEdge();
        const bool bMatches = Runtime.GetOpeningFloor() == Expected.Floor && Runtime.GetOpeningFloorSeed() == Expected.Seed &&
            Gate && Gate->IsActive() == Expected.bExit &&
            (!Expected.bExit || Edge == FFrontRoomsDoorEdgeKey{Expected.Front, true}) &&
            (Stair != nullptr) == Expected.bWalkable &&
            Gate->HasFloorKeyRule() == Expected.bStation && Hash.Equals(Expected.StationHash, ESearchCase::IgnoreCase);
        Report.SetNumberField(TEXT("floor"), Runtime.GetOpeningFloor());
        Report.SetNumberField(TEXT("seed"), Runtime.GetOpeningFloorSeed());
        Report.SetNumberField(TEXT("exitFrontX"), Edge.Cell.X);
        Report.SetNumberField(TEXT("exitFrontY"), Edge.Cell.Y);
        Report.SetBoolField(TEXT("stationKeyRequired"), Gate && Gate->HasFloorKeyRule());
        Report.SetStringField(TEXT("stationHash"), Hash);
        Report.SetBoolField(TEXT("unityPlanMatches"), bMatches);
        if (!bMatches)
            UE_LOG(LogTemp, Error, TEXT("Floor %d differs from Unity: seed %d/%d, EXIT front %s/%s, station %s/%s."),
                Runtime.GetOpeningFloor(), Runtime.GetOpeningFloorSeed(), Expected.Seed,
                *Edge.Cell.ToString(), *Expected.Front.ToString(), *Hash, *Expected.StationHash);
        if (!bMatches) return false;
        const bool bPinnedOfficeStation = Expected.Floor == 7 && Expected.Seed == 2005592245 &&
            Expected.StationHash.Equals(TEXT("3e0dda28509e44cf"), ESearchCase::IgnoreCase);
        if (!bPinnedOfficeStation) return true;
        const bool bLighting = TestOfficeStationLighting(Runtime, Report);
        Report.SetBoolField(TEXT("unityDeskStationLightCellsMatch"), bLighting);
        if (!bLighting) UE_LOG(LogTemp, Error, TEXT("Floor 7 station or its reserved stair cells differ from Unity lighting data."));
        return bLighting;
    }

    void MoveFeet(AFrontRoomsProceduralPreviewCharacter& Pawn, const FVector& Position)
    {
        Pawn.SetActorLocation(Position + FVector::UpVector * Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
            false, nullptr, ETeleportType::TeleportPhysics);
    }

    bool ArriveOnFloor(AFrontRoomsProceduralWorld& Runtime, AFrontRoomsProceduralPreviewCharacter& Pawn,
        bool bTestAfterRetirement, FJsonObject& Report)
    {
        const auto* Stair = Runtime.GetWalkableStair();
        const auto* Relay = Runtime.GetRelay();
        if (!Stair || Stair == Runtime.GetOutgoingStair() || !Relay) return false;
        FFrontRoomsExitSmokeAccess::TickRelay(Runtime, Pawn);
        const bool bHeld = !Relay->ReadDirector().armed;
        MoveFeet(Pawn, Stair->ToWorld(Geometry::Waypoints[4]));
        Runtime.UpdateWalkableStair(Pawn, .10f);
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door = Stair->GetFarDoor();
        if (!Door.IsValid()) return false;
        FinishMotion(*Door.Get());
        const bool bOpened = Stair->FarDoorPassable();
        MoveFeet(Pawn, Stair->ToWorld({0, Geometry::FarY, -4.1f}));
        Runtime.UpdateWalkableStair(Pawn, .10f);
        if (!Door.IsValid()) return false;
        FinishMotion(*Door.Get());
        Runtime.UpdateWalkableStair(Pawn, .10f);
        const bool bLatched = bOpened && Door.IsValid() && Runtime.GetWalkableStair() == Stair &&
            Stair->FarDoorLatched() && Door->IsOpeningLocked();
        if (!bLatched) return false;
        if (bTestAfterRetirement)
        {
            const FVector Focus = Pawn.GetActorLocation() + Runtime.GetActorRightVector() *
                (3 * MapConstants::ChunkSizeMeters * 100.);
            MoveFeet(Pawn, Focus - FVector::UpVector * Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            if (!Runtime.RefreshAtWorldLocation(Focus)) return false;
            Runtime.UpdateWalkableStair(Pawn, .02f);
            const bool bRetired = Runtime.GetWalkableStair() == Runtime.GetOutgoingStair();
            Report.SetBoolField(TEXT("incomingStairRetiresBeforeFirstRelayTick"), bRetired);
            if (!bRetired) return false;
        }
        FFrontRoomsExitSmokeAccess::TickRelay(Runtime, Pawn);
        const auto Director = Relay->ReadDirector();
        const bool bRelayArmed = bHeld && Director.armed && !Director.firstCallHeld;
        Report.SetBoolField(TEXT("relayArmsAfterTheLowerArrivalLatch"), bRelayArmed);
        return bRelayArmed;
    }

    bool DescendFloor(UWorld& World, AFrontRoomsProceduralWorld& Runtime,
        AFrontRoomsProceduralPreviewCharacter& Pawn, FJsonObject& Report)
    {
        const auto* Outgoing = Runtime.GetOutgoingStair();
        auto* Gate = Runtime.GetExitInteraction();
        const auto* Phone = Runtime.GetPhone();
        const auto* Exit = Runtime.GetExitEnvironment();
        if (!Outgoing || !Gate || !Phone || !Exit) return false;
        const bool bCharger = Phone->HasCharger();

        const bool bRamps = RampCollides(World, *Outgoing, Runtime);
        bool bFreshLock = !Gate->HasStairKey() && (Gate->IsUnlocked() != Gate->HasFloorKeyRule());
        if (Gate->HasFloorKeyRule())
        {
            const auto* Station = Runtime.GetOpeningStation();
            const auto* Target = Exit->StairKeyTarget.Get();
            if (!Station || !Target || !Runtime.RefreshAtWorldLocation(Target->Bounds.Origin)) return false;
            const auto Key = AimAtKey(World, *Target, Station->FloorKeyPose.GetRotation().GetForwardVector());
            bFreshLock &= Key.Hit.GetComponent() == Target && Gate->HandleUse(nullptr, Key.Eye, Key.Hit) && Gate->HasStairKey();
        }

        const FVector Front = Outgoing->ToWorld({0.f, 0.f, -.8f});
        if (!Runtime.RefreshAtWorldLocation(Front)) return false;
        auto* Door = Runtime.FindLoadedDoor(Runtime.GetExitDoorEdge());
        if (!Door) return false;
        const FVector Leaf = Door->GetActorTransform().TransformPosition(FVector(55, 0, 110));
        const auto Aim = TargetFrom(World, Leaf - Runtime.GetActorForwardVector() * 105 + FVector::UpVector * 52, Leaf);
        bool bOpened = Gate->IsUnlocked() && !Door->IsOpeningLocked();
        if (Gate->HasFloorKeyRule())
        {
            bOpened = Aim.Hit.GetActor() == Door && Gate->HandleUse(nullptr, Aim.Eye, Aim.Hit) && Gate->IsUnlockInProgress();
            Gate->TickPlayer(nullptr, 1.55f);
            bOpened &= Gate->IsUnlocked() && !Door->IsOpeningLocked();
        }
        bOpened = bOpened && PushExit(*Door);
        Report.SetBoolField(TEXT("outgoingRampsCollide"), bRamps);
        Report.SetBoolField(TEXT("freshKeyRuleAndReachableKey"), bFreshLock);
        Report.SetBoolField(TEXT("outgoingDoorOpensFromMapSide"), bOpened);
        if (!bRamps || !bFreshLock || !bOpened) return false;

        const int32 OldFloor = Runtime.GetOpeningFloor();
        MoveFeet(Pawn, Outgoing->ToWorld({.70f, 0.f, 1.38f}));
        Runtime.UpdateWalkableStair(Pawn, .016f);
        const bool bBelowThreshold = !Door->IsOpeningLocked();
        MoveFeet(Pawn, Outgoing->ToWorld({.70f, 0.f, 1.42f}));
        Runtime.UpdateWalkableStair(Pawn, .016f);
        const bool bSealed = Door->IsOpeningLocked();
        FinishMotion(*Door);
        const FVector Before = Pawn.GetActorLocation();
        Runtime.UpdateWalkableStair(Pawn, .25f);
        const bool bWaited = Runtime.GetOpeningFloor() == OldFloor;
        Runtime.UpdateWalkableStair(Pawn, .06f);
        const FVector Offset = Pawn.GetActorLocation() - Before;
        const bool bRebased = Runtime.GetOpeningFloor() == OldFloor + 1 &&
            Offset.Equals(FVector(0, 0, 350), .01) && Runtime.GetLoadedChunkCount() == 9 &&
            !Gate->HasStairKey() && Phone->HasCharger() == bCharger;
        Report.SetBoolField(TEXT("sealsPastThresholdAndWaitsAtLatch"), bBelowThreshold && bSealed && bWaited);
        const bool bRelayParked = !Runtime.GetRelay()->ReadDirector().armed;
        Report.SetBoolField(TEXT("rebasesAndRetainsTheCharger"), bRebased);
        Report.SetBoolField(TEXT("relayParksAtFloorTransfer"), bRelayParked);
        return bBelowThreshold && bSealed && bWaited && bRebased && bRelayParked;
    }

    bool TakeStationCharger(UFrontRoomsPlayerPhoneComponent& Phone, const AFrontRoomsProceduralPreviewCharacter& Pawn,
        const FFrontRoomsStationEnvironment& Station)
    {
        const FVector Point = Station.ChargerAimPoint;
        for (const FVector Side : {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector})
        {
            const FVector Eye = Point + Side * 65 + FVector::UpVector * 45;
            const FVector Aim = (Point - Eye).GetSafeNormal();
            if (Phone.FindAim(&Pawn, Eye, Aim).Target == EFrontRoomsPhoneTarget::Charger)
                return Phone.HandleUse(&Pawn, Eye, Aim) && Phone.HasCharger();
        }
        return false;
    }

    bool SaveExitPreview(UWorld& World, const FString& PreviewLevel)
    {
        if (PreviewLevel.IsEmpty()) return true;
        if (!PreviewLevel.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/")) ||
            !FPackageName::IsValidLongPackageName(PreviewLevel) || FPackageName::DoesPackageExist(PreviewLevel)) return false;
        World.GetWorldSettings()->DefaultGameMode = AFrontRoomsExitPreviewMode::StaticClass();
        return UEditorLoadingAndSavingUtils::SaveMap(&World, PreviewLevel);
    }
}

bool TestFrontRoomsExit(const FString& PreviewLevel, FJsonObject& Report, const FString& FloorOraclePath)
{
    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return false;
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    if (!Runtime) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    TArray<FOracleFloor> Oracle;
    if (!LoadFloorOracle(FloorOraclePath, Runtime->Seed, Oracle, Report)) return false;
    if (Oracle.Num()) FFrontRoomsExitSmokeAccess::BindRelay(*Runtime);
    TArray<TSharedPtr<FJsonValue>> FloorEvidence;
    const auto RecordFloor = [&]()
    {
        auto Case = MakeShared<FJsonObject>();
        FloorEvidence.Add(MakeShared<FJsonValueObject>(Case));
        return Case;
    };
    const bool bPrepared = Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation());
    Report.SetBoolField(TEXT("preparedFloorOne"), bPrepared);
    if (!bPrepared) return false;
    if (Oracle.Num() && !CompareFloor(*Runtime, Oracle[0], *RecordFloor()))
    {
        Report.SetArrayField(TEXT("deepFloors"), MoveTemp(FloorEvidence));
        return false;
    }

    auto* Gate = Runtime->GetExitInteraction();
    auto* Reception = Runtime->GetReception();
    auto* Door = Runtime->FindLoadedDoor(Runtime->GetExitDoorEdge());
    const auto* Environment = Runtime->GetExitEnvironment();
    const auto* Station = Runtime->GetOpeningStation();
    const auto* Stair = Runtime->GetWalkableStair();
    const bool bBuilt = Gate && Gate->HasFloorKeyRule() && Reception && Reception->IsActive() &&
        Door && Door->IsOpeningLocked() && Environment && Environment->ExitSign.IsValid() && Station && Stair &&
        Environment->StairKeyTarget.IsValid() && Station->PlacardTarget.IsValid() && Station->KeyTarget.IsValid();
    Report.SetBoolField(TEXT("exitKeySignAndStairBuilt"), bBuilt);
    if (!bBuilt) return false;

    const bool bRamps = RampCollides(*World, *Stair, *Runtime);
    Report.SetBoolField(TEXT("bothStairRampsHaveCollision"), bRamps);
    const FTarget FloorKey = AimAtKey(*World, *Environment->StairKeyTarget.Get(), Station->FloorKeyPose.GetRotation().GetForwardVector());
    const FTarget DoorKey = AimAtKey(*World, *Station->KeyTarget.Get(), -Runtime->GetActorForwardVector());
    const FVector PlacardPoint = Station->PlacardTarget->Bounds.Origin;
    const FTarget Plan = TargetFrom(*World, PlacardPoint + Station->PlacardPose.GetRotation().GetForwardVector() * 140, PlacardPoint);
    const FTransform DoorPose = Door->GetActorTransform();
    const FVector DoorPoint = DoorPose.TransformPosition(FVector(55, 0, 110));
    const FTarget Lock = TargetFrom(*World, DoorPoint - Runtime->GetActorForwardVector() * 105 + FVector::UpVector * 52, DoorPoint);
    const bool bTraces = FloorKey.Hit.GetComponent() == Environment->StairKeyTarget.Get() &&
        DoorKey.Hit.GetComponent() == Station->KeyTarget.Get() && Plan.Hit.GetComponent() == Station->PlacardTarget.Get() &&
        Lock.Hit.GetActor() == Door;
    Report.SetBoolField(TEXT("stairKeyReceptionKeyPlanAndExitAllTraceable"), bTraces);
    Report.SetStringField(TEXT("stairKeyTrace"), GetNameSafe(FloorKey.Hit.GetComponent()));
    Report.SetStringField(TEXT("exitTrace"), GetNameSafe(Lock.Hit.GetComponent()));
    if (!bTraces) return false;

    Reception->HandleUse(nullptr, Plan.Eye, Plan.Aim, Plan.Hit);
    Reception->TickPlayer(nullptr, Plan.Eye, Plan.Aim, Plan.Hit, 0, 5);
    Reception->HandleUse(nullptr, Plan.Eye, Plan.Aim, Plan.Hit);
    Reception->HandleUse(nullptr, DoorKey.Eye, DoorKey.Aim, DoorKey.Hit);
    const bool bWrongKey = Reception->HasKey() && !Gate->HasStairKey() && Gate->HandleUse(nullptr, Lock.Eye, Lock.Hit) &&
        !Gate->IsUnlockInProgress() && Door->IsOpeningLocked();
    Gate->TickPlayer(nullptr, 0.51f);
    const bool bStairKey = Gate->HandleUse(nullptr, FloorKey.Eye, FloorKey.Hit) && Gate->HasStairKey() &&
        Environment->StairKeyTarget->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Reception->HasKey();
    Reception->HandleUse(nullptr, DoorKey.Eye, DoorKey.Aim, DoorKey.Hit);
    Gate->HandleUse(nullptr, FloorKey.Eye, FloorKey.Hit);
    const auto FloorOneStats = Runtime->GetCaughtRunStats();
    const bool bFloorOneKeys = FloorOneStats.Floor == 1 && FloorOneStats.KeysTaken == 2;
    Report.SetBoolField(TEXT("runCountsBothRealFloorOneKeysOnce"), bFloorOneKeys);

    const bool bTurn = Gate->HandleUse(nullptr, Lock.Eye, Lock.Hit) && Gate->IsUnlockInProgress();
    Gate->TickPlayer(nullptr, 0.85f);
    const bool bStillLocked = Door->IsOpeningLocked();
    Gate->TickPlayer(nullptr, 0.01f);
    const bool bCommit = Gate->IsUnlocked() && !Door->IsOpeningLocked() && Gate->HasStairKey() &&
        Gate->IsHoldingExit() && FMath::IsNearlyZero(Door->GetDoorOpenAngle());
    Gate->TickPlayer(nullptr, 0.15f);
    const bool bCrack = FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), 10.0f, 0.01f) && !Door->IsPassable();
    Gate->TickPlayer(nullptr, 0.55f);
    const bool bPushed = !Gate->IsUnlockInProgress() && PushExit(*Door);
    Report.SetBoolField(TEXT("receptionKeyCannotUnlockExit"), bWrongKey);
    Report.SetBoolField(TEXT("stairKeyTakenIndependently"), bStairKey);
    Report.SetBoolField(TEXT("exitUnlockTimingAndRetainedStairKey"), bTurn && bStillLocked && bCommit && bCrack);
    Report.SetBoolField(TEXT("unlockedDoorPushesOpen"), bPushed);
    if (!bPushed) return false;

    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    if (!Pawn) return false;
    const auto PoseAt = [&](StairPoint Point)
    {
        const FVector At = Stair->ToWorld(Point);
        Pawn->SetActorLocation(At + FVector::UpVector * Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
            false, nullptr, ETeleportType::TeleportPhysics);
    };

    PoseAt({0.70f, 0, 1.38f});
    Runtime->UpdateWalkableStair(*Pawn, 0.016f);
    const bool bBelowThreshold = !Door->IsOpeningLocked() && Runtime->GetOpeningFloor() == 1;
    PoseAt({0.70f, 0, 1.42f});
    Runtime->UpdateWalkableStair(*Pawn, 0.016f);
    const bool bSealed = Door->IsOpeningLocked() && Runtime->GetOpeningFloor() == 1;
    FinishMotion(*Door);
    const double BeforeZ = Pawn->GetActorLocation().Z;
    Runtime->UpdateWalkableStair(*Pawn, 0.25f);
    const bool bLatchDelay = Runtime->GetOpeningFloor() == 1;
    Runtime->UpdateWalkableStair(*Pawn, 0.06f);
    const bool bRebased = Runtime->GetOpeningFloor() == 2 && Runtime->GetOpeningFloorSeed() == -1444133316 &&
        FMath::IsNearlyEqual(Pawn->GetActorLocation().Z - BeforeZ, 350.0, 0.01) && Runtime->GetLoadedChunkCount() == 9 &&
        !Gate->HasStairKey() && !Reception->HasKey();
    Report.SetBoolField(TEXT("exitSealsAtOnePointFourMetres"), bBelowThreshold && bSealed);
    Report.SetBoolField(TEXT("waitsBeforeFloorChange"), bLatchDelay);
    Report.SetBoolField(TEXT("rebasesPawnAndStreamsUnityFloorTwoSeed"), bRebased);
    const auto FloorTwoArrivalStats = Runtime->GetCaughtRunStats();
    const bool bRunStatsOnArrival = FloorTwoArrivalStats.Floor == 2 &&
        FloorTwoArrivalStats.KeysTaken == FloorOneStats.KeysTaken &&
        FloorTwoArrivalStats.Seconds == FloorOneStats.Seconds &&
        FloorTwoArrivalStats.ZonesVisited == FloorOneStats.ZonesVisited &&
        FloorTwoArrivalStats.DoorsBroken == FloorOneStats.DoorsBroken;
    Report.SetBoolField(TEXT("runAdvancesFloorImmediatelyAndRetainsTotals"), bRunStatsOnArrival);
    Report.SetNumberField(TEXT("floorTwoSeed"), Runtime->GetOpeningFloorSeed());
    if (!bRebased) return false;
    if (Oracle.Num() && !CompareFloor(*Runtime, Oracle[1], *RecordFloor()))
    {
        Report.SetArrayField(TEXT("deepFloors"), MoveTemp(FloorEvidence));
        return false;
    }

    Stair = Runtime->GetWalkableStair();
    if (!Stair) return false;
    PoseAt(Geometry::Waypoints[4]);
    Runtime->UpdateWalkableStair(*Pawn, 0.10f);
    auto* FarDoor = Stair->GetFarDoor();
    if (FarDoor) FinishMotion(*FarDoor);
    const bool bFarOpened = Stair->FarDoorPassable();
    PoseAt({0, Geometry::FarY, -4.1f});
    Runtime->UpdateWalkableStair(*Pawn, 0.10f);
    if (FarDoor) FinishMotion(*FarDoor);
    Runtime->UpdateWalkableStair(*Pawn, 0.10f);
    const bool bFarLatched = FarDoor && FarDoor->IsOpeningLocked() && Stair->FarDoorLatched();
    Report.SetBoolField(TEXT("farDoorOpensAndClosesAfterWalkOut"), bFarOpened && bFarLatched);

    auto* Phone = Runtime->GetPhone();
    const auto* LowerStation = Runtime->GetOpeningStation();
    const auto* LowerExit = Runtime->GetExitEnvironment();
    const auto* Outgoing = Runtime->GetOutgoingStair();
    const FFrontRoomsDoorEdgeKey FloorTwoEdge{FIntPoint(150, 83), true};
    const bool bLowerLayout = Runtime->GetOpeningPlanHash() == 0x3c766d3d13e719b9ULL &&
        Runtime->GetExitDoorEdge() == FloorTwoEdge && LowerStation && LowerStation->PropsMissing == 0 &&
        LowerStation->ChargerPresentation.IsValid() && LowerExit && LowerExit->StairKeyTarget.IsValid() &&
        Outgoing && Outgoing != Stair && Gate->HasFloorKeyRule();
    Report.SetBoolField(TEXT("unityFloorTwoWaitingStationStairKeyAndCharger"), bLowerLayout);
    if (!bLowerLayout) return false;

    Phone->TickPhone({}, 0.0f, 0.0f, true);
    const bool bInitialPhone = FMath::IsNearlyEqual(Phone->GetCharge01(), 105.0f / 240.0f) && Phone->GetSegments() == 4;
    const bool bRaised = Phone->HandlePhoneInput(true, true);
    Phone->TickPhone({}, 0.0f, 0.35f, true);
    const bool bPhoneGait = Phone->ShouldSlowWorldInput() && Phone->GetPose() == EFrontRoomsPhonePose::Up;
    Phone->HandlePhoneInput(true, true);
    const bool bChargerTaken = TakeStationCharger(*Phone, *Pawn, *LowerStation);
    Report.SetBoolField(TEXT("phoneBeginsInPocketAndUsesSlowGait"), bInitialPhone && bRaised && bPhoneGait);
    Report.SetBoolField(TEXT("authoredWaitingStationChargerCanBeTaken"), bChargerTaken);

    const FTarget DepotKey = AimAtKey(*World, *LowerExit->StairKeyTarget.Get(),
        LowerStation->FloorKeyPose.GetRotation().GetForwardVector());
    const bool bTakeSecond = DepotKey.Hit.GetComponent() == LowerExit->StairKeyTarget.Get() &&
        Gate->HandleUse(nullptr, DepotKey.Eye, DepotKey.Hit) && Gate->HasStairKey();
    const bool bFloorTwoKeys = Runtime->GetCaughtRunStats().KeysTaken == 3;
    Report.SetBoolField(TEXT("runCountsTheNextFloorsOwnKey"), bFloorTwoKeys);
    const FVector AtSecondExit = Outgoing->ToWorld({0.0f, 0, 0.0f});
    Runtime->RefreshAtWorldLocation(AtSecondExit - FVector::ForwardVector * 80);
    auto* SecondDoor = Runtime->FindLoadedDoor(FloorTwoEdge);
    if (!SecondDoor) return false;
    const FVector OnSecondLeaf = SecondDoor->GetActorTransform().TransformPosition(FVector(55, 0, 110));
    const FTarget SecondLock = TargetFrom(*World, OnSecondLeaf - Runtime->GetActorForwardVector() * 105 + FVector::UpVector * 52,
        OnSecondLeaf);
    const bool bUnlockSecond = SecondLock.Hit.GetActor() == SecondDoor && Gate->HandleUse(nullptr, SecondLock.Eye, SecondLock.Hit) &&
        Gate->IsUnlockInProgress();
    Gate->TickPlayer(nullptr, 1.55f);
    const bool bSecondPush = bUnlockSecond && Gate->IsUnlocked() && PushExit(*SecondDoor);
    Report.SetBoolField(TEXT("floorTwoUsesItsOwnKeyAndUnlocksItsOwnExit"), bTakeSecond && bSecondPush);
    if (!bSecondPush) return false;

    const FVector SecondThreshold = Outgoing->ToWorld({0.70f, 0, 1.42f});
    Pawn->SetActorLocation(SecondThreshold + FVector::UpVector * Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
        false, nullptr, ETeleportType::TeleportPhysics);
    Runtime->UpdateWalkableStair(*Pawn, 0.016f);
    const bool bSecondSeal = SecondDoor->IsOpeningLocked();
    FinishMotion(*SecondDoor);
    const double AtTwo = Pawn->GetActorLocation().Z;
    Runtime->UpdateWalkableStair(*Pawn, 0.31f);
    const bool bThirdFloor = Runtime->GetOpeningFloor() == 3 && Runtime->GetOpeningFloorSeed() == -1853396566 &&
        Runtime->GetExitDoorEdge() == FFrontRoomsDoorEdgeKey{FIntPoint(146, 84), true} &&
        FMath::IsNearlyEqual(Pawn->GetActorLocation().Z - AtTwo, 350.0, 0.01) &&
        !Gate->HasStairKey() && Phone->HasCharger() && !Runtime->GetOpeningStation()->ChargerPresentation.IsValid();
    Report.SetBoolField(TEXT("streamsUnityFloorThreeWithFreshStairKeyAndRetainedCharger"), bSecondSeal && bThirdFloor);
    Report.SetNumberField(TEXT("floorThreeSeed"), Runtime->GetOpeningFloorSeed());

    bool bPassed = bRamps && bWrongKey && bStairKey && bTurn && bStillLocked && bCommit && bCrack && bPushed &&
        bBelowThreshold && bSealed && bLatchDelay && bRebased && bFarOpened && bFarLatched &&
        bInitialPhone && bRaised && bPhoneGait && bChargerTaken && bTakeSecond && bSecondPush && bSecondSeal && bThirdFloor &&
        bFloorOneKeys && bRunStatsOnArrival && bFloorTwoKeys;
    for (int32 Index = 2; bPassed && Index < Oracle.Num(); ++Index)
    {
        auto Case = RecordFloor();
        const bool bSameFloor = CompareFloor(*Runtime, Oracle[Index], *Case);
        const bool bLast = Index + 1 == Oracle.Num();
        const bool bArrival = bSameFloor && ArriveOnFloor(*Runtime, *Pawn, bLast, *Case);
        Case->SetBoolField(TEXT("incomingDoorOpensAndLatchesAndArmsRelay"), bArrival);
        bPassed = bArrival && (bLast || DescendFloor(*World, *Runtime, *Pawn, *Case));
        if (!bPassed)
            UE_LOG(LogTemp, Error, TEXT("Walkable-stair runtime verification stopped at floor %d."), Oracle[Index].Floor);
    }
    if (Oracle.Num()) Report.SetArrayField(TEXT("deepFloors"), MoveTemp(FloorEvidence));
    Pawn->Destroy();
    Runtime->Destroy();
    const bool bSaved = bPassed && SaveExitPreview(*World, PreviewLevel);
    if (bSaved && !PreviewLevel.IsEmpty()) Report.SetStringField(TEXT("previewLevel"), PreviewLevel);
    return bPassed && bSaved;
}

bool TestFrontRoomsVestibule(const FString& FloorOraclePath, FJsonObject& Report)
{
    constexpr int32 RunSeed = 20656953;
    TArray<FOracleFloor> Oracle;
    if (!LoadFloorOracle(FloorOraclePath, RunSeed, Oracle, Report) || Oracle.Num() < 2 || Oracle[0].bWalkable)
        return false;
    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return false;
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    if (!Runtime || !Pawn) return false;
    Runtime->Seed = RunSeed;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    FFrontRoomsExitSmokeAccess::BindRelay(*Runtime);

    const bool bPrepared = Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation());
    Report.SetBoolField(TEXT("preparedFloorOne"), bPrepared);
    if (!bPrepared) return false;
    const auto Initial = MakeShared<FJsonObject>();
    Report.SetObjectField(TEXT("firstFloor"), Initial);
    if (!CompareFloor(*Runtime, Oracle[0], *Initial)) return false;

    auto* Gate = Runtime->GetExitInteraction();
    const auto* Exit = Runtime->GetExitEnvironment();
    const auto* Station = Runtime->GetOpeningStation();
    const auto Edge = Runtime->GetExitDoorEdge();
    auto* Door = Runtime->FindLoadedDoor(Edge);
    if (!Gate || !Exit || !Station || !Door || !Door->IsOpeningLocked() || !Exit->StairKeyTarget.IsValid())
        return false;

    const auto Key = AimAtKey(*World, *Exit->StairKeyTarget.Get(), Station->FloorKeyPose.GetRotation().GetForwardVector());
    const FVector Facing = Runtime->GetActorForwardVector();
    const FVector LockPoint = Door->GetActorTransform().TransformPosition({55, 0, 110});
    const auto Lock = TargetFrom(*World, LockPoint - Facing * 105 + FVector::UpVector * 52, LockPoint);
    const bool bPushed = Key.Hit.GetComponent() == Exit->StairKeyTarget.Get() && Lock.Hit.GetActor() == Door &&
        Gate->HandleUse(nullptr, Key.Eye, Key.Hit) && Gate->HasStairKey() &&
        Gate->HandleUse(nullptr, Lock.Eye, Lock.Hit);
    if (bPushed) Gate->TickPlayer(nullptr, 1.56f);
    const bool bUnlocked = bPushed && Gate->IsUnlocked() && PushExit(*Door);
    Report.SetBoolField(TEXT("realKeyUnlocksVestibule"), bUnlocked);
    if (!bUnlocked) return false;

    constexpr double Tile = MapConstants::CellSizeMeters * 100.;
    const FVector Threshold = Runtime->GetActorTransform().TransformPosition({(Edge.Cell.Y + 1) * Tile, (Edge.Cell.X + .5) * Tile, 0});
    const FVector Side = Runtime->GetActorRightVector() * 70;
    const FVector WaitPoint = Threshold + Facing * 142 + Side;
    FHitResult Floor;
    const bool bShellCollision = World->LineTraceSingleByChannel(Floor, WaitPoint + FVector::UpVector * 20,
        WaitPoint - FVector::UpVector * 12, ECC_Visibility) &&
        Floor.GetActor() == Runtime && FMath::Abs(Floor.ImpactPoint.Z - WaitPoint.Z) < 1.0;
    Report.SetBoolField(TEXT("vestibuleFloorSupportsPlayer"), bShellCollision);
    Report.SetStringField(TEXT("vestibuleFloorHit"), GetNameSafe(Floor.GetComponent()));
    if (Floor.bBlockingHit) Report.SetNumberField(TEXT("vestibuleFloorOffsetCm"), Floor.ImpactPoint.Z - WaitPoint.Z);
    MoveFeet(*Pawn, Threshold + Facing * 138 + Side);
    Runtime->UpdateWalkableStair(*Pawn, .016f);
    const bool bTooShallow = !Door->IsOpeningLocked() && !Runtime->IsVestibuleMovementHeld();
    MoveFeet(*Pawn, WaitPoint);
    const FVector BeforeSwap = Pawn->GetActorLocation();
    Runtime->UpdateWalkableStair(*Pawn, .016f);
    const bool bSealing = Door->IsOpeningLocked() && Runtime->IsVestibuleMovementHeld();
    FinishMotion(*Door);
    Runtime->UpdateWalkableStair(*Pawn, .016f);
    Runtime->UpdateWalkableStair(*Pawn, .29f);
    const bool bBlackout = Runtime->GetOpeningFloor() == 1 && Runtime->IsVestibuleMovementHeld();
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    const bool bSwappedInPlace = Runtime->GetOpeningFloor() == 2 && Pawn->GetActorLocation().Equals(BeforeSwap, .01) &&
        !Runtime->IsVestibuleMovementHeld() && !Gate->HasStairKey();
    Report.SetBoolField(TEXT("sealsAtOnePointFourMetresAndWaitsThroughBlackout"), bTooShallow && bSealing && bBlackout);
    Report.SetBoolField(TEXT("swapsInPlaceAndResetsFloorKey"), bSwappedInPlace);
    if (!bSwappedInPlace) return false;
    const auto Lower = MakeShared<FJsonObject>();
    Report.SetObjectField(TEXT("lowerFloor"), Lower);
    if (!CompareFloor(*Runtime, Oracle[1], *Lower)) return false;

    auto* Arrival = FFrontRoomsExitSmokeAccess::VestibuleNorthDoor(*Runtime);
    const auto* Relay = Runtime->GetRelay();
    if (!Arrival || !Relay) return false;
    FFrontRoomsExitSmokeAccess::TickRelay(*Runtime, *Pawn);
    const bool bRelayHeld = !Relay->ReadDirector().armed;
    Runtime->UpdateWalkableStair(*Pawn, .29f);
    const bool bRelighting = Arrival->IsOpeningLocked();
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    const bool bNorthOpened = !Arrival->IsOpeningLocked() && PushExit(*Arrival);
    MoveFeet(*Pawn, Threshold + Facing * (Tile + 395));
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    const bool bNearDoor = !Arrival->IsOpeningLocked();
    MoveFeet(*Pawn, Threshold + Facing * (Tile + 405));
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    const bool bSealedNorth = Arrival->IsOpeningLocked();
    FinishMotion(*Arrival);
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    if (!bSealedNorth) return false;
    MoveFeet(*Pawn, Threshold + Runtime->GetActorRightVector() * (3 * MapConstants::ChunkSizeMeters * 100));
    const bool bStreamedAway = Runtime->RefreshAtWorldLocation(Pawn->GetActorLocation());
    Runtime->UpdateWalkableStair(*Pawn, .02f);
    const bool bShellGone = bStreamedAway && !FFrontRoomsExitSmokeAccess::VestibuleNorthDoor(*Runtime);
    FFrontRoomsExitSmokeAccess::TickRelay(*Runtime, *Pawn);
    const bool bArrivalPassed = bRelighting && bNorthOpened && bNearDoor && bSealedNorth && bShellGone;
    const bool bRelayReleased = bRelayHeld && Relay->ReadDirector().armed;
    Report.SetBoolField(TEXT("northDoorRelightsLatchesAtFourMetresAndUnloads"), bArrivalPassed);
    Report.SetBoolField(TEXT("relayArmsAfterArrivalUnloads"), bRelayReleased);
    if (!bShellCollision || !bTooShallow || !bSealing || !bBlackout || !bArrivalPassed || !bRelayReleased) return false;
    auto* Phone = Runtime->GetPhone();
    if (Phone) Phone->TickPhone({}, 0.f, 0.f, true);
    const auto* LowerStation = Runtime->GetOpeningStation();
    const bool bCharger = Phone && LowerStation &&
        Runtime->RefreshAtWorldLocation(LowerStation->ChargerAimPoint) && TakeStationCharger(*Phone, *Pawn, *LowerStation);
    Report.SetBoolField(TEXT("officeChargerRetainedOnMixedRoute"), bCharger);
    if (!bCharger) return false;

    TArray<TSharedPtr<FJsonValue>> Later;
    bool bLater = true;
    for (int32 Index = 2; Index < Oracle.Num() && bLater; ++Index)
    {
        auto Case = MakeShared<FJsonObject>();
        Later.Add(MakeShared<FJsonValueObject>(Case));
        bLater = DescendFloor(*World, *Runtime, *Pawn, *Case) &&
            CompareFloor(*Runtime, Oracle[Index], *Case) &&
            ArriveOnFloor(*Runtime, *Pawn, Index == Oracle.Num() - 1, *Case);
    }
    Report.SetArrayField(TEXT("laterWalkableFloors"), MoveTemp(Later));
    return bLater;
}

bool TestFrontRoomsDescent(const FString& GoldenFolder, int32 RunSeed, int32 LastFloor, FJsonObject& Report)
{
    // The run at one tier all the way down, with the reception's gallery.
    const auto ReadRun = [&](const TCHAR* Name, int32 Columns, TFunctionRef<void(int32 Floor, const TArray<FString>& Words)> Use)
    {
        TArray<FString> Lines, Words;
        FFileHelper::LoadFileToStringArray(Lines, *(GoldenFolder / Name));
        for (const FString& Line : Lines)
            if (Line.ParseIntoArrayWS(Words) == Columns && Words[0] == TEXT("0") && FCString::Atoi(*Words[1]) == RunSeed &&
                FCString::Atoi(*Words[2]) <= LastFloor) Use(FCString::Atoi(*Words[2]), Words);
    };
    const auto CellAt = [](const TArray<FString>& Words, int32 Column)
    {
        return FIntPoint(FCString::Atoi(*Words[Column]), FCString::Atoi(*Words[Column + 1]));
    };
    TArray<FOracleFloor> Floors;
    ReadRun(TEXT("floors.txt"), 32, [&](int32 Floor, const TArray<FString>& Words)
    {
        if (Floor == 1 && Words[4] == TEXT("0")) return;
        Floors.Add({Floor, FCString::Atoi(*Words[5]), CellAt(Words, 16) - FIntPoint(0, 1), Words[15] == TEXT("1"),
            Words[18] == TEXT("1"), Words[27] == TEXT("1"), Words[31] == TEXT("-") ? FString() : Words[31]});
    });
    // A room that Unity found no place for when the floor began waits for the chunks that the player meets.
    TMap<int32, TArray<FString>> Rooms;
    ReadRun(TEXT("runs.txt"), 30, [&](int32 Floor, const TArray<FString>& Words)
    {
        if (Words[13] == TEXT("1") || Words[10] == TEXT("0")) Rooms.Add(Floor, Words);
    });
    if (Floors.Num() != LastFloor) return false;

    // A world of its own: a new map in the editor stops it if any test before this one left a world behind.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    if (!Runtime || !Pawn) return false;
    Runtime->Rules = FFrontRoomsGameRules::Current();
    Runtime->Seed = RunSeed;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    FFrontRoomsExitSmokeAccess::BindRelay(*Runtime);
    bool bPassed = Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation());
    FFrontRoomsExitSmokeAccess::SendRelayOnce(*Runtime);

    const auto SameRunRoom = [&](FJsonObject& Case)
    {
        const auto* Unity = Rooms.Find(Runtime->GetOpeningFloor());
        if (!Unity) return true;
        const auto* Room = FFrontRoomsExitSmokeAccess::RunRoom(*Runtime);
        const auto Is = [&](GridCoord Cell, int32 Column) { return FIntPoint(Cell.x, Cell.y) == CellAt(*Unity, Column); };
        const int32 Cells = FCString::Atoi(*(*Unity)[10]);
        const bool bSame = !Cells ? !Room : Room && int32(Room->cells.size()) == Cells && Is(Room->zone, 17) && Is(Room->axis, 19) &&
            Is(Room->cells.front(), 21) && Is(Room->outside, 23) && Is(Room->beyond, 25);
        Case.SetNumberField(TEXT("runRoomCells"), Room ? int32(Room->cells.size()) : 0);
        Case.SetBoolField(TEXT("unityRunRoomMatches"), bSame);
        if (!bSame) UE_LOG(LogTemp, Error, TEXT("Floor %d has another Run! room than Unity's %d cells."), Runtime->GetOpeningFloor(), Cells);
        return bSame;
    };
    TArray<TSharedPtr<FJsonValue>> Cases;
    for (int32 Index = 0; bPassed && Index < Floors.Num(); ++Index)
    {
        const auto Case = MakeShared<FJsonObject>();
        Cases.Add(MakeShared<FJsonValueObject>(Case));
        bPassed = CompareFloor(*Runtime, Floors[Index], *Case) && SameRunRoom(*Case) &&
            (Index == 0 || ArriveOnFloor(*Runtime, *Pawn, false, *Case)) &&
            (Index + 1 == Floors.Num() || DescendFloor(*World, *Runtime, *Pawn, *Case));
    }
    Report.SetArrayField(TEXT("floors"), MoveTemp(Cases));
    return bPassed;
}
#endif
