#include "FrontRoomsProceduralWorld.h"
#include "../../../UnrealCore/FrontRoomsMapArch.hpp"
#include "../../../UnrealCore/FrontRoomsRelayWithdraw.hpp"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsCameraJolts.h"
#include "FrontRoomsCaptions.h"
#include "FrontRoomsCaughtTv.h"
#include "FrontRoomsDoorHandles.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "SceneView.h"
#include "ConvexVolume.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWayfinding.h"
#include "FrontRoomsRoomAssets.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsRelayAudio.h"
#include "../../../UnrealCore/FrontRoomsDoorVision.hpp"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayerAudio.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsModuleCatalog.h"
#include "GameFramework/PlayerController.h"
#include "../../../UnrealCore/FrontRoomsRelayPursuit.hpp"
#include "../../../UnrealCore/FrontRoomsRelayInspectThreat.hpp"
#include "../../../UnrealCore/FrontRoomsRelayPerception.hpp"
#include "../../../UnrealCore/FrontRoomsWarnLamps.hpp"
#include "../../../UnrealCore/FrontRoomsWarningLampHold.hpp"
#include "Algo/Reverse.h"
#include "../../../UnrealCore/FrontRoomsRelaySweep.hpp"
#include "../../../UnrealCore/FrontRoomsRelaySteering.hpp"
#include "../../../UnrealCore/FrontRoomsRelayWay.hpp"
#include "../../../UnrealCore/FrontRoomsRunRecords.hpp"
#include "../../../UnrealCore/FrontRoomsWayCueToward.hpp"

namespace
{
    using namespace frontrooms::migration;
    namespace Relay = frontrooms::migration::relay;
    constexpr double CmPerMetre = 100.0;
    constexpr double Tile = MapConstants::CellSizeMeters * CmPerMetre;
    constexpr float ArrivalRetrySeconds = .5f;
    constexpr float RetryTimeoutSeconds = 10.f;
    constexpr float HuntSpeedCm = 260.f;
    constexpr float StepInListenSeconds = 1.5f;
    constexpr float GiveUpSeconds = 2.f;
    constexpr float StallSeconds = 3.f;
    const FIntPoint WalkSteps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    Relay::PursuitMotion PursuitMotion(EFrontRoomsRelayRigState State)
    {
        using StateType = EFrontRoomsRelayRigState;
        using Motion = Relay::PursuitMotion;
        switch (State)
        {
            case StateType::Dormant: return Motion::Dormant;
            case StateType::Listen: return Motion::Listen;
            case StateType::Hunt: return Motion::Hunt;
            case StateType::Search: return Motion::Search;
            case StateType::Chase: return Motion::Chase;
            case StateType::BreakDoor: return Motion::BreakDoor;
            case StateType::Wander: return Motion::Wander;
            case StateType::Away: return Motion::Away;
            case StateType::Arrive: return Motion::Arrive;
            case StateType::Withdraw: return Motion::Withdraw;
        }
        return Motion::Dormant;
    }

    FIntPoint Point(GridCoord Cell) { return {Cell.x, Cell.y}; }
    GridCoord Grid(FIntPoint Cell) { return {Cell.X, Cell.Y}; }

    FIntPoint CellOf(FVector Local) { return {FMath::FloorToInt32(Local.Y / Tile), FMath::FloorToInt32(Local.X / Tile)}; }
    FVector CellCenter(FIntPoint Cell) { return {(Cell.Y + .5) * Tile, (Cell.X + .5) * Tile, 0}; }
    Relay::Point ToRelay(FVector Local) { return {float(Local.Y / CmPerMetre), float(Local.Z / CmPerMetre), float(Local.X / CmPerMetre)}; }
    FVector ToLocal(Relay::Point P) { return {P.z * CmPerMetre, P.x * CmPerMetre, P.y * CmPerMetre}; }

    FFrontRoomsDoorEdgeKey EdgeKey(FIntPoint A, FIntPoint B)
    {
        return {{FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)}, A.X == B.X};
    }

    bool IsWindowLite(const FHitResult& Hit)
    {
        return Hit.GetActor() && Hit.GetActor()->IsA<AFrontRoomsStreamedWindow>() && Hit.GetComponent() &&
            Hit.GetComponent()->GetFName() == TEXT("GlassPaneCollision");
    }

    bool IsPlayerSightLite(const FHitResult& Hit)
    {
        if (IsWindowLite(Hit)) return true;
        const auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor());
        return Door && Door->PassesPlayerVisionLite(Hit.GetComponent(), Hit.ImpactPoint);
    }

    // Walls, columns, doors and glass stop the pursuer for good. The rooms' furniture is the map's own movable collision.
    bool IsFurniture(const AActor& Map, const UPrimitiveComponent* Part)
    {
        return Part && Part->GetOwner() == &Map && Part->GetCollisionObjectType() == ECC_WorldDynamic;
    }

#if !UE_BUILD_SHIPPING
    TAutoConsoleVariable<int32> CVarRelayPlainWalk(TEXT("FrontRooms.Relay.PlainWalk"), 0,
        TEXT("1 walks the pursuer straight at every crossing, sliding along what it meets, to compare."));
#endif

    bool InAreaOrRing(CellRect Area, FIntPoint Cell)
    {
        return Cell.X >= Area.x - 1 && Cell.X <= Area.x + Area.w &&
            Cell.Y >= Area.y - 1 && Cell.Y <= Area.y + Area.h;
    }
}

struct AFrontRoomsProceduralWorld::FRuntimeRelay
{
    TWeakObjectPtr<AFrontRoomsRelayActor> Actor;
    FFrontRoomsRelayPlayerFrame Player;
    TSet<FIntPoint> ExploredFloor;
    TOptional<FVector> StationTake;
    TOptional<Relay::Call> ArrivalCall;
    Relay::RecentHeading PlayerHeading;
    std::optional<Relay::SweepPlan> Sweep;
    Relay::Point SweepHeading;
    float SweepLeft = 0.f;
    int32 SweepWaypoint = INDEX_NONE;
    float SweepLegWarning = 0.f;
    bool bSweepOpenLicenses = false;
    Relay::Pursuit Pursuit;
    Relay::Perception Perception;
    TOptional<lamps::WarnLamps> WarningLights;
    TMap<FIntPoint, TSharedPtr<lamps::WarningLampHold>> WarningHolds;
    float HunterClock = 0.f;
    Relay::InspectThreat InspectThreat;
    TOptional<FVector> ListenPoint;
    TOptional<FIntPoint> SeenCrossCell;
    float SeenCrossAt = -Relay::Unreachable;
    float LastSeenAt = -Relay::Unreachable;
    bool bCautiousSpent = false;
    Relay::PathField PlayerField{Relay::PlayerFieldCap};
    Relay::SafeDoorBeat SafeDoor;
    FVector SafeDoorFacing = FVector::ForwardVector;
    FVector SafeDoorStoppedAt = FVector::ZeroVector;
    bool bSafeDoorRoute = false;
    float SafeDoorRayAt = 0.f;
    float SafeDoorWallMuffle = 0.f;
    double SightLiteRayAt = 0.;
    float SightLiteCost = 0.f;
    Relay::RelayWay Way;
    FVector WayAt = FVector::ZeroVector;
    float WayBuiltAt = -Relay::Unreachable;
    bool bWayMoving = false;
    bool bMoving = false;
    // Why this visit came, and whether it hunted a frame ago.
    TOptional<Relay::Cause> VisitCause;
    bool bHunted = false;
    TOptional<FIntPoint> FieldRoot;
    TOptional<FIntPoint> LastSeenCell;
    TOptional<FVector> LastSeenWorld;
    TOptional<FVector> HeardStep;
    FVector LastKnown = FVector::ZeroVector;
    float FieldAge = 0.f;
    float StepClock = 0.f;
    bool bLastStepSprint = false;
    bool bSawLastFrame = false;
    bool bCaught = false;
    FVector ArrivalGoal = FVector::ZeroVector;
    TOptional<FVector> ArrivalFeet;
    float ArmTime = 0.f;
    float StateTime = 0.f;
    float NoProgress = 0.f;
    float LookLeft = 0.f;
    float PatrolLeft = 0.f;
    struct FWithdraw
    {
        TOptional<FFrontRoomsDoorEdgeKey> Open;
        Relay::AwayReason Reason = Relay::AwayReason::ExitReached;
        float StartedAt = -1.f;
        float Retry = 0.f, Seen = 0.f, Watched = 0.f;
        bool bPicked = false, bTerminal = false, bRepicked = false, bSpent = false;
        TArray<FIntPoint> InterruptedRoute;
        int32 InterruptedRouteIndex = 0;
    } Withdraw;
    float WindowTime = -1.f;
    FVector RouteGoal = FVector::ZeroVector;
    FVector Progress = FVector::ZeroVector;
    FVector WindowFrom = FVector::ZeroVector;
    FVector WindowTo = FVector::ZeroVector;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> PushedDoor;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> BreakingDoor;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> PendingBracedDoor;
    bool bBracedBreak = false;
    TOptional<FFrontRoomsDoorEdgeKey> ListeningDoor;
    EFrontRoomsRelayRigState BreakResume = EFrontRoomsRelayRigState::Hunt;
    FVector BreakingGoal = FVector::ZeroVector;
    FVector PushedDoorCrossing = FVector::ZeroVector;
    FVector BreakCrossing = FVector::ZeroVector;
    float PushedAt = 0.f;
    float DoorListenTime = 0.f;
    float BreakSeconds = 0.f;
    float BreakStartingClock = 0.f;
    int32 Blows = 0;
    int32 BlowCount = 0;
    bool bDoorBlow = false;
    bool bFinalDoorBlow = false;
    TArray<FIntPoint> Route;
    int32 RouteIndex = 0;
    Relay::RelaySteering Steering;
    TSet<FFrontRoomsDoorEdgeKey> OpenLicenses;
    TSet<FFrontRoomsDoorEdgeKey> BreakLicenses;
    TArray<FIntPoint> SearchSpots;
    int32 SearchIndex = 0;
    bool bGiveUp = false;
    bool bCautiousSearch = true;
    bool bSightSearch = false;
    float PendingRetry = 0.f;
    float ArrivalClock = 0.f;
    float RepickClock = 0.f;
    float RepickRetry = 0.f;
    int32 Floor = 0;
    uint32 Rng = 1u;
    int32 ExploredBefore = 0;
    bool bFirstSendDone = false;
    bool bFirstArrival = false;
    bool bRepicking = false;

    int32 ReadTier() const { return FMath::Clamp(1 + (ExploredBefore + ExploredFloor.Num()) / 150, 1, 5); }

    // Where a new route sets out from. On a way round furniture the body may stand in the cell beside its leg.
    FIntPoint RouteCell(FIntPoint Body) const
    {
        return Point(Steering.RouteCell(Grid(Body),
            Route.IsValidIndex(RouteIndex) ? std::optional(Grid(Route[RouteIndex])) : std::nullopt));
    }

    // What the drawn body has to respect. Nothing of it reaches the pursuer's own steering or senses.
    FFrontRoomsRelayStage StageBody(const AFrontRoomsProceduralWorld& World, bool bFrozen) const;
    TOptional<FIntPoint> NextCell(FIntPoint At) const;

    // The walking body between two points on the floor, as wide and as tall as it is on its way.
    FCollisionQueryParams WalkQuery() const;
    bool Fits(const AFrontRoomsProceduralWorld& World, FVector Feet, bool bFurniture) const;
    bool Meets(const AFrontRoomsProceduralWorld& World, FVector From, FVector To, bool bFurniture, FHitResult& Hit) const;
    // One step to a point: straight, round the furniture, or through it if there is no way round. True on arrival.
    // With Enter it only has to get into that cell. A last point that furniture covers is reached beside it.
    bool Walk(AFrontRoomsProceduralWorld& World, FVector Target, float SpeedCm, float Seconds, bool bLast,
        TOptional<FIntPoint> Enter = {});
};

bool AFrontRoomsProceduralWorld::IsRelayCaught() const
{
    return RelayRun && RelayRun->bCaught;
}

bool AFrontRoomsProceduralWorld::RelayInterruptsWatch() const
{
    if (!RelayLayer || !RelayLayer->IsReleased()) return false;

    const auto& Rig = RelayLayer->ReadRigFrame();
    const bool bChasing = Rig.State == EFrontRoomsRelayRigState::Chase;
    if (bChasing || Rig.bLockedOn) return true;
    if (!RelayRun || !RelayRun->Actor.IsValid()) return false;
    const auto& Run = *RelayRun;
    if (Run.InspectThreat.Blocks(true, false, false, Run.HunterClock, Run.BreakSeconds, Run.BlowCount, false))
        return true;
    if (!RelayLayer->ReadSight().bRelayLit) return false;

    const auto* Pawn = Cast<APawn>(Run.Player.Actor.Get());
    const auto* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    const auto* Local = Controller ? Controller->GetLocalPlayer() : nullptr;
    FSceneViewProjectionData Projection;
    if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
        !Local->GetProjectionData(Local->ViewportClient->Viewport, Projection) || !Projection.IsPerspectiveProjection())
        return false;

    FConvexVolume Frustum;
    GetViewFrustumBounds(Frustum, Projection.ComputeViewProjectionMatrix(), true, true);
    auto Viewer = Run.Player;
    Viewer.Eye = Projection.ViewOrigin;
    const auto See = [&](float Height)
    {
        const FVector Sample = Rig.Feet + FVector::UpVector * Height;
        const FVector Offset = Projection.ViewRotationMatrix.TransformVector(Sample - Viewer.Eye);
        return Offset.Z <= Viewer.ReferenceFarCm && Frustum.IntersectPoint(Sample) && CanSeeRelayPoint(Viewer, Sample);
    };
    return See(160.f) && See(195.f);
}

bool AFrontRoomsProceduralWorld::ShouldDeferExitSeal() const
{
    if (!RelayRun || !RelayLayer->IsReleased()) return false;
    const auto* Actor = RelayRun->Actor.Get();
    // The stair seal is checked before the Relay ticks. Wait on the entry frame as well as the ensuing beat.
    return RelayRun->SafeDoor.HoldsExitSeal(Actor && Actor->GetState() == EFrontRoomsRelayRigState::Chase);
}

int32 AFrontRoomsProceduralWorld::GetLiveTier() const
{
    return RelayRun ? FMath::Max(Tier, RelayRun->ReadTier()) : FMath::Max(1, Tier);
}

bool AFrontRoomsProceduralWorld::RelayCellLoaded(FIntPoint Cell) const
{
    return LoadedChunkSnapshot(Cell) != nullptr;
}

const AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::GetRelayBreakingDoor() const
{
    if (!RelayRun || !RelayRun->Actor.IsValid() || RelayRun->Actor->GetState() != EFrontRoomsRelayRigState::BreakDoor)
        return nullptr;
    return RelayRun->BreakingDoor.Get();
}

bool AFrontRoomsProceduralWorld::RelaySanctuary(FIntPoint Cell) const
{
    return Opening && (Opening->Reservation.IsReserved(Grid(Cell)) ||
        Opening->InFirstFloorStartStrip(Grid(Cell)));
}

Relay::AcousticPassage AFrontRoomsProceduralWorld::RelayPassage(FIntPoint A, FIntPoint B) const
{
    if (!RelayCellLoaded(A) || !RelayCellLoaded(B) || RelaySanctuary(A) || RelaySanctuary(B)) return {};
    const auto Edge = TryRuntimeEdge(A, B).Get(EdgeKind::Wall);
    switch (Edge)
    {
        case EdgeKind::Open:
        case EdgeKind::Arch:
            return {Edge, 0.f};
        case EdgeKind::Window:
            return {Edge, IsWindowOpen(EdgeKey(A, B)) ? 0.f : Relay::ShutOpening};
        case EdgeKind::Door:
        {
            const auto Key = EdgeKey(A, B);
            const AFrontRoomsStreamedDoor* Door = FindLoadedDoor(Key);
            const FFrontRoomsStreamedDoorRest* Rest = DoorRest.Find(Key);
            const float Angle = Door ? Door->GetDoorOpenAngle() : Rest ? Rest->Angle : 0.f;
            const bool bBroken = Door ? Door->IsBroken() : Rest && Rest->bBroken;
            const bool bAjar = Door ? Door->IsRelayAjar() : Rest && Rest->bRelayAjar;
            return {Edge, bBroken || Angle >= AFrontRoomsStreamedDoor::PassableDegrees ? 0.f :
                bAjar || Angle > 0.f ? Relay::AjarOpening : Relay::ShutOpening};
        }
        default:
            return {};
    }
}

bool AFrontRoomsProceduralWorld::HasRelayCome() const
{
    return RelayLayer && (RelayLayer->IsReleased() || (RelayRun && RelayRun->bFirstSendDone));
}

AFrontRoomsRelayActor* AFrontRoomsProceduralWorld::GetRelayOnFloor(bool* bOutWalks) const
{
    auto* Actor = RelayRun && RelayLayer && RelayLayer->IsReleased() ? RelayRun->Actor.Get() : nullptr;
    if (bOutWalks) *bOutWalks = Actor && RelayRun->bMoving;
    return Actor;
}

const Relay::RelayWay* AFrontRoomsProceduralWorld::ReadRelayWay() const
{
    if (!RelayRun || !RelayLayer || !RelayLayer->IsReleased() || !RelayRun->Actor.IsValid()) return nullptr;
    auto& Run = *RelayRun;
    const FVector Feet = Run.Actor->GetActorLocation();
    // A door it goes through or leaves behind changes the way without a step of its own.
    constexpr float DoorsReadEvery = .25f;
    if (FVector::DistSquared2D(Feet, Run.WayAt) > FMath::Square(25.) || Run.bMoving != Run.bWayMoving ||
        Run.HunterClock - Run.WayBuiltAt >= DoorsReadEvery || Run.HunterClock < Run.WayBuiltAt)
    {
        Run.WayAt = Feet;
        Run.bWayMoving = Run.bMoving;
        Run.WayBuiltAt = Run.HunterClock;
        const FTransform& Transform = GetActorTransform();
        Run.Way.Build(ToRelay(Transform.InverseTransformPosition(Feet)), Run.bMoving,
            ToRelay(Transform.InverseTransformVectorNoScale(Run.Actor->GetActorForwardVector()) * CmPerMetre),
            [this](GridCoord At) { return RelayCellLoaded(Point(At)); },
            [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); });
    }
    return &Run.Way;
}

float AFrontRoomsProceduralWorld::RelayWayMetres(FIntPoint Cell, bool bAhead) const
{
    const auto* Way = ReadRelayWay();
    return !Way ? Relay::Unreachable : bAhead ? Way->Ahead(Grid(Cell)) : Way->Body(Grid(Cell));
}

float AFrontRoomsProceduralWorld::RelayCeiling(FIntPoint Cell) const
{
    const ChunkSnapshot* Chunk = LoadedChunkSnapshot(Cell);
    if (!Chunk) return 290.f;
    const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
    return MapConstants::CeilingMeters(Chunk->height[LocalIndex(Cell.X - Origin.x, Cell.Y - Origin.y)]) * 100.f;
}

float AFrontRoomsProceduralWorld::RelayLampLevel(FIntPoint Cell) const
{
    const GridCoord Chunk = MapGenerator::ChunkOf(Grid(Cell));
    const auto* Loaded = Chunks.Find(Point(Chunk));
    if (!Loaded) return 0.f;
    const auto* Lamp = Loaded->Lighting.Fixtures.FindByPredicate([Cell](const auto& Fixture) { return Fixture.Cell == Cell; });
    return Lamp ? Lamp->Level() : 0.f;
}

void AFrontRoomsProceduralWorld::BindRelay()
{
    FFrontRoomsRelayMapQueries Query;
    Query.IsLoaded = [this](FIntPoint Cell) { return RelayCellLoaded(Cell); };
    Query.Passage = [this](FIntPoint A, FIntPoint B) { return RelayPassage(A, B); };
    Query.CrossingPoint = [this](FIntPoint A, FIntPoint B)
    {
        return RelayCrossingPoint(A, B);
    };
    Query.ExitLine = [this](FIntPoint Cell) -> TOptional<FFrontRoomsRelayExitLine>
    {
        if (!Opening || !Opening->Reservation.IsExit(Grid(Cell))) return {};
        const FIntPoint Front = Point(Opening->Reservation.exit->front);
        const FVector X = GetActorForwardVector();
        const FVector Threshold = GetActorTransform().TransformPosition(CellCenter(Front) + FVector(Tile * .5, 0, 0));
        return FFrontRoomsRelayExitLine{Front, Threshold, X};
    };
    // Under a lamp that it has put out itself the Relay still shows.
    Query.LampLevel = [this](FIntPoint Cell)
    {
        return IsDarkFromRelay(Cell) && Cell == CellOf(GetActorTransform().InverseTransformPosition(RelayLayer->ReadRigFrame().Feet)) ?
            1.f : RelayLampLevel(Cell);
    };
    Query.IsNonPhysicalCollider = [](const FHitResult& Hit)
    {
        return Hit.GetComponent() && Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore &&
            !IsWindowLite(Hit);
    };
    Query.IsPlayerSightLite = IsPlayerSightLite;
    Query.DeviceRedirect = [this](FVector Position) { return ClassifyRelayDevice(Position); };
    Query.HandoffDevice = [this](const Relay::Call& Call) { return TryRelayArrival(false, false, &Call); };
    Query.WalkToDevice = [this](const Relay::Call& Call) { RedirectRelayToDevice(Call); };
    RelayLayer->BindMap(this, MoveTemp(Query));
    RelayLayer->OnNoiseReported.AddUObject(this, &AFrontRoomsProceduralWorld::OnRelayNoiseReported);
    RelayLayer->OnWentAway.AddWeakLambda(this, [this]
    {
        if (RelayRun)
        {
            RelayRun->ArrivalFeet.Reset();
            RelayRun->Withdraw = {};
        }
        ResetRunRoomAlarm();
    });
    RelayLayer->OnPolicyEvent.AddWeakLambda(this, [this](const Relay::Event& Event)
    {
        if (!RelayRun) return;
        if (Event.kind == Relay::EventKind::DispatchRequested && Event.call) RelayRun->VisitCause = Event.call->cause;
        else if (Event.kind == Relay::EventKind::Perceived && RelayRun->VisitCause == Relay::Cause::Sweep)
            LearnRule(run_records::Rule::MakesItsRounds);
    });
    RelayLayer->OnRigParked.AddLambda([this](AActor* Actor)
    {
        if (IsValid(Actor)) Actor->Destroy();
        UFrontRoomsRelayAudioSubsystem::Reset(GetWorld());
    });
}

void AFrontRoomsProceduralWorld::BeginRelayRun()
{
    if (RelayRun) return;
    RelayRun = MakeShared<FRuntimeRelay>();
    RelayLayer->BeginRun({Rules.bEncounterPace, Rules.bGuaranteedEncounter, Rules.bGentleFirstMeeting});
    BeginRunRecords();
}

void AFrontRoomsProceduralWorld::ResetRelay(bool bNewRun)
{
    PendingWallpaperRelayStates.Reset();
    SettleRelayDoor();
    ResetWarnLook(bNewRun);
    RelayLayer->Park();
    if (bNewRun) CampaignRunStats.Reset();
    if (bNewRun || !RelayRun)
    {
        RelayRun.Reset();
        return;
    }
    RelayRun->ExploredBefore += RelayRun->ExploredFloor.Num();
    RelayRun->ExploredFloor.Reset();
    RelayRun->Floor = 0;
    RelayRun->ArmTime = 0.f;
    RelayRun->PendingRetry = 0.f;
    RelayRun->StationTake.Reset();
    RelayRun->Actor.Reset();
    RelayRun->ArrivalCall.Reset();
    RelayRun->ArrivalFeet.Reset();
    RelayRun->Withdraw = {};
    RelayRun->PlayerHeading = {};
    RelayRun->Sweep.reset();
    RelayRun->BreakingDoor.Reset();
    RelayRun->ListeningDoor.Reset();
    RelayRun->Pursuit.ResetVisit();
    RelayRun->InspectThreat.Clear();
    RelayRun->Perception.ClearVisit();
    RelayRun->WarningLights.Reset();
    RelayRun->WarningHolds.Reset();
    RelayRun->SeenCrossCell.Reset();
    RelayRun->ListenPoint.Reset();
    RelayRun->LastSeenAt = RelayRun->SeenCrossAt = -Relay::Unreachable;
    RelayRun->bCautiousSpent = false;
    RelayRun->FieldRoot.Reset();
    RelayRun->LastSeenCell.Reset();
    RelayRun->LastSeenWorld.Reset();
    RelayRun->bSawLastFrame = RelayRun->bSightSearch = false;
    RelayRun->SightLiteRayAt = 0.;
    RelayRun->SightLiteCost = 0.f;
}

bool AFrontRoomsProceduralWorld::CanSeeRelayPoint(const FFrontRoomsRelayPlayerFrame& Player, FVector Target) const
{
    namespace Vision = frontrooms::migration::door_vision;
    const auto See = [&](FVector Start)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayStepIn), false, Player.Actor.Get());
        if (RelayRun && RelayRun->Actor.IsValid()) Query.AddIgnoredActor(RelayRun->Actor.Get());
        int32 Lites = 0;
        for (int32 Pass = 0; Pass < 24; ++Pass)
        {
            const FVector Travel = Target - Start;
            if (Travel.SizeSquared() < 1.) return true;
            FHitResult Hit;
            if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Target, ECC_Visibility, Query)) return true;
            UPrimitiveComponent* Part = Hit.GetComponent();
            if (!Part) return false;
            if (IsPlayerSightLite(Hit))
            {
                if (Lites == Vision::MaxSightLites) return false;
                ++Lites;
                Start = Hit.ImpactPoint + Travel.GetSafeNormal() * Vision::RayStepCm;
            }
            else if (Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore) Query.AddIgnoredComponent(Part);
            else return false;
        }
        return false;
    };
    return See(Player.Eye) || (Player.PeekEye.IsSet() &&
        FVector::DistSquared(Player.Eye, Player.PeekEye.GetValue()) < FMath::Square(200.) && See(Player.PeekEye.GetValue()));
}

Relay::PlacementQueries AFrontRoomsProceduralWorld::RelayDeviceGraph() const
{
    Relay::PlacementQueries Map;
    Map.built = [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)); };
    Map.sanctuary = [this](GridCoord Cell) { return RelaySanctuary(Point(Cell)); };
    Map.passage = [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); };
    Map.center = [](GridCoord Cell) { return ToRelay(CellCenter(Point(Cell))); };
    return Map;
}

Relay::DeviceRedirect AFrontRoomsProceduralWorld::ClassifyRelayDevice(FVector Position) const
{
    if (!Opening || !RelayRun || !RelayRun->Actor.IsValid()) return Relay::DeviceRedirect::Queue;
    const auto& Run = *RelayRun;
    const auto& Pursuit = Run.Pursuit.Read();
    Relay::DeviceRedirectView View;
    View.motion = PursuitMotion(Run.Actor->GetState());
    View.caught = Run.bCaught;
    View.lockingOn = Pursuit.LockingOn();
    const auto& Director = RelayLayer->ReadDirector();
    View.fading = Pursuit.fading || RelayLayer->ReadEncounterTiming().HardEnded() ||
        (Director.phase == Relay::Phase::Fade && Director.fadeReason != Relay::AwayReason::GiveUp);
    View.atSafeDoor = Run.SafeDoor.Active();
    View.sweep = Run.Sweep.has_value();
    View.sightSearch = Run.bSightSearch;
    View.giveUp = Run.bGiveUp;
    View.playerSeesRelay = RelayLayer->ReadSight().bPlayerSeesRelay;
    View.warningStage = Pursuit.warning.Stage();
    View.warningMetres = Pursuit.warningMetres;
    const FTransform Transform = GetActorTransform();
    return Relay::RedispatchKind(View, Grid(CellOf(Transform.InverseTransformPosition(Run.Actor->GetActorLocation()))),
        Grid(CellOf(Transform.InverseTransformPosition(Position))), RelayDeviceGraph());
}

void AFrontRoomsProceduralWorld::RedirectRelayToDevice(const Relay::Call& Call)
{
    auto& Run = *RelayRun;
    const auto Raw = Grid(CellOf(ToLocal(Call.estimate)));
    const auto Cell = Relay::placement_detail::SnapEstimate(RelayDeviceGraph(), Raw);
    const FVector Goal = GetActorTransform().TransformPosition(Cell == Raw ? ToLocal(Call.estimate) : CellCenter(Point(Cell)));
    Run.ArrivalCall = Call;
    Run.ArrivalGoal = Goal;
    Run.ListenPoint = Goal;
    Run.bSightSearch = Run.bGiveUp = false;
    Run.bCautiousSearch = true;
    Run.SafeDoor.Clear();
    SetRelayRigState(EFrontRoomsRelayRigState::Hunt);
    LicenseRelayArrival();
    PlanRelayRoute(Goal, true);
    FFrontRoomsRelayRigFrame Frame = RelayLayer->ReadRigFrame();
    Frame.State = EFrontRoomsRelayRigState::Hunt;
    RelayLayer->UpdateRig(Frame);
}

bool AFrontRoomsProceduralWorld::TryRelayArrival(bool bRelaxed, bool bRepick, const Relay::Call* Handoff)
{
    auto& Run = *RelayRun;
    const auto& Player = Run.Player;
    const auto Pending = RelayLayer->ReadDirector().pending;
    const Relay::Call* Call = Handoff ? Handoff : bRepick ? Run.ArrivalCall.GetPtrOrNull() : Pending ? &*Pending : nullptr;
    if (!Call || (Handoff && !Run.Actor.IsValid()) ||
        (Player.bInSanctuary && Call->cause != Relay::Cause::Handoff)) return false;
    const FTransform Transform = GetActorTransform();
    const auto* Layout = Opening->Floor == 1 ? &Opening->Plan.layout :
        Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;

    auto Map = RelayDeviceGraph();
    Map.runGuard = [this](GridCoord Target) { return RelayRunGuard(Target); };
    Map.nearStation = [Layout](GridCoord Cell) { return Layout && InAreaOrRing(Layout->station, Point(Cell)); };
    Map.firstSendProtected = [this](GridCoord Cell)
    {
        return Opening->Floor == 1 ? Relay::NearFirstFloorWalk(Opening->Plan.layout, Cell) :
            Opening->FloorStation && Relay::NearWalk(Opening->FloorStation->walk, Cell);
    };
    Map.stairwell = [this](GridCoord Cell)
    {
        return Opening->Reservation.IsExit(Cell) || (Opening->Floor > 1 && Opening->Reservation.IsStart(Cell));
    };
    Map.fitsUnseen = [this, &Transform, &Player](Relay::Point P)
    {
        const FVector Feet = Transform.TransformPosition(ToLocal(P));
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayArrival), false, Player.Actor.Get());
        if (RelayRun->Actor.IsValid()) Query.AddIgnoredActor(RelayRun->Actor.Get());
        if (GetWorld()->OverlapBlockingTestByChannel(Feet + FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm,
            FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm,
                AFrontRoomsRelayActor::ProbeHalfCm), Query)) return false;
        return !CanSeeRelayPoint(Player, Feet + FVector::UpVector * 160.f) &&
            !CanSeeRelayPoint(Player, Feet + FVector::UpVector * 195.f);
    };
    for (const auto& Pair : Chunks)
        for (const FVector Local : Pair.Value.RelayEntries)
            if (const auto Cell = Grid(CellOf(Local)); !RunRoomExcludesRelayEntry(Cell))
                Map.entries.push_back({Cell, ToRelay(Local)});

    Relay::PlacementRequest Request;
    const bool bFirst = !Handoff && (bRepick ? Run.bFirstArrival : !Run.bFirstSendDone);
    const FVector Feet = Transform.InverseTransformPosition(Player.Feet);
    Request.playerCell = Grid(CellOf(Feet));
    Request.playerFeet = ToRelay(Feet);
    Request.playerForward = ToRelay(Transform.InverseTransformVectorNoScale(Player.Forward));
    Request.estimate = Call->estimate;
    if (bFirst && Opening->Floor == 1 && Run.StationTake)
        Request.estimate = ToRelay(Transform.InverseTransformPosition(*Run.StationTake));
    Request.estimateCell = Grid(CellOf(ToLocal(Request.estimate)));
    Request.errorCells = Call->errorCells;
    Request.firstSend = bFirst;
    Request.relaxed = bRelaxed;
    if (Opening->Floor == 1)
        Request.flowAnchor = Opening->Plan.layout.front;
    else if (Opening->Reservation.exit)
    {
        const bool bToStation = Opening->FloorStation && !Run.StationTake;
        Request.flowAnchor = bToStation ? Opening->StationBeacon.Get(Opening->FloorStation->layout.e1In) : Opening->Reservation.exit->front;
        Request.useDynamicFlowRoute = true;
        const auto* Arrows = Rules.bEncounterPace ? ReadWayfinding() : nullptr;
        if (Arrows && Arrows->Calm.Target() && Arrows->Calm.TargetIsStation() == bToStation)
        {
            Request.flowAnchor = Arrows->Calm.Target();
            Request.arrowsWay = way_cue::ArrowsWay(Arrows->Calm, Request.playerCell,
                [this](GridCoord At) { return RelayCellLoaded(Point(At)); });
        }
    }

    const bool bSweepCall = Call->cause == Relay::Cause::Sweep;
    const auto Heading = bRepick ? Run.SweepHeading : Run.PlayerHeading.Direction(Request.playerForward);
    std::optional<Relay::SweepPlan> Sweep;
    std::optional<Relay::Arrival> Placement;
    if (bSweepCall && !bFirst)
    {
        Sweep = Relay::SelectSweep(RelaySweepGraph(Map), Request, Heading, Run.Rng,
            [&](GridCoord First, const Relay::placement_detail::Walk* SafeRegion, bool bKeepRoute)
            {
                auto RequestAtWaypoint = Request;
                RequestAtWaypoint.estimateCell = First;
                RequestAtWaypoint.estimate = Map.center(First);
                RequestAtWaypoint.errorCells = 0;
                RequestAtWaypoint.keepRoute = bKeepRoute;
                if (SafeRegion)
                    RequestAtWaypoint.sweepRegion = [SafeRegion](GridCoord Cell) { return SafeRegion->Find(Cell) != nullptr; };
                return Relay::ChooseArrival(Map, RequestAtWaypoint, Run.Rng);
            }, RelayLayer->ReadSweepRules());
        if (Sweep) Placement = Sweep->placement;
    }
    else
    {
        if (bSweepCall)
        {
            auto Forward = Request.playerForward;
            const float Length = std::sqrt(Relay::placement_detail::FlatDot(Forward, Forward));
            Forward = Length > 0.f ? Relay::Point{Forward.x / Length, 0.f, Forward.z / Length} : Relay::Point{0.f, 0.f, 1.f};
            Request.estimate = {Request.playerFeet.x + 24.f * Forward.x, Request.playerFeet.y,
                Request.playerFeet.z + 24.f * Forward.z};
            Request.estimateCell = Grid(CellOf(ToLocal(Request.estimate)));
            Request.errorCells = 1;
        }
        Placement = Relay::ChooseArrival(Map, Request, Run.Rng);
    }
    if (!Placement) return false;
    const FVector Arrival = Transform.TransformPosition(ToLocal(Placement->feet));
    const FVector Goal = Transform.TransformPosition(ToLocal(Placement->goal));
    const float Ceiling = RelayCeiling(Point(Placement->cell));
    AFrontRoomsRelayActor* Actor = Run.Actor.Get();
    if (!Actor)
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Actor = GetWorld()->SpawnActor<AFrontRoomsRelayActor>(Arrival, FRotator::ZeroRotator, Params);
        if (!Actor) return false;
        if (!Actor->PrepareBody(Ceiling))
        {
            Actor->Destroy();
            return false;
        }
        Actor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
        FrontRoomsRoomAssets::LoadBrokenDoorsAhead();
    }
    if (Handoff)
    {
        EndRelayDoorBreak();
        SettleRelayDoor();
        SetRelayRigState(EFrontRoomsRelayRigState::Arrive);
        Run.SafeDoor.Clear();
        Run.WindowTime = -1.f;
        Run.SearchSpots.Reset();
        Run.LookLeft = Run.PatrolLeft = 0.f;
        Run.bSawLastFrame = Run.bSightSearch = false;
        Run.Pursuit.ResetVisit(true);
        Run.InspectThreat.Clear();
        Run.Perception.BeginDispatch(true);
    }
    Actor->StageAt(Arrival, Goal - Arrival, Ceiling);
    if (Handoff || bRepick) RelayLayer->UpdateRig(Actor->RigFrame());
    else if (!RelayLayer->CommitPlacement(Actor, Actor->RigFrame(), Goal, bSweepCall && bFirst ? 1 : 0))
    {
        Actor->Destroy();
        return false;
    }
    Run.Actor = Actor;
    Run.ArrivalFeet = Arrival;
    Run.Withdraw = {};
    Run.Sweep = MoveTemp(Sweep);
    if (Run.Sweep)
    {
        Run.SweepHeading = Heading;
        if (!bRepick) Run.SweepLeft = Relay::SweepSeconds[Run.ReadTier() - 1];
        Run.SweepWaypoint = INDEX_NONE;
        const auto First = Run.Sweep->waypoints.front();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: sweep %d waypoints from %d,%d, %d placement tries, rule B %d"),
            static_cast<int32>(Run.Sweep->waypoints.size()), First.x, First.y, Run.Sweep->tried, Run.Sweep->ruleB);
    }
    if (!bRepick) Run.ArrivalCall = *Call;
    Run.ArrivalGoal = Goal;
    Run.ArrivalClock = 0.f;
    Run.bRepicking = false;
    Run.bFirstArrival = bFirst;
    Run.bFirstSendDone |= bFirst;
    LicenseRelayArrival();
    UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: floor %d placement %d,%d, rung %d, stage %d, distance %.1f m"),
        Opening->Floor, Placement->cell.x, Placement->cell.y, Placement->rung, Placement->stage, Placement->warningMetres);
    return true;
}

void AFrontRoomsProceduralWorld::AdvanceRelayArrival(float DeltaSeconds)
{
    auto& Run = *RelayRun;
    AFrontRoomsRelayActor* Actor = Run.Actor.Get();
    if (!Actor || Actor->RigFrame().State != EFrontRoomsRelayRigState::Arrive) return;
    if (Run.bRepicking)
    {
        Run.RepickClock += DeltaSeconds;
        Run.RepickRetry -= DeltaSeconds;
        if (Run.RepickRetry > 0.f) return;
        Run.RepickRetry = ArrivalRetrySeconds;
        const bool bRelaxed = Run.RepickClock >= RetryTimeoutSeconds;
        if (!TryRelayArrival(bRelaxed, true) && bRelaxed) RelayLayer->NotifyAway(Relay::AwayReason::Timeout);
        return;
    }

    Run.ArrivalClock += DeltaSeconds;
    const float Delay = 3.f - (Run.ReadTier() - 1) * .25f;
    if (Run.ArrivalClock + .0001f < Delay) return;
    const FVector Feet = Actor->GetActorLocation();
    const FVector PlayerFeet = Run.Player.Feet;
    const FIntPoint At = CellOf(GetActorTransform().InverseTransformPosition(Feet));
    bool bClear = RelayCellLoaded(At) && !CanSeeRelayPoint(Run.Player, Feet + FVector::UpVector * 160.f) &&
        !CanSeeRelayPoint(Run.Player, Feet + FVector::UpVector * 195.f);
    if (bClear && !Run.bFirstArrival)
    {
        Relay::PathField Field(Relay::PlayerFieldCap);
        const FIntPoint PlayerCell = CellOf(GetActorTransform().InverseTransformPosition(PlayerFeet));
        Field.Build(Grid(PlayerCell), {}, [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)); },
            [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); });
        bClear = FMath::Min(Field.At(Grid(At)).metres, float(3.f * FVector::Dist(Feet, PlayerFeet) / CmPerMetre)) >= 39.f;
    }
    if (!bClear)
    {
        Run.bRepicking = true;
        Run.RepickClock = Run.RepickRetry = 0.f;
        return;
    }

    Run.StateTime = 0.f;
    Run.bGiveUp = false;
    Run.bCautiousSearch = true;
    if (!Run.ArrivalCall || Run.ArrivalCall->cause != Relay::Cause::Handoff)
    {
        Run.Pursuit.ResetVisit();
        Run.InspectThreat.Clear();
        Run.Perception.BeginDispatch(false);
    }
    Run.SafeDoor.Clear();
    Run.bSightSearch = false;
    Run.SeenCrossCell.Reset();
    Run.LastSeenAt = Run.SeenCrossAt = -Relay::Unreachable;
    Run.bCautiousSpent = false;
    Run.ListenPoint = Run.ArrivalGoal;
    Run.FieldRoot.Reset();
    Run.LastSeenCell.Reset();
    Run.LastSeenWorld.Reset();
    Run.bSawLastFrame = false;
    Run.LastKnown = Run.ArrivalGoal;
    Actor->ShowStepIn(RelayCeiling(At), FrontRoomsProceduralLighting::GetReduceFlashing());
    RelayLayer->UpdateRig(Actor->RigFrame());
    UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: stepped in at %s after %.2f s"), *At.ToString(), Run.ArrivalClock);
}

void AFrontRoomsProceduralWorld::TickRelay(APawn& Pawn, float DeltaSeconds)
{
    if (!Opening || DeltaSeconds <= 0.f || (RelayRun && RelayRun->bCaught)) return;
    const bool bFloorStartSealed = Opening->Floor == 1 ? IsEntranceSealed() : Opening->bArrivalDoorSealed;
    BeginRelayRun();
    if (RelayRun->Floor != Opening->Floor && RelayRun->Floor != 0) ResetRelay(false);
    RelayLayer->AdvanceRun(DeltaSeconds);
    auto& Run = *RelayRun;
    const auto* Capsule = Pawn.FindComponentByClass<UCapsuleComponent>();
    const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
    if (!Capsule || !Camera) return;
    Run.Player.Actor = &Pawn;
    Run.Player.Feet = Pawn.GetActorLocation() - FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight();
    Run.Player.Eye = Camera->GetComponentLocation();
    const auto* Preview=Cast<AFrontRoomsProceduralPreviewCharacter>(&Pawn);
    Run.Player.PeekEye=Preview ? Preview->GetDoorPeekEye() : TOptional<FVector>{};
    Run.Player.Forward = Pawn.GetViewRotation().Vector();
    Run.Player.ReferenceFarCm = 100.f * (FMath::Max(1, LoadedRadius) * MapConstants::ChunkSizeMeters - 2.f);
    const FIntPoint PlayerCell = CellOf(GetActorTransform().InverseTransformPosition(Run.Player.Feet));
    Run.Player.bInSanctuary = RelaySanctuary(PlayerCell);
    {
        using enum Relay::HeardResponse;
        const bool bHunts = RelayLayer->IsReleased() && RelayLayer->ReadRigFrame().State == EFrontRoomsRelayRigState::Hunt;
        const auto Heard = Run.Perception.Read().lastHeard;
        TickRunRecords(DeltaSeconds, bHunts && !Run.bHunted &&
            (Heard == Linked || Heard == Retargeted || Heard == Repeat || Heard == RepeatHeld));
        Run.bHunted = bHunts;
    }
    const bool bFloorOne = Opening->Floor == 1;
    const bool bInFirstStation = bFloorOne && Opening->Plan.layout.InStation(Grid(PlayerCell));
    if (!Phone->IsReaderOpen() && !Reception->IsCloseUpOpen())
    {
        // TickRelay follows start and stair updates, just as Unity counts the map region
        // after its own handoff updates and before the hunter can call Caught.
        const auto Cell = Grid(PlayerCell);
        const auto& Reservation = Opening->Reservation;
        const std::optional<GridCoord> ExitFront = Reservation.IsExit(Cell) ?
            std::optional<GridCoord>(Reservation.exit->front) : std::nullopt;
        const auto ZoneCell = campaign_stats::CountedZoneCell(Cell,
            Opening->InFirstFloorStartStrip(Cell), !bFloorOne && Reservation.IsStart(Cell),
            bInFirstStation, ExitFront);
        std::optional<GridCoord> RawZone;
        if (ZoneCell)
        {
            if (const auto* Snapshot = LoadedFloor == Opening->Floor ? LoadedChunkSnapshot(Point(*ZoneCell)) : nullptr)
            {
                const auto Origin = MapGenerator::Cell(Snapshot->coord, 0, 0);
                RawZone = Snapshot->zone[LocalIndex(ZoneCell->x - Origin.x, ZoneCell->y - Origin.y)];
            }
            else
            {
                // A frame's stream budget can leave the newly entered cell pending.
                // Unity's ZoneOf is pure in the floor seed and does not require a mesh.
                const auto FloorSeed = Opening->FloorSeed;
                MapGenerator Zones = bUseAuthoredModules && ModuleCatalog.IsValid() ?
                    MapGenerator(ModuleCatalog->Settings(FloorSeed)) : MapGenerator(FloorSeed);
                RawZone = Zones.ZoneOf(*ZoneCell).id;
            }
        }
        CampaignRunStats.Update(Opening->Floor, DeltaSeconds, campaign_stats::Phase::Playing, RawZone);
    }
    if (auto* Walker = Cast<AFrontRoomsSliceCharacter>(&Pawn))
    {
        const int32 Zone = RelayAudioZone(Run.Player.Feet, false);
        const bool bRun = IsRunRoomCell(Grid(PlayerCell));
        const bool bStation = bInFirstStation ||
            (Opening->FloorStation && Opening->FloorStation->layout.InStation(Grid(PlayerCell)));
        EFrontRoomsFootSurface Surface = EFrontRoomsFootSurface::Carpet;
        if (Zone == 4) Surface = EFrontRoomsFootSurface::Metal;
        else if (bStation || bRun) Surface = EFrontRoomsFootSurface::Vct;
        else if (Zone == 3) Surface = EFrontRoomsFootSurface::CarpetTile;
        constexpr float Density[] = {.55f, .4f, .3f, .15f, .4f};
        Walker->GetPlayerAudio()->SetFootSurface(Surface, Density[Zone]);
    }
    if (RelayCellLoaded(PlayerCell) && !Run.Player.bInSanctuary && !bInFirstStation) Run.ExploredFloor.Add(PlayerCell);

    if (Run.Floor == 0 && bFloorStartSealed)
    {
        Run.Floor = Opening->Floor;
        Run.Rng = static_cast<uint32>(Opening->FloorSeed) ^ 0x52211e17u;
        if (!Run.Rng) Run.Rng = 1u;
        RelayLayer->ArmFloor(Run.ReadTier(), bFloorOne);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: armed on floor %d, tier %d"), Run.Floor, Run.ReadTier());
    }
    if (Run.Floor == 0) return;
    Run.ArmTime += DeltaSeconds;
    Run.PlayerHeading.Sample(DeltaSeconds, ToRelay(GetActorTransform().InverseTransformPosition(Run.Player.Feet)));
    const float OnboardingTime = Reception->IsActive() ? Reception->GetOnboardingSeconds() : Run.ArmTime;
    // The reception with one door is a dead end: the first visit waits until the player is out of it.
    const bool bMayCome = !bFloorOne || Run.bFirstSendDone ||
        ((!Rules.bOneDoor || IsOutOfFirstRoom(PlayerCell)) && !(Opening->HallScene && Opening->HallScene->Scene.HoldsFirstVisit()));
    if (RelayLayer->ReadDirector().firstCallHeld && bMayCome && (Run.ExploredFloor.Num() >= 150 ||
        OnboardingTime >= RelayLayer->ReadPace().ReadRules().FirstSendSeconds()))
    {
        const FVector Station = Run.StationTake.Get(Opening->Station.TakePoint(GetActorLocation().Z));
        RelayLayer->HoldFirstCall(false);
        if (!RelayLayer->ReadDirector().pending) RelayLayer->ForceCall(Station, 0, Relay::Cause::Gate, true);
    }

    if (RelayLayer->ReadDirector().pending)
    {
        Run.PendingRetry -= DeltaSeconds;
        const bool bRelaxed = RelayLayer->ReadDirector().pendingTime + FMath::Min(DeltaSeconds, 1.f) > RetryTimeoutSeconds;
        if (Run.PendingRetry <= 0.f || bRelaxed)
        {
            TryRelayArrival(bRelaxed, false);
            Run.PendingRetry = ArrivalRetrySeconds;
        }
    }
    else Run.PendingRetry = 0.f;

    RelayPlayerStep(DeltaSeconds, Pawn);
    RelayLayer->Advance(DeltaSeconds, Run.ReadTier(), Run.Player);
    if (RelayLayer->IsReleased()) AdvanceReleasedRelay(DeltaSeconds);
    else
    {
        AdvanceRelayArrival(DeltaSeconds);
        FFrontRoomsRelayAudioFrame Audio;
        Audio.PlayerEye = Run.Player.Eye;
        Audio.Zone = RelayAudioZone(Run.Player.Feet);
        Audio.bSafe = Run.Player.bInSanctuary;
        if (const auto* Staged = GetStagedRelay(); Staged && IsPlayerInFirstRoom())
        {
            const auto& Scene = Opening->HallScene->Scene;
            Audio.Feet = Staged->GetActorLocation();
            Audio.bBehindGlass = true;
            Audio.bChaseGait = Scene.Moving() && Scene.Running();
            Audio.SpeedCm = !Scene.Moving() ? 0.f : 100.f * (Scene.Running() ? Relay::Pursuit::ChaseMetres(Run.ReadTier()) :
                frontrooms::migration::hall_scene::WalkSpeed);
        }
        if (const auto* Walker = Cast<AFrontRoomsSliceCharacter>(&Pawn))
        {
            Audio.Stamina = Walker->GetPlayerStamina01();
            Audio.bWinded = Walker->IsPlayerWinded();
        }
        UFrontRoomsRelayAudioSubsystem::UpdateRelay(GetWorld(), Audio, DeltaSeconds);
    }
    LatchRunRoomFirstSend(Run.bFirstSendDone || RelayLayer->IsReleased());
}

void AFrontRoomsProceduralWorld::ReportRelayStationTake(FVector At)
{
    BeginRelayRun();
    RelayRun->StationTake = At;
    RelayLayer->ReportNoise(At, Relay::NoiseKind::Device);
    RelayLayer->ReportDevice(At, TEXT("station"));
    // The alarm panel in the ceiling answers the take at once.
    if (const auto* Player = GetWorld()->GetFirstPlayerController(); Player && Player->GetPawn() && RelayLayer->ReadDirector().armed)
        UFrontRoomsRelayAudioSubsystem::PanelClicks(GetWorld(), GetStandingEye(*Player).GetLocation());
}

namespace
{
    struct FRelayCellVisit
    {
        FIntPoint Cell;
        int32 Parent;
        int32 Steps;
    };

    template<typename FPasses>
    TArray<FRelayCellVisit> WalkRelayCells(FIntPoint Root, int32 Reach, FPasses Passes)
    {
        TArray<FRelayCellVisit> Visits{{Root, INDEX_NONE, 0}};
        TSet<FIntPoint> Known{Root};
        for (int32 Cursor = 0; Cursor < Visits.Num(); ++Cursor)
        {
            const FRelayCellVisit Visit = Visits[Cursor];
            if (Visit.Steps >= Reach) continue;
            for (const FIntPoint Offset : WalkSteps)
            {
                const FIntPoint Next = Visit.Cell + Offset;
                if (Known.Contains(Next) || !Passes(Visit.Cell, Next)) continue;
                Known.Add(Next);
                Visits.Add({Next, Cursor, Visit.Steps + 1});
            }
        }
        return Visits;
    }

    TArray<FIntPoint> TraceRelayRoute(const TArray<FRelayCellVisit>& Visits, FIntPoint Goal)
    {
        TArray<FIntPoint> Path;
        int32 Index = Visits.IndexOfByPredicate([Goal](const FRelayCellVisit& Visit) { return Visit.Cell == Goal; });
        while (Index != INDEX_NONE)
        {
            if (Visits[Index].Parent == INDEX_NONE) break;
            Path.Add(Visits[Index].Cell);
            Index = Visits[Index].Parent;
        }
        Algo::Reverse(Path);
        return Path;
    }
}

TArray<EFrontRoomsRelayRigState, TInlineAllocator<4>> AFrontRoomsProceduralWorld::TakeWallpaperRelayStates()
{
    return MoveTemp(PendingWallpaperRelayStates);
}

void AFrontRoomsProceduralWorld::SetRelayRigState(EFrontRoomsRelayRigState State)
{
    auto& Run = *RelayRun;
    const auto Previous = Run.Actor->GetState();
    if (Previous != State && Previous == EFrontRoomsRelayRigState::Chase)
        Run.InspectThreat.EndChase(Run.HunterClock);
    if (State == EFrontRoomsRelayRigState::Dormant) Run.InspectThreat.Clear();
    if (Wallpaper && bFollowPlayer && Previous != State)
        PendingWallpaperRelayStates.Add(State);
    Run.Actor->SetState(State);
    if (State == EFrontRoomsRelayRigState::Hunt || State == EFrontRoomsRelayRigState::Search ||
        State == EFrontRoomsRelayRigState::Chase || State == EFrontRoomsRelayRigState::BreakDoor)
        Run.Sweep.reset();
    Run.StateTime = Run.NoProgress = 0.f;
    Run.Progress = Run.Actor->GetActorLocation();
    Run.Route.Reset();
    Run.RouteIndex = 0;
    Run.Steering.Reset();
    Run.ListeningDoor.Reset();
}

void AFrontRoomsProceduralWorld::LicenseRelayArrival()
{
    // It is on its way: from here on a catch can come, and its screen should not have to wait for its set.
    UFrontRoomsCaughtTv::Prepare(GetWorld());
    auto& Run = *RelayRun;
    Run.OpenLicenses.Reset();
    Run.BreakLicenses.Reset();
    const FTransform Transform = GetActorTransform();
    const FIntPoint Start = CellOf(Transform.InverseTransformPosition(Run.Actor->GetActorLocation()));
    const FIntPoint Goal = CellOf(Transform.InverseTransformPosition(Run.ArrivalGoal));
    if (Start == Goal) return;
    const auto Guard = RelayRunGuard(Grid(Goal));
    const auto Build = [&](bool bAnyDoor)
    {
        return WalkRelayCells(Start, 64, [&](FIntPoint A, FIntPoint B)
        {
            const Relay::AcousticPassage Edge = RelayPassage(A, B);
            if (!std::isfinite(Edge.cost) || Guard.Shuts(Grid(A), Grid(B))) return false;
            if (Edge.kind == EdgeKind::Window) return bSashPry && Edge.cost == 0.f;
            if (Edge.kind != EdgeKind::Door || Edge.cost < Relay::ShutOpening) return true;
            const AFrontRoomsStreamedDoor* Door = FindLoadedDoor(EdgeKey(A, B));
            return bAnyDoor || (Door && Door->RelayMayOpen());
        });
    };
    TArray<FIntPoint> Path = TraceRelayRoute(Build(false), Goal);
    if (Path.IsEmpty()) Path = TraceRelayRoute(Build(true), Goal);
    FIntPoint Previous = Start;
    for (const FIntPoint Next : Path)
    {
        const auto Key = EdgeKey(Previous, Next);
        const auto Edge = RelayPassage(Previous, Next);
        const auto* Door = FindLoadedDoor(Key);
        if (Edge.kind == EdgeKind::Door && Edge.cost >= Relay::ShutOpening && Door && Door->RelayMayOpen())
            Run.OpenLicenses.Add(Key);
        Previous = Next;
    }
    if (Run.Sweep)
    {
        const auto Map = RelayDeviceGraph();
        const auto SweepMap = RelaySweepGraph(Map);
        const auto PlayerFeet = ToRelay(Transform.InverseTransformPosition(Run.Player.Feet));
        Relay::PathField Field(Relay::PlayerFieldCap);
        Relay::placement_detail::BuildField(Field, Map, Grid(CellOf(ToLocal(PlayerFeet))));
        const auto Safe = Relay::WalkSweep(SweepMap, Grid(Start), 64, Relay::SweepDoors::Openable,
            Field, PlayerFeet, Run.Sweep->firstLegWarning);
        auto* Visit = Safe.Find(Grid(Goal));
        while (Visit && Visit->steps > 0)
        {
            const auto& Back = Safe.Visits()[Visit->parent];
            if (Map.passage(Back.cell, Visit->cell).cost >= Relay::ShutOpening)
                Run.OpenLicenses.Add(EdgeKey(Point(Back.cell), Point(Visit->cell)));
            Visit = &Back;
        }
    }
}

Relay::SweepMap AFrontRoomsProceduralWorld::RelaySweepGraph(const Relay::PlacementQueries& Graph) const
{
    return {Graph,
        [this](GridCoord Cell)
        {
            const auto* Chunk = LoadedChunkSnapshot(Point(Cell));
            if (!Chunk) return GridCoord{};
            const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
            return Chunk->zone[LocalIndex(Cell.x - Origin.x, Cell.y - Origin.y)];
        },
        [this](GridCoord A, GridCoord B)
        {
            const auto* Door = FindLoadedDoor(EdgeKey(Point(A), Point(B)));
            return Door && Door->RelayMayOpen();
        },
        [this](GridCoord A, GridCoord B)
        {
            const auto Key = EdgeKey(Point(A), Point(B));
            return RelayRun->OpenLicenses.Contains(Key) || RelayRun->BreakLicenses.Contains(Key);
        }};
}

bool AFrontRoomsProceduralWorld::PlanRelaySweepLeg(FIntPoint Goal, bool bOpenLicenses, bool bStartLeg)
{
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const auto From = Grid(Run.RouteCell(CellOf(Transform.InverseTransformPosition(Run.Actor->GetActorLocation()))));
    const Relay::Point Feet = ToRelay(Transform.InverseTransformPosition(Run.Player.Feet));
    const auto Map = RelayDeviceGraph();
    Relay::PathField Field(Relay::PlayerFieldCap);
    Relay::placement_detail::BuildField(Field, Map, Grid(CellOf(ToLocal(Feet))));
    const auto Walk = Relay::WalkSweep(RelaySweepGraph(Map), From, 64,
        bOpenLicenses ? Relay::SweepDoors::Licensed : Relay::SweepDoors::None, Field, Feet, Run.SweepLegWarning);
    const auto* Visit = Walk.Find(Grid(Goal));
    if (!Visit || (bStartLeg && Visit->steps == 0)) return false;

    if (bStartLeg) SetRelayRigState(EFrontRoomsRelayRigState::Wander);
    Run.Route.Reset();
    while (Visit->steps > 0)
    {
        Run.Route.Add(Point(Visit->cell));
        Visit = &Walk.Visits()[Visit->parent];
    }
    Algo::Reverse(Run.Route);
    Run.RouteIndex = 0;
    Run.RouteGoal = Transform.TransformPosition(CellCenter(Goal));
    Run.bSweepOpenLicenses = bOpenLicenses;
    return true;
}

bool AFrontRoomsProceduralWorld::NextRelaySweepLeg(bool bFirst)
{
    auto& Run = *RelayRun;
    const auto& Waypoints = Run.Sweep->waypoints;
    const int32 Count = static_cast<int32>(Waypoints.size());
    for (int32 Offset = 1; Offset <= Count; ++Offset)
    {
        const int32 Index = (Run.SweepWaypoint + Offset) % Count;
        // The leg and its replans keep one distance: the legs into and out of the first waypoint may pass nearer.
        Run.SweepLegWarning = Index == 0 || Run.SweepWaypoint == 0 ? Run.Sweep->firstLegWarning : Run.Sweep->legWarning;
        if (!PlanRelaySweepLeg(Point(Waypoints[Index]), bFirst && Index == 0, true)) continue;
        Run.SweepWaypoint = Index;
        return true;
    }
    return false;
}

bool AFrontRoomsProceduralWorld::PlanRelayRoute(FVector Goal, bool bUseLicenses)
{
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const FIntPoint Start = Run.RouteCell(CellOf(Transform.InverseTransformPosition(Run.Actor->GetActorLocation())));
    const FIntPoint Target = CellOf(Transform.InverseTransformPosition(Goal));
    if (Run.Sweep && Run.Actor->GetState() == EFrontRoomsRelayRigState::Wander)
        return PlanRelaySweepLeg(Target, Run.bSweepOpenLicenses, false);
    // It follows the player it chases through any door; any other walk keeps off the door a runner heads for.
    const auto State = Run.Actor->GetState();
    const bool bAfterPlayer = State == EFrontRoomsRelayRigState::Chase || State == EFrontRoomsRelayRigState::BreakDoor ||
        Run.Pursuit.Read().LockingOn();
    auto Guard = bAfterPlayer ? Relay::RunGuard{} : RelayRunGuard(Grid(Target));
    const auto Build = [&](bool bThroughUnlicensed)
    {
        return WalkRelayCells(Start, 64, [&](FIntPoint A, FIntPoint B)
        {
            const auto Edge = RelayPassage(A, B);
            if (!std::isfinite(Edge.cost) || Guard.Shuts(Grid(A), Grid(B))) return false;
            if (Edge.kind == EdgeKind::Window) return bSashPry && Edge.cost == 0.f;
            if (Edge.kind != EdgeKind::Door || Edge.cost < Relay::ShutOpening) return true;
            if (!bUseLicenses) return false;
            const auto Key = EdgeKey(A, B);
            return bThroughUnlicensed || Run.OpenLicenses.Contains(Key) || Run.BreakLicenses.Contains(Key);
        });
    };
    Run.Route = TraceRelayRoute(Build(bUseLicenses), Target);
    if (Guard && Run.Route.IsEmpty() && Start != Target)
    {
        // No way round: the shortest one after all.
        const auto Kept = std::exchange(Guard, {});
        Run.Route = TraceRelayRoute(Build(bUseLicenses), Target);
        Guard = Kept;
    }
    if (bUseLicenses && !Run.Route.IsEmpty())
    {
        FIntPoint At = Start;
        for (const FIntPoint Next : Run.Route)
        {
            const auto Edge = RelayPassage(At, Next);
            const auto Key = EdgeKey(At, Next);
            if (Edge.kind == EdgeKind::Door && Edge.cost >= Relay::ShutOpening &&
                !Run.OpenLicenses.Contains(Key) && !Run.BreakLicenses.Contains(Key))
            {
                auto Licensed = TraceRelayRoute(Build(false), Target);
                if (!Licensed.IsEmpty() && Licensed.Num() <= 1.5f * Run.Route.Num()) Run.Route = MoveTemp(Licensed);
                break;
            }
            At = Next;
        }
    }
    Run.RouteIndex = 0;
    Run.RouteGoal = Goal;
    return Start == Target || !Run.Route.IsEmpty();
}

FCollisionQueryParams AFrontRoomsProceduralWorld::FRuntimeRelay::WalkQuery() const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayWalk), false, Actor.Get());
    if (Player.Actor.IsValid()) Query.AddIgnoredActor(Player.Actor.Get());
    // What it already stands in does not stop it walking out.
    Query.bFindInitialOverlaps = false;
    return Query;
}

bool AFrontRoomsProceduralWorld::FRuntimeRelay::Fits(const AFrontRoomsProceduralWorld& World, FVector Feet, bool bFurniture) const
{
    const FVector Centre = Feet + FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm;
    const auto Body = FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm, AFrontRoomsRelayActor::ProbeHalfCm);
    if (bFurniture)
        return !World.GetWorld()->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Body, WalkQuery());
    TArray<FOverlapResult> Found;
    World.GetWorld()->OverlapMultiByChannel(Found, Centre, FQuat::Identity, ECC_Pawn, Body, WalkQuery());
    return !Found.ContainsByPredicate([&](const FOverlapResult& Part)
    {
        return Part.bBlockingHit && !IsFurniture(World, Part.GetComponent());
    });
}

bool AFrontRoomsProceduralWorld::FRuntimeRelay::Meets(const AFrontRoomsProceduralWorld& World, FVector From, FVector To,
    bool bFurniture, FHitResult& Hit) const
{
    const FVector Height = FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm;
    const auto Body = FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm, AFrontRoomsRelayActor::ProbeHalfCm);
    auto Query = WalkQuery();
    while (World.GetWorld()->SweepSingleByChannel(Hit, From + Height, To + Height, FQuat::Identity, ECC_Pawn, Body, Query))
    {
        if (bFurniture || !IsFurniture(World, Hit.GetComponent())) return true;
        Query.AddIgnoredComponent(Hit.GetComponent());
    }
    return false;
}

bool AFrontRoomsProceduralWorld::FRuntimeRelay::Walk(AFrontRoomsProceduralWorld& World, FVector Target, float SpeedCm,
    float Seconds, bool bLast, TOptional<FIntPoint> Enter)
{
    const FTransform Transform = World.GetActorTransform();
    const FVector Feet = Actor->GetActorLocation();
    const auto ToWorld = [&](Relay::Point At)
    {
        FVector Where = Transform.TransformPosition(ToLocal(At));
        Where.Z = Feet.Z;
        return Where;
    };
    const Relay::SteeringProbe Probe{
        [&](Relay::Point At, bool bFurniture) { return Fits(World, ToWorld(At), bFurniture); },
        [&](Relay::Point From, Relay::Point To, bool bFurniture)
        {
            FHitResult Hit;
            return !Meets(World, ToWorld(From), ToWorld(To), bFurniture, Hit);
        },
        [&](GridCoord Cell) { return World.RelayCellLoaded(Point(Cell)) && !World.RelaySanctuary(Point(Cell)); }};
    Relay::Point At = ToRelay(Transform.InverseTransformPosition(Feet));
    bool bPlain = false;
#if !UE_BUILD_SHIPPING
    bPlain = CVarRelayPlainWalk.GetValueOnGameThread() != 0;
#endif
    bool bArrived = false;
    FVector Move;
    if (bPlain)
    {
        Target.Z = Feet.Z;
        const double Distance = FVector::Dist2D(Target, Feet);
        if (Distance <= 1.0) return true;
        Move = (Target - Feet) * (FMath::Min(Distance, double(SpeedCm * Seconds)) / Distance);
    }
    else
    {
        bArrived = Steering.Move(At, ToRelay(Transform.InverseTransformPosition(Target)), SpeedCm * Seconds / CmPerMetre,
            Seconds, bLast, Enter ? std::optional(Grid(*Enter)) : std::nullopt, Probe);
        Move = ToWorld(At) - Feet;
    }

    // It looks four times a second. A leaf that swings in between holds the body, and a wall always does.
    FHitResult Hit;
    if (Meets(World, Feet, Feet + Move, bPlain, Hit))
    {
        const FVector Slide = FVector::VectorPlaneProject(Move, Hit.Normal.GetSafeNormal2D());
        const FVector Adjusted = Move * FMath::Max(0.f, Hit.Time - .02f) + Slide * (1.f - Hit.Time);
        if (Adjusted.IsNearlyZero()) return false;
        Move = Meets(World, Feet, Feet + Adjusted, bPlain, Hit) ? Adjusted * FMath::Max(0.f, Hit.Time - .02f) : Adjusted;
    }
    if (Move.SizeSquared2D() <= .01) return bArrived;
    Actor->SetActorLocationAndRotation(Feet + Move, Move.Rotation(), false, nullptr, ETeleportType::None);
    return bPlain ? FVector::DistSquared2D(Feet + Move, Target) <= 1.0 : bArrived;
}

bool AFrontRoomsProceduralWorld::StepRelayToward(FVector Target, float SpeedCm, float Seconds)
{
    return RelayRun->Walk(*this, Target, SpeedCm, Seconds, true);
}

bool AFrontRoomsProceduralWorld::FollowRelayRoute(float SpeedCm, float Seconds)
{
    auto& Run = *RelayRun;
    AFrontRoomsRelayActor& Actor = *Run.Actor;
    const bool bWithdraw = Actor.GetState() == EFrontRoomsRelayRigState::Withdraw;
    const FTransform Transform = GetActorTransform();
    const FVector Feet = Actor.GetActorLocation();
    FIntPoint At = CellOf(Transform.InverseTransformPosition(Feet));
    while (Run.Route.IsValidIndex(Run.RouteIndex) && Run.Route[Run.RouteIndex] == At) ++Run.RouteIndex;
    if (!Run.Route.IsValidIndex(Run.RouteIndex)) return StepRelayToward(Run.RouteGoal, SpeedCm, Seconds);

    const FIntPoint Next = Run.Route[Run.RouteIndex];
    At = Point(Run.Steering.LegFrom(Grid(At), Grid(Next)));
    if (FMath::Abs(Next.X - At.X) + FMath::Abs(Next.Y - At.Y) != 1)
        return bWithdraw || !PlanRelayRoute(Run.RouteGoal, Actor.GetState() == EFrontRoomsRelayRigState::Hunt ||
            Actor.GetState() == EFrontRoomsRelayRigState::Chase);
    const Relay::AcousticPassage Edge = RelayPassage(At, Next);
    const FVector Crossing = RelayCrossingPoint(At, Next);
    const FVector Direction = Transform.TransformVectorNoScale(CellCenter(Next) - CellCenter(At)).GetSafeNormal2D();
    if (Edge.kind == EdgeKind::Door)
    {
        const auto Key = EdgeKey(At, Next);
        AFrontRoomsStreamedDoor* Door = FindLoadedDoor(Key);
        if (!Door) return bWithdraw || !PlanRelayRoute(Run.RouteGoal, true);
        if (!Door->IsPassable())
        {
            if (!Run.Walk(*this, Crossing - Direction * 45.0, SpeedCm, Seconds, false)) return false;
            Actor.SetActorRotation(Direction.Rotation());
            if (Door->IsBroken()) return false;
            if (Door->IsRelayAjar())
            {
                if (Door->GetDoorMotion() == EFrontRoomsDoorMotion::RelayAjar ||
                    Door->GetDoorMotion() == EFrontRoomsDoorMotion::RelayPush) return false;
                if (Run.PushedDoor.Get() != Door) SettleRelayDoor();
                if (Door->PushAjarForRelay(Feet))
                {
                    Run.PushedDoor = Door;
                    Run.PushedDoorCrossing = Crossing;
                    Run.PushedAt = 0.f;
                }
                return false;
            }
            if (Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest &&
                Door->GetDoorMotion() != EFrontRoomsDoorMotion::Shut) return false;
            if (Run.BreakLicenses.Contains(Key) && Door->RelayMayBreak() &&
                (Actor.GetState() == EFrontRoomsRelayRigState::Hunt || Actor.GetState() == EFrontRoomsRelayRigState::Chase))
            {
                BeginRelayDoorBreak(*Door, Crossing);
                return false;
            }
            const bool bWithdrawOpen = bWithdraw && !Run.Withdraw.bSpent && Run.Withdraw.Open == Key;
            if ((bWithdrawOpen || (!bWithdraw && Run.OpenLicenses.Contains(Key))) && Door->OpenAjarForRelay(Feet))
            {
                if (bWithdrawOpen)
                {
                    Run.Withdraw.bSpent = true;
                    Run.Withdraw.Open.Reset();
                }
                else Run.OpenLicenses.Remove(Key);
                Run.NoProgress = 0.f;
                if (RelayLayer->ReadSight().bPlayerSeesRelay) LearnRule(run_records::Rule::CloseDoors);
                return false;
            }
            if (!Run.ListeningDoor || *Run.ListeningDoor != Key)
            {
                Run.ListeningDoor = Key;
                Run.DoorListenTime = 0.f;
            }
            Run.DoorListenTime += Seconds;
            return Run.DoorListenTime >= 2.f && Actor.GetState() != EFrontRoomsRelayRigState::Chase;
        }
    }
    Run.ListeningDoor.Reset();
    if (!std::isfinite(Edge.cost)) return false;
    if (Edge.kind == EdgeKind::Window)
    {
        if ((!bSashPry && !Run.Sweep && !bWithdraw) || Edge.cost != 0.f) return false;
        const FVector Relative = Feet - Crossing;
        const double Along = FVector::DotProduct(Relative, Direction);
        const FVector Crosswise = FVector(Relative.X, Relative.Y, 0.0) - Direction * Along;
        if (Along >= -95.0 && Along <= 0.0 && Crosswise.SizeSquared() <= FMath::Square(45.0))
        {
            Run.WindowFrom = Feet;
            Run.WindowTo = Crossing + Direction * 75.0;
            Run.WindowTo.Z = Feet.Z;
            Run.WindowTime = 0.f;
            Run.Steering.Reset();
            Actor.SetActorRotation(Direction.Rotation());
            UFrontRoomsRelayAudioSubsystem::WindowStep(GetWorld(), Crossing);
        }
        else Run.Walk(*this, Crossing - Direction * 90.0, SpeedCm, Seconds, false);
        return false;
    }
    Run.Walk(*this, Crossing + Direction * 35.0, SpeedCm, Seconds, false, Next);
    return false;
}

void AFrontRoomsProceduralWorld::BeginRelaySearch(FIntPoint Around, bool bCautious)
{
    auto& Run = *RelayRun;
    SetRelayRigState(EFrontRoomsRelayRigState::Search);
    Run.SearchIndex = 0;
    Run.SearchSpots.Reset();
    Run.LookLeft = bCautious ? 1.5f : 1.2f;
    if (bCautious) return;
    const auto Visits = WalkRelayCells(Around, 2, [this](FIntPoint A, FIntPoint B)
    {
        const auto Edge = RelayPassage(A, B);
        return Edge.cost == 0.f && Edge.kind != EdgeKind::Window;
    });
    TArray<FIntPoint> Candidates;
    if (const ChunkSnapshot* Chunk = LoadedChunkSnapshot(Around))
    {
        const GridCoord Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        for (auto Index = Chunk->rooms.size(); Index > 0; --Index)
        {
            const auto Room = Chunk->rooms[Index - 1];
            if (!Room.Contains(Around.X - Origin.x, Around.Y - Origin.y)) continue;
            for (int32 Y = 0; Y < Room.h; ++Y)
                for (int32 X = 0; X < Room.w; ++X)
                {
                    const FIntPoint Cell(Origin.x + Room.x + X, Origin.y + Room.y + Y);
                    if (Cell != Around && !RelaySanctuary(Cell)) Candidates.Add(Cell);
                }
            break;
        }
    }
    if (Candidates.IsEmpty())
        for (const auto& Visit : Visits)
            if (Visit.Steps > 0) Candidates.Add(Visit.Cell);
    const int32 Count = FMath::Min(Candidates.Num(), Run.ReadTier() >= 4 ? 4 : 3);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const auto Pick = static_cast<int32>(Relay::placement_detail::PickIndex(Run.Rng, Candidates.Num()));
        Run.SearchSpots.Add(Candidates[Pick]);
        Candidates.RemoveAt(Pick);
    }
}

void AFrontRoomsProceduralWorld::BeginRelayPatrol()
{
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const FIntPoint At = CellOf(Transform.InverseTransformPosition(Run.Actor->GetActorLocation()));
    const FIntPoint Player = CellOf(Transform.InverseTransformPosition(Run.Player.Feet));
    Relay::PathField Warning(Relay::PlayerFieldCap);
    Warning.Build(Grid(Player), {}, [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)); },
        [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); });
    const auto Visits = WalkRelayCells(At, 12, [this](FIntPoint A, FIntPoint B)
    {
        const auto Edge = RelayPassage(A, B);
        return Edge.cost == 0.f && Edge.kind != EdgeKind::Window;
    });

    TArray<FIntPoint> SameZone, Further;
    const auto Zone = [this](FIntPoint Cell)
    {
        const auto* Chunk = LoadedChunkSnapshot(Cell);
        const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        return Chunk->zone[LocalIndex(Cell.X - Origin.x, Cell.Y - Origin.y)];
    };
    const auto StartZone = Zone(At);
    for (const FRelayCellVisit& Visit : Visits)
    {
        if (Visit.Steps < 4) continue;
        const FVector Goal = Transform.TransformPosition(CellCenter(Visit.Cell));
        const float Distance = 3.f * FVector::Dist(Goal, Run.Player.Feet) / CmPerMetre;
        if (FMath::Min(Warning.At(Grid(Visit.Cell)).metres, Distance) < 21.f) continue;
        (Zone(Visit.Cell) == StartZone ? SameZone : Further).Add(Visit.Cell);
    }
    const auto& Choices = SameZone.IsEmpty() ? Further : SameZone;
    if (Choices.IsEmpty())
    {
        BeginRelayWithdraw();
        return;
    }
    const auto Target = Choices[Relay::placement_detail::PickIndex(Run.Rng, Choices.Num())];
    SetRelayRigState(EFrontRoomsRelayRigState::Wander);
    PlanRelayRoute(Transform.TransformPosition(CellCenter(Target)), false);
}

bool AFrontRoomsProceduralWorld::SelectRelayWithdrawRoute(Relay::WithdrawSelection Selection)
{
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const FVector Feet = Run.Actor->GetActorLocation();
    const auto LocalFeet = ToRelay(Transform.InverseTransformPosition(Feet));
    const FIntPoint At = CellOf(ToLocal(LocalFeet));
    const auto PlayerFeet = ToRelay(Transform.InverseTransformPosition(Run.Player.Feet));
    auto Map = RelayDeviceGraph();
    Relay::PathField Field(Relay::PlayerFieldCap);
    Relay::placement_detail::BuildField(Field, Map, Grid(CellOf(ToLocal(PlayerFeet))));

    const auto* Layout = Opening->Floor == 1 ? &Opening->Plan.layout :
        Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;
    const auto Excluded = [this, Layout](GridCoord Cell)
    {
        return RelaySanctuary(Point(Cell)) || RunRoomExcludesRelayEntry(Cell) ||
            (Layout && InAreaOrRing(Layout->station, Point(Cell)));
    };
    for (const auto& Pair : Chunks)
        for (FVector Entry : Pair.Value.RelayEntries)
            Map.entries.push_back({Grid(CellOf(Entry)), ToRelay(Entry)});
    // Navigation treats a moving leaf as shut until it can pass a body or was opened Ajar.
    // The separate acoustic field above keeps its angle-dependent opening costs.
    Map.passage = [this](GridCoord A, GridCoord B)
    {
        auto Edge = RelayPassage(Point(A), Point(B));
        if (Edge.kind == EdgeKind::Door)
        {
            const auto* Door = FindLoadedDoor(EdgeKey(Point(A), Point(B)));
            if (!Door) return Relay::AcousticPassage{};
            Edge.cost = Door->IsPassable() ? 0.f : Door->IsRelayAjar() ? Relay::AjarOpening : Relay::ShutOpening;
        }
        return Edge;
    };
    const Relay::WithdrawQueries Queries{Map,
        [this](GridCoord A, GridCoord B)
        {
            const auto* Door = FindLoadedDoor(EdgeKey(Point(A), Point(B)));
            return Door && Door->RelayMayOpen() && !Door->IsBroken();
        },
        Excluded,
        [this](GridCoord Cell)
        {
            return Opening->Reservation.IsReserved(Cell);
        },
        [this, &Run, &Transform](Relay::Point Local)
        {
            const FVector World = Transform.TransformPosition(ToLocal(Local));
            return !CanSeeRelayPoint(Run.Player, World + FVector::UpVector * 160.f) &&
                !CanSeeRelayPoint(Run.Player, World + FVector::UpVector * 195.f);
        }};
    std::optional<Relay::Entry> Arrived;
    if (Run.ArrivalFeet)
    {
        const FVector Entry = Transform.InverseTransformPosition(Run.ArrivalFeet.GetValue());
        Arrived = Relay::Entry{Grid(CellOf(Entry)), ToRelay(Entry)};
    }
    const auto Plan = Relay::PlanWithdraw(Queries, Field, Grid(At), LocalFeet, PlayerFeet,
        Arrived, Run.Withdraw.bSpent, Selection);
    if (!Plan) return false;

    Run.Route.Reset();
    for (const auto Cell : Plan->cells) Run.Route.Add(Point(Cell));
    Run.RouteIndex = 0;
    Run.RouteGoal = Transform.TransformPosition(ToLocal(Plan->feet));
    Run.NoProgress = Run.DoorListenTime = 0.f;
    Run.Progress = Feet;
    Run.ListeningDoor.Reset();
    Run.Withdraw.Reason = Plan->reason;
    Run.Withdraw.Open.Reset();
    if (Plan->open) Run.Withdraw.Open = EdgeKey(Point(Plan->open->from), Point(Plan->open->to));
    return true;
}

void AFrontRoomsProceduralWorld::BeginRelayWithdraw()
{
    auto& Run = *RelayRun;
    auto& Withdraw = Run.Withdraw;
    Run.Sweep.reset();
    Run.ListenPoint.Reset();
    Run.Perception.ClearLink();
    if (Withdraw.StartedAt < 0.f) Withdraw.StartedAt = Run.HunterClock;
    Withdraw.Seen = Withdraw.Watched = 0.f;
    Withdraw.bTerminal = Withdraw.bRepicked = false;
    Withdraw.Retry = Relay::WithdrawRetry;
    Withdraw.Reason = Relay::AwayReason::ExitReached;
    Withdraw.Open.Reset();
    SetRelayRigState(EFrontRoomsRelayRigState::Withdraw);
    Withdraw.bPicked = SelectRelayWithdrawRoute(Relay::WithdrawSelection::Exit);
}

void AFrontRoomsProceduralWorld::TickRelayWithdraw(float Seconds, float SpeedCm)
{
    auto& Run = *RelayRun;
    auto& Withdraw = Run.Withdraw;
    const float Age = Run.HunterClock - Withdraw.StartedAt;
    const bool bSeen = RelayLayer->ReadSight().bPlayerSeesRelay;
    const FVector Feet = Run.Actor->GetActorLocation();
    if (bSeen)
    {
        Withdraw.Seen += Seconds;
        Withdraw.Watched += Seconds;
    }
    else
    {
        Withdraw.Seen = 0.f;
        Withdraw.bRepicked = false;
    }

    const auto Occluded = [&]()
    {
        auto BaseEye = Run.Player;
        BaseEye.PeekEye.Reset();
        return !CanSeeRelayPoint(BaseEye, Feet + FVector::UpVector * 160.f) &&
            !CanSeeRelayPoint(BaseEye, Feet + FVector::UpVector * 195.f);
    };
    const bool bHardEnd = RelayLayer->ReadEncounterTiming().HardEnded();
    if ((Withdraw.bTerminal || bHardEnd || Withdraw.Watched >= Relay::WithdrawWatched) && Occluded())
    {
        if (Withdraw.bTerminal || bHardEnd)
        {
            RelayLayer->NotifyAway(Relay::AwayReason::Timeout);
            return;
        }
        const auto At = Grid(CellOf(GetActorTransform().InverseTransformPosition(Feet)));
        const auto Distance = Run.PlayerField.At(At);
        const float Straight = static_cast<float>(FVector::Dist2D(Feet, Run.Player.Feet) / CmPerMetre);
        const float Warning = FMath::Min(Distance.metres, static_cast<float>(3.f * FVector::Dist(Feet, Run.Player.Feet) / CmPerMetre));
        const bool bDoorOrCorner = !std::isfinite(Distance.metres) ||
            (std::isfinite(Distance.openingCost) && Distance.openingCost > 0.f) ||
            Distance.metres > 1.25f * Straight + Relay::OrthogonalMetres;
        if (Warning >= Relay::WithdrawWatchedMin || bDoorOrCorner)
        {
            RelayLayer->NotifyAway(Relay::AwayReason::Watched);
            return;
        }
    }
    if (Age >= Relay::WithdrawBackstop && !bSeen)
    {
        RelayLayer->NotifyAway(Relay::AwayReason::Timeout);
        return;
    }

    const auto Terminal = [&]()
    {
        Withdraw.bTerminal = Withdraw.bPicked = true;
        Withdraw.Open.Reset();
        Withdraw.Reason = Relay::AwayReason::Timeout;
        if (!SelectRelayWithdrawRoute(Relay::WithdrawSelection::Terminal))
        {
            Run.Route.Reset();
            Run.RouteIndex = 0;
            Run.RouteGoal = Feet;
        }
    };
    if (Age >= Relay::WithdrawTimeout && !Withdraw.bTerminal) Terminal();
    if (Withdraw.Seen >= Relay::WithdrawSeen && !Withdraw.bRepicked && !Withdraw.bTerminal)
    {
        Withdraw.bRepicked = true;
        if (SelectRelayWithdrawRoute(Relay::WithdrawSelection::Seen)) Withdraw.bPicked = true;
    }
    if (!Withdraw.bPicked)
    {
        Withdraw.Retry -= Seconds;
        if (Withdraw.Retry <= 0.f)
        {
            Withdraw.Retry = Relay::WithdrawRetry;
            Withdraw.bPicked = SelectRelayWithdrawRoute(Relay::WithdrawSelection::Exit);
        }
        if (!Withdraw.bPicked && Age >= Relay::WithdrawPick) Terminal();
        if (!Withdraw.bPicked) return;
    }

    const bool bReached = FollowRelayRoute(SpeedCm, Seconds);
    if ((!bReached && Run.NoProgress <= StallSeconds) || Withdraw.bTerminal) return;
    const FTransform Transform = GetActorTransform();
    const FVector Now = Run.Actor->GetActorLocation();
    const bool bAtGoal = CellOf(Transform.InverseTransformPosition(Now)) ==
        CellOf(Transform.InverseTransformPosition(Run.RouteGoal)) || FVector::Dist2D(Now, Run.RouteGoal) < 150.;
    if (!bAtGoal)
    {
        if (!SelectRelayWithdrawRoute(Relay::WithdrawSelection::Exit)) Terminal();
        return;
    }
    if (!bSeen) RelayLayer->NotifyAway(Withdraw.Reason);
}

void AFrontRoomsProceduralWorld::AdvanceReleasedRelay(float DeltaSeconds)
{
    auto& Run = *RelayRun;
    AFrontRoomsRelayActor* Actor = Run.Actor.Get();
    if (!Actor) return;
    const FVector Before = Actor->GetActorLocation();
    const FIntPoint At = CellOf(GetActorTransform().InverseTransformPosition(Before));
    if (!RelayCellLoaded(At))
    {
        RelayLayer->NotifyAway(Relay::AwayReason::UnbuiltCell);
        return;
    }
    using State = EFrontRoomsRelayRigState;
    Run.HunterClock += DeltaSeconds;
    Run.SafeDoor.Advance(DeltaSeconds);
    if (auto* BracedDoor = Run.PendingBracedDoor.Get())
    {
        Run.PendingBracedDoor.Reset();
        if (BracedDoor->IsBracedAgainstRelay() && BracedDoor->RelayMayBreak() &&
            Actor->GetState() != State::BreakDoor && !IsRelayStairSanctuary(Run.Player.Feet))
        {
            const auto Key = BracedDoor->GetEdgeKey();
            const FVector Crossing = RelayCrossingPoint(Key.Cell, Key.Cell + (Key.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0)));
            const FVector Facing = (Crossing - Before).GetSafeNormal2D();
            if (!Facing.IsNearlyZero()) Actor->SetActorRotation(Facing.Rotation());
            Run.BreakLicenses.Add(Key);
            BeginRelayDoorBreak(*BracedDoor, Crossing, true);
        }
    }
    BeginRelayPursuit(DeltaSeconds, At);
    const auto& Pursuit = Run.Pursuit.Read();
    const auto GiveUp = [&](bool bAllowPatrol)
    {
        SetRelayRigState(State::Listen);
        Run.Sweep.reset();
        Run.OpenLicenses.Reset();
        Run.BreakLicenses.Reset();
        Run.SearchSpots.Reset();
        Run.ListenPoint.Reset();
        Run.Perception.ClearLink();
        Run.bGiveUp = true;
        Run.bSightSearch = false;
        constexpr float PatrolTimes[] = {0.f, 0.f, 15.f, 25.f, 35.f};
        Run.PatrolLeft = bAllowPatrol && !Pursuit.fading ? PatrolTimes[Run.ReadTier() - 1] : 0.f;
        RelayLayer->NotifyGaveUp();
    };
    bool bSearchSnap = false;
    bool bSafeDoorStopped = false;
    Run.bDoorBlow = Run.bFinalDoorBlow = false;
    if (Run.PushedDoor.IsValid())
    {
        Run.PushedAt += DeltaSeconds;
        if (Run.PushedAt >= .4f && (Run.PushedAt >= 8.f || FVector::DistSquared2D(Before, Run.PushedDoorCrossing) > FMath::Square(150.0)))
            SettleRelayDoor();
    }
    if (Run.WindowTime >= 0.0f)
    {
        Run.WindowTime += DeltaSeconds;
        const float Alpha = FMath::Min(1.f, Run.WindowTime / .6f);
        Actor->SetActorLocation(FMath::SmoothStep(0.f, 1.f, Alpha) * (Run.WindowTo - Run.WindowFrom) + Run.WindowFrom);
        if (Alpha >= 1.f) Run.WindowTime = -1.f;
    }
    else if (!Pursuit.BodyHeld())
    {
        Run.StateTime += DeltaSeconds;
        const double Progress = FVector::DistSquared2D(Before, Run.Progress);
        const bool bSafeDoorApproach = Run.SafeDoor.Phase() == Relay::SafeDoorPhase::Approach;
        if (bSafeDoorApproach ? Progress > FMath::Square(Relay::SafeDoorBeat::StallDistanceMetres * CmPerMetre) :
            Progress >= FMath::Square(25.0))
        {
            Run.NoProgress = 0.f;
            Run.Progress = Before;
        }
        else Run.NoProgress += DeltaSeconds;

        const State Current = Actor->GetState();
        const bool bLookPastWithdraw = Run.Withdraw.StartedAt >= 0.f && !Pursuit.LockingOn() &&
            Run.HunterClock - Run.Withdraw.StartedAt >= Relay::WithdrawTimeout &&
            (Current == State::Hunt || Current == State::Search || Current == State::Listen);
        if (!Run.SafeDoor.Active() && (bLookPastWithdraw || (Pursuit.fading && Current != State::Withdraw &&
            Current != State::Chase && Current != State::BreakDoor)))
            BeginRelayWithdraw();

        switch (Actor->GetState())
        {
            case State::Listen:
                if (Run.bGiveUp && Run.StateTime >= GiveUpSeconds)
                {
                    if (Run.PatrolLeft > 0.f) BeginRelayPatrol();
                    else BeginRelayWithdraw();
                }
                else if (!Run.bGiveUp && Run.StateTime >= StepInListenSeconds)
                {
                    if (Run.Sweep)
                    {
                        if (!NextRelaySweepLeg(true)) GiveUp(false);
                    }
                    else
                    {
                        SetRelayRigState(State::Hunt);
                        if (!PlanRelayRoute(Run.ArrivalGoal, true)) BeginRelaySearch(At, true);
                    }
                }
                break;
            case State::Hunt:
                if (bSafeDoorApproach || Run.SafeDoor.Phase() == Relay::SafeDoorPhase::Stop)
                {
                    const bool bArrived = bSafeDoorApproach && Run.bSafeDoorRoute &&
                        FollowRelayRoute(HuntSpeedCm, DeltaSeconds);
                    const bool bStalled = bSafeDoorApproach && Actor->GetState() == State::Hunt && Run.NoProgress > StallSeconds;
                    const auto DoorEvent = Run.SafeDoor.TickHunt(bArrived, bStalled);
                    if (DoorEvent == Relay::SafeDoorEvent::Stopped)
                    {
                        Run.SafeDoorStoppedAt = Actor->GetActorLocation();
                        bSafeDoorStopped = true;
                    }
                    else if (DoorEvent == Relay::SafeDoorEvent::Left) GiveUp(false);
                }
                else if (FollowRelayRoute(HuntSpeedCm, DeltaSeconds) ||
                    (Actor->GetState() == State::Hunt && Run.NoProgress >= StallSeconds && !Run.ListeningDoor))
                    BeginRelaySearch(At, Run.bCautiousSearch);
                break;
            case State::Chase:
                if ((Pursuit.events.replan || Run.RouteGoal == FVector::ZeroVector) && !PlanRelayRoute(Run.LastKnown, true))
                    Run.RouteGoal = Before;
                FollowRelayRoute(Pursuit.chaseSpeedMetres * 100.f, DeltaSeconds);
                break;
            case State::BreakDoor:
                AdvanceRelayDoorBreak();
                break;
            case State::Search:
            {
                constexpr float MaxSeconds[] = {15.f, 15.f, 16.f, 17.f, 18.f};
                if (Run.LookLeft > 0.f)
                {
                    Run.LookLeft -= DeltaSeconds;
                    break;
                }
                if (Run.SearchIndex >= Run.SearchSpots.Num() || Run.StateTime > MaxSeconds[Run.ReadTier() - 1])
                {
                    GiveUp(true);
                    break;
                }
                const FVector Point = GetActorTransform().TransformPosition(CellCenter(Run.SearchSpots[Run.SearchIndex]));
                const bool bNewSpot = !Run.RouteGoal.Equals(Point, 1.0);
                if ((bNewSpot && !PlanRelayRoute(Point, false)) ||
                    FollowRelayRoute(HuntSpeedCm * .7f, DeltaSeconds) || Run.NoProgress >= StallSeconds)
                {
                    ++Run.SearchIndex;
                    Run.LookLeft = 1.2f;
                    Run.NoProgress = 0.f;
                    bSearchSnap = true;
                }
                break;
            }
            case State::Wander:
                if (Run.Sweep)
                {
                    Run.SweepLeft -= DeltaSeconds;
                    if (Run.SweepLeft <= 0.f || Pursuit.fading) GiveUp(false);
                    else if (FollowRelayRoute(HuntSpeedCm * .8f, DeltaSeconds) || Run.NoProgress >= StallSeconds)
                    {
                        if (!NextRelaySweepLeg(false)) GiveUp(false);
                    }
                }
                else
                {
                    Run.PatrolLeft -= DeltaSeconds;
                    if (Run.PatrolLeft <= 0.f) BeginRelayWithdraw();
                    else if (FollowRelayRoute(HuntSpeedCm * .8f, DeltaSeconds) || Run.NoProgress >= StallSeconds) BeginRelayPatrol();
                }
                break;
            case State::Withdraw:
                TickRelayWithdraw(DeltaSeconds, HuntSpeedCm);
                break;
            default:
                break;
        }
    }

    // Unity only marks its hunter as away. Here the body is gone at once, so the frame ends with it.
    if (!Run.Actor.IsValid()) return;
    if (Run.Perception.IsQueued() && Actor->GetState() != State::BreakDoor)
    {
        Run.Perception.Flush(ReadRelaySenseFrame(), MakeRelaySenseMap());
        ApplyRelaySense(At);
    }
    if (FinishRelayPursuit()) return;
    const FVector Feet = Actor->GetActorLocation();
    Run.SafeDoor.MovedFromStop(FVector::Dist2D(Feet, Run.SafeDoorStoppedAt) / CmPerMetre);
    if (Run.SafeDoor.Phase() == Relay::SafeDoorPhase::Stop) Actor->SetActorRotation(Run.SafeDoorFacing.Rotation());

    FFrontRoomsRelayBodyInput Pose;
    Pose.DeltaSeconds = DeltaSeconds;
    Pose.CeilingCm = RelayCeiling(At);
    Pose.State = Actor->GetState();
    Pose.bMoving = Run.bMoving = FVector::DistSquared2D(Before, Actor->GetActorLocation()) > .01;
    Pose.bRunning = Pose.State == State::Chase;
    if (Pose.State == State::BreakDoor)
    {
        Pose.DoorWeight = 1.f;
        Pose.DoorTravelCm = FMath::Sin(2.f * UE_PI * Run.StateTime / .5f) * 30.f;
    }
    if (Pursuit.LockingOn()) Pose.Hold = EFrontRoomsRelayBodyHold::LockOn;
    else if (Pursuit.almostStopped) Pose.Hold = EFrontRoomsRelayBodyHold::Almost;
    Pose.ViewerWorld = Run.Player.Eye;
    Pose.bReducedFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    if (Pursuit.LockingOn() || Pursuit.spotting >= .5f) Pose.LookWorld = Run.Player.Eye;
    else if (Run.SafeDoor.Phase() == Relay::SafeDoorPhase::Stop)
        Pose.LookWorld = Feet + Run.SafeDoorFacing * 100.f + FVector::UpVector * 160.f;
    else if (Run.ListenPoint) Pose.LookWorld = *Run.ListenPoint;
    Pose.Stage = Run.StageBody(*this, Pursuit.BodyHeld());
    FFrontRoomsRelayLensInput Lens;
    Lens.DeltaSeconds = DeltaSeconds;
    Lens.Motion = Pose.State == State::BreakDoor ? Relay::LensMotion::BreakDoor :
        Pose.State == State::Search ? Relay::LensMotion::Search :
        Pose.bRunning ? Relay::LensMotion::Run : Pose.bMoving ? Relay::LensMotion::Walk : Relay::LensMotion::IdleListen;
    Lens.bReducedFlashing = Pose.bReducedFlashing;
    Lens.bInTheDark = IsDarkFromRelay(At);
    Lens.bSearchSnap = bSearchSnap;
    Lens.bDoorBlow = Run.bDoorBlow;
    Lens.bFinalDoorBlow = Run.bFinalDoorBlow;
    const auto SeekerDistance = Run.PlayerField.At(Grid(At));
    FFrontRoomsRelayAudioFrame Audio;
    Audio.Feet = Feet;
    Audio.PlayerEye = Run.Player.Eye;
    Audio.SpeedCm = DeltaSeconds > 0.f ? float(FVector::Dist2D(Before, Audio.Feet)) / DeltaSeconds : 0.f;
    if (std::isfinite(SeekerDistance.metres)) Audio.PathDistance = SeekerDistance.metres;
    Audio.PathOpeningCost = SeekerDistance.openingCost;
    Audio.WarnStage = Pursuit.warning.Stage();
    Audio.Zone = RelayAudioZone(Run.Player.Feet);
    Audio.bReleased = true;
    Audio.bSeen = RelayLayer->ReadSight().bPlayerSeesRelay;
    if (Audio.bSeen)
    {
        namespace Vision = frontrooms::migration::door_vision;
        const double Now = GetWorld()->GetTimeSeconds();
        if (Now >= Run.SightLiteRayAt)
        {
            Run.SightLiteRayAt = Now + Vision::HearingRefreshSeconds;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayLiteHearing), false, Actor);
            if (Run.Player.Actor.IsValid()) Query.AddIgnoredActor(Run.Player.Actor.Get());
            TArray<FHitResult> Hits;
            GetWorld()->LineTraceMultiByObjectType(Hits, Audio.PlayerEye, Audio.Feet + FVector::UpVector * 140.,
                FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Query);
            Run.SightLiteCost = 0.f;
            for (const FHitResult& Hit : Hits)
                if (const auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()))
                    Run.SightLiteCost += Vision::OpeningCost(Door->IsVisionLiteLeaf(Hit.GetComponent()), Door->IsLogicallyOpen());
        }
        Audio.SightOpeningCost = Run.SightLiteCost;
    }
    Audio.bSafeDoorBeat = Run.SafeDoor.Active();
    Audio.bSafe = Run.Player.bInSanctuary;
    Audio.bPeek = Run.Player.PeekEye.IsSet();
    if (Audio.bSafe && Audio.bSafeDoorBeat && Opening->Reservation.exit)
    {
        const auto& Exit = *Opening->Reservation.exit;
        const auto DoorKey = EdgeKey(Point(Exit.front), Point(Exit.exit));
        const auto* Door = FindLoadedDoor(DoorKey);
        const auto* Rest = DoorRest.Find(DoorKey);
        const float Angle = Door ? Door->GetDoorOpenAngle() : Rest ? Rest->Angle : 0.f;
        const bool bBroken = Door ? Door->IsBroken() : Rest && Rest->bBroken;
        const bool bAjar = Door ? Door->IsRelayAjar() : Rest && Rest->bRelayAjar;
        Audio.SanctuaryOpeningCost = bBroken || Angle >= AFrontRoomsStreamedDoor::PassableDegrees ? 0.f :
            bAjar || Angle > 0.f ? Relay::AjarOpening : Relay::ShutOpening;
        if (!Audio.bSeen && Run.HunterClock >= Run.SafeDoorRayAt)
        {
            Run.SafeDoorRayAt = Run.HunterClock + .1f;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelaySafeDoorHearing), false, Actor);
            if (Run.Player.Actor.IsValid()) Query.AddIgnoredActor(Run.Player.Actor.Get());
            TArray<FHitResult> Hits;
            GetWorld()->LineTraceMultiByObjectType(Hits, Run.Player.Eye, Feet + FVector::UpVector * 140.f,
                FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Query);
            int32 Walls = 0;
            for (const FHitResult& Hit : Hits)
            {
                const auto* HitDoor = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor());
                if (HitDoor ? !HitDoor->IsBroken() && !HitDoor->IsPassable() :
                    Hit.GetActor() == this || Cast<AFrontRoomsStreamedWindow>(Hit.GetActor()) != nullptr)
                    ++Walls;
            }
            Run.SafeDoorWallMuffle = Walls == 0 ? 0.f : Walls == 1 ? .55f : .85f;
        }
        Audio.SanctuaryWallMuffle = Run.SafeDoorWallMuffle;
    }
    const auto RelayCell = CellOf(GetActorTransform().InverseTransformPosition(Feet));
    if (const auto* Local = LoadedChunkSnapshot(RelayCell))
    {
        const auto Cell = Grid(RelayCell);
        const auto Origin = MapGenerator::Cell(Local->coord, 0, 0);
        const auto ZoneCell = Local->zone[LocalIndex(Cell.x - Origin.x, Cell.y - Origin.y)];
        const auto* ZoneChunk = LoadedChunkSnapshot(Point(MapGenerator::Cell(ZoneCell, 0, 0)));
        const auto& Zone = ZoneChunk ? ZoneChunk->ownZone : Local->ownZone;
        Audio.Dampness = Opening->Reservation.IsStart(Cell) ? .4f :
            Zone.theme == ZoneTheme::Office ? .15f : Zone.height == ZoneHeight::Low ? .55f :
            Zone.height == ZoneHeight::Tall ? .3f : .4f;
    }
    if (const auto* Walker = Cast<AFrontRoomsSliceCharacter>(Run.Player.Actor.Get()))
    {
        Audio.Stamina = Walker->GetPlayerStamina01();
        Audio.bWinded = Walker->IsPlayerWinded();
    }
    Audio.bLockedOn = Pursuit.lockedOn;
    Audio.bChaseGait = Pose.bRunning;
    Audio.bChasing = Pose.bRunning || (Pose.State == State::BreakDoor && Run.BreakResume == State::Chase);
    UFrontRoomsRelayAudioSubsystem::UpdateRelay(GetWorld(), Audio, DeltaSeconds);
    if (Pursuit.events.almost) UFrontRoomsRelayAudioSubsystem::AlmostSeen(GetWorld(), Before);
    if (bSafeDoorStopped) UFrontRoomsRelayAudioSubsystem::StoppedAtSafeDoor(GetWorld(), Feet);
    Actor->ApplyPose(Pose, Lens);
    FFrontRoomsRelayRigFrame Frame = Actor->RigFrame();
    Frame.WarnStage = Pursuit.warning.Stage();
    Frame.Spotting = Pursuit.spotting;
    Frame.bLockedOn = Pursuit.lockedOn;
    Frame.bLockingOn = Pursuit.LockingOn();
    Frame.bFading = Pursuit.fading;
    Frame.bCautiousLookUsed = Pursuit.cautiousUsed || Run.bCautiousSpent;
    const bool bAudibleSteps = Relay::InspectThreat::StepsAudible(
        RelayLayer->ReadSight().bPlayerSeesRelay, Run.SafeDoor.Active(), SeekerDistance.metres,
        FVector::Distance(Run.Player.Eye, Feet) / CmPerMetre, Frame.WarnStage);
    Run.InspectThreat.UpdateSpotting(Frame.bLockedOn, Frame.Spotting >= .5f, bAudibleSteps, Pose.bMoving);
    RelayLayer->UpdateRig(Frame);
}

void AFrontRoomsProceduralWorld::BeginRelayPursuit(float DeltaSeconds, FIntPoint At)
{
    auto& Run = *RelayRun;
    AFrontRoomsRelayActor& Actor = *Run.Actor;
    const FTransform Transform = GetActorTransform();
    const FVector Feet = Actor.GetActorLocation();
    const FIntPoint PlayerCell = CellOf(Transform.InverseTransformPosition(Run.Player.Feet));
    Run.FieldAge += DeltaSeconds;
    if (!Run.FieldRoot || *Run.FieldRoot != PlayerCell || Run.FieldAge >= .10f)
    {
        Run.FieldRoot = PlayerCell;
        Run.FieldAge = 0.f;
        Run.PlayerField.Build(Grid(PlayerCell), {}, [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)); },
            [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); });
    }
    const auto Distance = Run.PlayerField.At(Grid(At));
    float ChaseDistance = Distance.metres;
    if (ChaseDistance > Relay::Pursuit::ChaseExitMetres && std::isfinite(ChaseDistance) && Distance.openingCost > 0.f)
    {
        FIntPoint Cell = At;
        float Remaining = ChaseDistance;
        for (int32 Step = 0; Step < 32 && Remaining > 0.f; ++Step)
        {
            FIntPoint Next = Cell;
            float Closest = Remaining;
            for (const FIntPoint Offset : WalkSteps)
            {
                const FIntPoint Candidate = Cell + Offset;
                const float AtCandidate = Run.PlayerField.At(Grid(Candidate)).metres;
                if (AtCandidate >= Closest || !std::isfinite(RelayPassage(Cell, Candidate).cost)) continue;
                Next = Candidate;
                Closest = AtCandidate;
            }
            if (Next == Cell) break;
            const auto Passage = RelayPassage(Cell, Next);
            const auto Key = EdgeKey(Cell, Next);
            if (Passage.kind == EdgeKind::Door && Passage.cost >= Relay::ShutOpening &&
                (Run.OpenLicenses.Contains(Key) || Run.BreakLicenses.Contains(Key))) ChaseDistance -= Relay::ShutOpening;
            Cell = Next;
            Remaining = Closest;
        }
    }

    Relay::PursuitFrame Input;
    Input.seconds = DeltaSeconds;
    Input.tier = Run.ReadTier();
    Input.motion = PursuitMotion(Actor.GetState());
    Input.breakResume = PursuitMotion(Run.BreakResume);
    Input.released = Input.built = true;
    Input.playerFeet = ToRelay(Transform.InverseTransformPosition(Run.Player.Feet));
    Input.eyeMetres = FVector::Dist(Feet + FVector::UpVector * 160.0, Run.Player.Eye) / CmPerMetre;
    Input.straightMetres = FVector::Dist(Feet, Run.Player.Feet) / CmPerMetre;
    Input.flatMetres = FVector::Dist2D(Feet, Run.Player.Feet) / CmPerMetre;
    Input.pathMetres = Distance.metres;
    Input.chaseFieldMetres = ChaseDistance;
    Input.sanctuary = Run.Player.bInSanctuary;
    Input.exitArea = Opening->Reservation.IsExit(Grid(PlayerCell));
    Input.atSafeDoor = Run.SafeDoor.Active();
    Input.windowStepping = Run.WindowTime >= 0.f;
    const auto& Pace = RelayLayer->ReadPace();
    Input.gateWarningSeconds = Pace.ReadRules().GateWarningSeconds();
    Input.gateStage2Seconds = Pace.ReadRules().GateStage2Seconds();
    Input.learningWindow = Pace.Window().IsOpen();
    const auto& Director = RelayLayer->ReadDirector();
    const auto& EncounterTiming = RelayLayer->ReadEncounterTiming();
    Input.hardEnd = EncounterTiming.HardEnded();
    Input.loseCapSeconds = EncounterTiming.LoseCapSeconds();
    // The GiveUp phase starts from the hunter's own wait/patrol, without a forced FADE.
    Input.fading = Input.hardEnd || (Director.phase == Relay::Phase::Fade && Director.fadeReason != Relay::AwayReason::GiveUp);
    Input.cautiousAlreadyUsed = Run.bCautiousSpent;
    Input.sees = RelayLayer->ReadSight().bRelaySeesPlayer;
    if (!Input.sanctuary && Input.flatMetres <= Relay::Pursuit::TouchMetres)
    {
        const auto IsOpen = [&](FIntPoint A, FIntPoint B)
        {
            const auto Passage = RelayPassage(A, B);
            return Passage.cost == 0.f && (Passage.kind != EdgeKind::Window || bSashPry);
        };
        const FIntPoint Gap = PlayerCell - At;
        const FIntPoint CornerA(At.X, PlayerCell.Y), CornerB(PlayerCell.X, At.Y);
        const bool bDiagonal = FMath::Abs(Gap.X) == 1 && FMath::Abs(Gap.Y) == 1;
        const bool bConnected = At == PlayerCell || IsOpen(At, PlayerCell) || (bDiagonal &&
            ((IsOpen(At, CornerA) && IsOpen(CornerA, PlayerCell)) || (IsOpen(At, CornerB) && IsOpen(CornerB, PlayerCell))));
        const FVector Height = FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm;
        const auto Body = FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm, AFrontRoomsRelayActor::ProbeHalfCm);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayTouch), false, &Actor);
        if (Run.Player.Actor.IsValid()) Query.AddIgnoredActor(Run.Player.Actor.Get());
        Query.bFindInitialOverlaps = false;
        Input.clearTouch = bConnected && !GetWorld()->SweepTestByChannel(Feet + Height, Run.Player.Feet + Height,
            FQuat::Identity, ECC_Pawn, Body, Query);
    }
    if (Input.sees)
    {
        if (Run.bSawLastFrame && Run.LastSeenCell)
        {
            const auto Edge = RelayPassage(*Run.LastSeenCell, PlayerCell);
            if (Edge.kind == EdgeKind::Door)
            {
                Run.BreakLicenses.Add(EdgeKey(*Run.LastSeenCell, PlayerCell));
                Run.SeenCrossCell = PlayerCell;
                Run.SeenCrossAt = Run.HunterClock;
            }
        }
        Run.LastSeenCell = PlayerCell;
        Run.LastSeenWorld = Run.Player.Feet;
        Run.LastSeenAt = Run.HunterClock;
        if (Input.motion == Relay::PursuitMotion::Chase || Run.Pursuit.Read().LockingOn())
        {
            Run.LastKnown = Run.Player.Feet;
            Run.ListenPoint.Reset();
            Run.Perception.SightReplacesHearing();
        }
    }
    Run.bSawLastFrame = Input.sees;

    const auto& State = Run.Pursuit.BeginFrame(Input);
    if (State.events.stopDoorBreak) EndRelayDoorBreak();
    if (State.events.acquired)
    {
        Run.SafeDoor.Clear();
        Run.LastKnown = Run.Player.Feet;
        RelayLayer->NotifyTargetAcquired();
        FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::LockOn);
        UFrontRoomsRelayAudioSubsystem::Acquired(GetWorld(), Run.Player.Eye, State.lastLockOnReacquired);
    }
    if (State.events.chaseStarted)
    {
        Run.SafeDoor.Clear();
        SetRelayRigState(EFrontRoomsRelayRigState::Chase);
        PlanRelayRoute(Run.LastKnown, true);
    }
    else if (State.events.exitApproach && Opening->Reservation.exit)
    {
        const FIntPoint Front = Point(Opening->Reservation.exit->front);
        const FIntPoint Exit = Point(Opening->Reservation.exit->exit);
        Run.SafeDoorFacing = Transform.TransformVectorNoScale(CellCenter(Exit) - CellCenter(Front)).GetSafeNormal2D();
        const FVector Stand = RelayCrossingPoint(Front, Exit) -
            Run.SafeDoorFacing * (Relay::SafeDoorBeat::FaceMetres * CmPerMetre);
        Run.SafeDoor.Begin();
        Run.SafeDoor.Advance(DeltaSeconds);
        Run.SafeDoorRayAt = Run.SafeDoorWallMuffle = 0.f;
        SetRelayRigState(EFrontRoomsRelayRigState::Hunt);
        Run.bCautiousSearch = false;
        Run.bSafeDoorRoute = PlanRelayRoute(Stand, true);
    }
    else if (State.events.lookAtGlimpse)
    {
        Run.bSightSearch = true;
        SetRelayRigState(EFrontRoomsRelayRigState::Hunt);
        Run.bCautiousSearch = State.events.glimpseIsCautious;
        if (!Run.LastSeenWorld || !PlanRelayRoute(*Run.LastSeenWorld, true)) BeginRelaySearch(At, Run.bCautiousSearch);
        if (State.fading) RelayLayer->NotifyWayOutLook();
    }
}

bool AFrontRoomsProceduralWorld::FinishRelayPursuit()
{
    auto& Run = *RelayRun;
    AFrontRoomsRelayActor& Actor = *Run.Actor;
    const FVector Feet = Actor.GetActorLocation();
    const auto& Pursuit = Run.Pursuit.EndMovement(Actor.GetState() == EFrontRoomsRelayRigState::Chase,
        FVector::Dist2D(Feet, Run.Player.Feet) / CmPerMetre);
    if (Pursuit.events.lost != Relay::LostPursuit::None)
    {
        Run.bSightSearch = true;
        SetRelayRigState(EFrontRoomsRelayRigState::Hunt);
        Run.bCautiousSearch = false;
        FVector Goal = Run.LastKnown;
        const FTransform Transform = GetActorTransform();
        if (Run.Perception.Read().lastKnownWasHeard) Run.Perception.ConsumeHeardLastKnown();
        else if (const auto& Door = Run.Perception.HeardDoorSinceSight())
        {
            const FVector A = Transform.TransformPosition(CellCenter(Point(Door->a)));
            const FVector B = Transform.TransformPosition(CellCenter(Point(Door->b)));
            Goal = FVector::DistSquared2D(Feet, A) >= FVector::DistSquared2D(Feet, B) ? A : B;
            Run.Perception.ClearHeardDoor();
        }
        else if (Run.SeenCrossCell && Run.SeenCrossAt >= Run.LastSeenAt - 1.f)
            Goal = Transform.TransformPosition(CellCenter(*Run.SeenCrossCell));
        if (!PlanRelayRoute(Goal, true))
            BeginRelaySearch(CellOf(Transform.InverseTransformPosition(Feet)), false);
    }
    return Pursuit.events.caught && CommitRelayCatch();
}

bool AFrontRoomsProceduralWorld::CommitRelayCatch()
{
    auto& Run = *RelayRun;
    if (Run.bCaught) return false;
    Run.bCaught = true;
    Reception->FinishDoorKeyPickup();
    ExitInteraction->FinishStairKeyPickup();
    CampaignRunStats.FreezeAtCatch(Run.Floor);
    CatchRunRecords(Run.VisitCause == Relay::Cause::Attention);
    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Caught);
    UFrontRoomsRelayAudioSubsystem::Caught(GetWorld());
    if (auto* Walker = Cast<AFrontRoomsSliceCharacter>(Run.Player.Actor.Get()))
        Walker->GetPlayerAudio()->SetSuppressed(true);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: caught on floor %d after %.1f s since the entrance shut"), Run.Floor, Run.ArmTime);
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>())
    {
        // The set follows the place: the guard's own in the station's rooms on every floor, the desk monitor in the office, else the one on its cart.
        using ESet = caughtTv::Set;
        const auto* Layout = Opening->Floor == 1 ? &Opening->Plan.layout : Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;
        const bool bStation = Layout && Layout->InStation(Grid(CellOf(GetActorTransform().InverseTransformPosition(Run.Player.Feet))));
        UFrontRoomsCaughtTv::PlaceIs(GetWorld(), bStation ? ESet::Station :
            GetCaughtVenue(Run.Player.Feet) == EFrontRoomsCaughtVenue::Office ? ESet::Office : ESet::Cart);
        // The set's picture goes on from how far the black and white look already had the screen on a pane.
        const auto* Look = GetWorld()->GetSubsystem<UFrontRoomsWarnLookSubsystem>();
        UFrontRoomsCaughtTv::HandOver(GetWorld(), Look && Look->IsShown() ? Look->LastRecord().Tube : 0.f, {});
        if (auto* Pawn = Cast<APawn>(Run.Player.Actor.Get()))
            if (auto* Player = Cast<APlayerController>(Pawn->GetController()))
                Mode->ShowCaught(*Player, Run.Floor, Run.ExploredBefore + Run.ExploredFloor.Num());
    }
    return true;
}

void AFrontRoomsProceduralWorld::RelayPlayerStep(float DeltaSeconds, const APawn& Pawn)
{
    auto& Run = *RelayRun;
    const auto* Walker = Cast<AFrontRoomsProceduralPreviewCharacter>(&Pawn);
    if (!Walker || Walker->GetVelocity().SizeSquared2D() < 1.f) return;
    const bool bSprint = Walker->GetPlayerGait() == PlayerGait::Run;
    if (bSprint && !Run.bLastStepSprint) Run.StepClock = 0.f;
    Run.bLastStepSprint = bSprint;
    Run.StepClock += DeltaSeconds;
    if (Run.StepClock <= (bSprint ? .3f : .5f)) return;
    Run.StepClock = 0.f;
    if (Run.HeardStep && FVector::DistSquared2D(*Run.HeardStep, Run.Player.Feet) < FMath::Square(50.0)) return;
    Run.HeardStep = Run.Player.Feet;
    if (bSprint)
    {
        RelayLayer->ReportNoise(Run.Player.Feet, Relay::NoiseKind::Sprint);
        RelayLayer->ReportDisturbance(Relay::Disturbance::Sprint, Run.Player.Feet);
    }
    else if (Walker->GetPlayerGait() == PlayerGait::Walk) RelayLayer->ReportNoise(Run.Player.Feet, Relay::NoiseKind::Walk);
}

bool AFrontRoomsProceduralWorld::IsRelayStairSanctuary(FVector PlayerFeet) const
{
    if (!Opening) return false;
    const auto Cell = Grid(CellOf(GetActorTransform().InverseTransformPosition(PlayerFeet)));
    return Opening->Reservation.IsExit(Cell) || (Opening->Floor > 1 && Opening->Reservation.IsStart(Cell));
}

void AFrontRoomsProceduralWorld::ReportRelayDoorBodyContact(AFrontRoomsStreamedDoor& Door, FVector PlayerFeet, bool bThrowStopped)
{
    if (!Opening || !RelayRun || RelayRun->bCaught || !RelayLayer->IsReleased() || !RelayRun->Actor.IsValid() ||
        ExitInteraction->IsExitDoor(Door.GetEdgeKey()) || FindLoadedDoor(Door.GetEdgeKey()) != &Door ||
        IsRelayStairSanctuary(PlayerFeet)) return;
    if (bThrowStopped)
    {
        CommitRelayCatch();
        return;
    }
    if (bBodyDoors && Door.RelayMayBreak() && RelayRun->Actor->GetState() != EFrontRoomsRelayRigState::BreakDoor)
    {
        RelayRun->PendingBracedDoor = &Door;
        LearnRule(run_records::Rule::CloseDoors);
    }
}

void AFrontRoomsProceduralWorld::BeginRelayDoorBreak(AFrontRoomsStreamedDoor& Door, FVector Crossing, bool bBraced)
{
    auto& Run = *RelayRun;
    Run.bBracedBreak = bBraced;
    if (bBraced && Run.PushedDoor.Get() == &Door) Run.PushedDoor.Reset();
    Run.BreakResume = Run.Actor->GetState();
    Run.BreakingGoal = Run.RouteGoal;
    if (Run.BreakResume == EFrontRoomsRelayRigState::Withdraw)
    {
        Run.Withdraw.InterruptedRoute = MoveTemp(Run.Route);
        Run.Withdraw.InterruptedRouteIndex = Run.RouteIndex;
    }
    Run.BreakCrossing = Crossing;
    Run.BreakingDoor = &Door;
    Door.AlignRelaySwing(Run.Actor->GetActorLocation());
    constexpr float Times[] = {2.5f, 2.3f, 2.1f, 1.9f, 1.9f};
    Run.BreakSeconds = Times[FMath::Clamp(GetLiveTier(), 1, 5) - 1] + (Door.IsOpeningLocked() ? .5f : 0.f);
    Run.BlowCount = FMath::Max(1, FMath::RoundToInt(Run.BreakSeconds / .5f));
    Run.Blows = FMath::Min(Door.GetKeptRelayBlows(), Run.BlowCount - 1);
    Run.BreakStartingClock = FMath::Min(Run.Blows * .5f, FMath::Max(0.f, Run.BreakSeconds - .6f));
    SetRelayRigState(EFrontRoomsRelayRigState::BreakDoor);
}

void AFrontRoomsProceduralWorld::AdvanceRelayDoorBreak()
{
    auto& Run = *RelayRun;
    auto* Door = Run.BreakingDoor.Get();
    const bool bBracedBreak = Run.bBracedBreak && !IsRelayStairSanctuary(Run.Player.Feet);
    if (Door && !Door->IsBroken() && !bBracedBreak && Door->IsPassable())
    {
        EndRelayDoorBreak();
        return;
    }

    const float Time = Run.StateTime + Run.BreakStartingClock + .0001f;
    const float Last = Run.BreakSeconds - .1f;
    const int32 Final = Run.BlowCount - 1;
    const int32 Due = Time >= Last ? Final : Time >= Last - .3f ? Final - 1 :
        FMath::Min(Final - 1, FMath::FloorToInt32(Time / .5f) - 1);
    while (Door && !Door->IsBroken() && Run.Blows <= Due)
    {
        const int32 StageBefore = Door->GetRelayDamageStage();
        const int32 Blow = Run.Blows++;
        const FVector RelayFeet = Run.Actor->GetActorLocation();
        const FVector StrikeLocation = RelayFeet + FVector(0., 0., 100.);
        const FIntPoint SourceCell = CellOf(GetActorTransform().InverseTransformPosition(StrikeLocation));
        if (!Door->StrikeForRelay(Blow, Run.BlowCount, RelayLampLevel(SourceCell))) break;
        Door->AlignRelaySwing(RelayFeet);
        Run.InspectThreat.HearBlow(Run.HunterClock, FVector::Distance(Run.BreakCrossing, Run.Player.Eye) / CmPerMetre);
        Run.bDoorBlow = true;
        Run.bFinalDoorBlow = Blow == Final;
        const int32 Stage = Door->GetRelayDamageStage();
        UFrontRoomsRelayAudioSubsystem::DoorBlow(GetWorld(), Run.BreakCrossing, float(Blow + 1) / Run.BlowCount,
            Stage, Door->UsesSteelBreakFamily(), Stage > StageBefore);
        // Each blow is felt a little harder than the one before it.
        UFrontRoomsCameraJolts::Shake(GetWorld(), Run.BreakCrossing, UFrontRoomsCameraJolts::BlowRangeCm,
            FMath::Lerp(.2f, .6f, Final > 0 ? float(Blow) / Final : 1.f), .15f);
    }

    if (Time < Run.BreakSeconds) return;
    if (Door && Door->BreakForRelay(Run.Actor->GetActorLocation()))
    {
        CampaignRunStats.DoorBroken();
        Run.InspectThreat.HearBreak(Run.HunterClock, FVector::Distance(Run.BreakCrossing, Run.Player.Eye) / CmPerMetre);
        UFrontRoomsRelayAudioSubsystem::DoorBroke(GetWorld(), Run.BreakCrossing);
        UFrontRoomsCameraJolts::Shake(GetWorld(), Run.BreakCrossing, UFrontRoomsCameraJolts::BlowRangeCm, 1.f, .3f);
    }
    if (Time >= Run.BreakSeconds + .30f) EndRelayDoorBreak();
}

void AFrontRoomsProceduralWorld::EndRelayDoorBreak()
{
    auto& Run = *RelayRun;
    Run.BreakingDoor.Reset();
    Run.bBracedBreak = false;
    if (Run.Actor.IsValid() && Run.Actor->GetState() == EFrontRoomsRelayRigState::BreakDoor)
    {
        SetRelayRigState(Run.BreakResume);
        if (Run.BreakResume == EFrontRoomsRelayRigState::Withdraw)
        {
            // Unity resumes Withdraw with its path intact. Its next tick owns the seen,
            // timeout and blocked-route selectors, including the one-OPEN reservation.
            Run.Route = MoveTemp(Run.Withdraw.InterruptedRoute);
            Run.RouteIndex = Run.Withdraw.InterruptedRouteIndex;
            Run.RouteGoal = Run.BreakingGoal;
        }
        else PlanRelayRoute(Run.BreakingGoal, true);
    }
}

TOptional<FIntPoint> AFrontRoomsProceduralWorld::FRuntimeRelay::NextCell(FIntPoint At) const
{
    FIntPoint Next = At;
    if (Actor->GetState() == EFrontRoomsRelayRigState::BreakDoor)
    {
        if (!BreakingDoor.IsValid()) return {};
        const auto Key = BreakingDoor->GetEdgeKey();
        const FIntPoint Far = Key.Cell + (Key.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0));
        Next = At == Far ? Key.Cell : Far;
    }
    else if (Actor->GetState() != EFrontRoomsRelayRigState::Listen)
        for (int32 Index = RouteIndex; Next == At && Route.IsValidIndex(Index); ++Index) Next = Route[Index];
    return FMath::Abs(Next.X - At.X) + FMath::Abs(Next.Y - At.Y) == 1 ? TOptional<FIntPoint>(Next) : TOptional<FIntPoint>();
}

FFrontRoomsRelayStage AFrontRoomsProceduralWorld::FRuntimeRelay::StageBody(const AFrontRoomsProceduralWorld& World, bool bFrozen) const
{
    constexpr double WindowHalfCm = 70.;
    constexpr double HoodHeightCm = 150.;
    constexpr double HoodRadiusCm = 18.;
    constexpr double ProbeReachCm = 130.;

    FFrontRoomsRelayStage Stage;
    Stage.bFrozen = bFrozen;
    const FTransform& Transform = World.GetActorTransform();
    const FVector Feet = Actor->GetActorLocation();
    const FIntPoint At = CellOf(Transform.InverseTransformPosition(Feet));
    const auto Next = NextCell(At);
    Stage.CeilingCm = World.RelayCeiling(At);
    if (Next) Stage.CeilingCm = FMath::Min(Stage.CeilingCm, World.RelayCeiling(*Next));
    if (Actor->GetState() == EFrontRoomsRelayRigState::BreakDoor)
        Stage.Blows = FFrontRoomsRelayBlows::Read(Blows, BlowCount, BreakSeconds, BreakStartingClock, StateTime);

    for (const FIntPoint Step : WalkSteps)
    {
        const FIntPoint To = At + Step;
        const bool bAhead = Next && *Next == To;
        const EdgeKind Kind = World.TryRuntimeEdge(At, To).Get(EdgeKind::Wall);
        if (Kind == EdgeKind::Wall || Kind == EdgeKind::Open || (Kind == EdgeKind::Window && !bAhead)) continue;

        auto& Gap = Stage.Openings.AddDefaulted_GetRef();
        Gap.Centre = World.RelayCrossingPoint(At, To);
        Gap.Centre.Z = Feet.Z;
        Gap.Through = Transform.TransformVectorNoScale(CellCenter(To) - CellCenter(At)).GetSafeNormal2D();
        Gap.bAhead = bAhead;
        if (Kind == EdgeKind::Window) Gap.HalfCm = WindowHalfCm;
        else if (Kind == EdgeKind::Arch)
        {
            MapCarveArch Span;
            const auto* Carve = World.Opening ? World.Opening->ActiveCarve() : nullptr;
            if (!(Carve && Carve->TryArch(Grid(At), Grid(To), Span)) && !World.RunRoomArch(Grid(At), Grid(To), Span))
                Span = MapArchOpening(World.LoadedSeed, Grid(At), Grid(To));
            Gap.HalfCm = Span.width * CmPerMetre * .5;
        }
        else if (const auto* Door = World.FindLoadedDoor(EdgeKey(At, To))) Gap.LeafDegrees = Door->GetDoorOpenAngle();
    }

    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayHood), false, Actor.Get());
    if (Player.Actor.IsValid()) Query.AddIgnoredActor(Player.Actor.Get());
    FHitResult Hit;
    const FVector Hood = Feet + FVector::UpVector * HoodHeightCm;
    if (World.GetWorld()->SweepSingleByChannel(Hit, Hood, Hood + Actor->GetActorForwardVector() * (ProbeReachCm - HoodRadiusCm),
            FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(HoodRadiusCm), Query) &&
        !Hit.bStartPenetrating && !Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()))
        Stage.ClearAheadCm = static_cast<float>(Hit.Distance + HoodRadiusCm);
    return Stage;
}

void AFrontRoomsProceduralWorld::SettleRelayDoor()
{
    if (!RelayRun) return;
    if (AFrontRoomsStreamedDoor* Door = RelayRun->PushedDoor.Get()) Door->SettleAjarForRelay();
    RelayRun->PushedDoor.Reset();
}

Relay::PerceptionFrame AFrontRoomsProceduralWorld::ReadRelaySenseFrame() const
{
    const auto& Run = *RelayRun;
    const AFrontRoomsRelayActor& Actor = *Run.Actor;
    Relay::PerceptionFrame Frame;
    Frame.clock = Run.HunterClock;
    Frame.motion = PursuitMotion(Actor.GetState());
    Frame.routeCell = Grid(CellOf(GetActorTransform().InverseTransformPosition(Actor.GetActorLocation())));
    Frame.released = RelayLayer->IsReleased();
    Frame.lockingOn = Run.Pursuit.Read().LockingOn();
    Frame.seesNow = RelayLayer->ReadSight().bRelaySeesPlayer;
    Frame.fading = Run.Pursuit.Read().fading;
    Frame.cautiousSpent = Run.bCautiousSpent;
    return Frame;
}

Relay::PerceptionMap AFrontRoomsProceduralWorld::MakeRelaySenseMap()
{
    Relay::PerceptionMap Map;
    Map.built = [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)); };
    Map.allowedEstimate = [this](GridCoord Cell) { return RelayCellLoaded(Point(Cell)) && !RelaySanctuary(Point(Cell)); };
    Map.passage = [this](GridCoord A, GridCoord B) { return RelayPassage(Point(A), Point(B)); };
    Map.center = [](GridCoord Cell) { return ToRelay(CellCenter(Point(Cell))); };
    Map.nextRandom = [this] { return MapHash::Next(RelayRun->Rng); };
    return Map;
}

void AFrontRoomsProceduralWorld::OnRelayNoiseReported(const FFrontRoomsRelayNoise& Noise)
{
    if (!RelayRun || !RelayRun->Actor.IsValid()) return;
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const auto Frame = ReadRelaySenseFrame();
    Run.Perception.Hear(Frame, Noise.Hearing, ToRelay(Transform.InverseTransformPosition(Noise.Position)), MakeRelaySenseMap());
    const auto& Event = Run.Perception.Read().events;
    if (Event.audible || Event.checkVisibleDoor)
    {
        const FIntPoint Source = CellOf(Transform.InverseTransformPosition(Noise.Position));
        for (const auto Offset : WalkSteps)
        {
            const FIntPoint Next = Source + Offset;
            if (RelayPassage(Source, Next).kind != EdgeKind::Door ||
                FVector::DistSquared2D(RelayCrossingPoint(Source, Next), Noise.Position) > FMath::Square(20.0)) continue;
            const auto Key = EdgeKey(Source, Next);
            if (Event.checkVisibleDoor)
            {
                const AActor* Door = FindLoadedDoor(Key);
                if (!Door) continue;
                const FVector Eye = Run.Actor->GetActorLocation() + FVector::UpVector * 160.0;
                FVector NearLeaf = Noise.Position;
                NearLeaf.Z = Eye.Z;
                const FVector Direction = NearLeaf - Eye;
                if (Direction.SizeSquared2D() > FMath::Square(1500.0) ||
                    FVector::DotProduct(Direction.GetSafeNormal2D(), Run.Actor->GetActorForwardVector()) <
                        FMath::Cos(FMath::DegreesToRadians(110.0))) continue;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelaySightDoor), false, Run.Actor.Get());
                if (Run.Player.Actor.IsValid()) Query.AddIgnoredActor(Run.Player.Actor.Get());
                FHitResult Hit;
                if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, NearLeaf, ECC_Visibility, Query) && Hit.GetActor() != Door)
                    continue;
            }
            Run.BreakLicenses.Add(Key);
            if (Event.audible)
                Run.Perception.NoteHeardDoor(Grid(Source), Grid(Next), Run.HunterClock, Run.LastSeenWorld.IsSet(), Frame.seesNow);
        }
    }
    ApplyRelaySense(Point(Frame.routeCell));
}

void AFrontRoomsProceduralWorld::ApplyRelaySense(FIntPoint At)
{
    auto& Run = *RelayRun;
    const FTransform Transform = GetActorTransform();
    const auto& Sense = Run.Perception.Read();
    if (Sense.events.spentCautious) Run.bCautiousSpent = true;
    if (Sense.events.wayOutLook) RelayLayer->NotifyWayOutLook();
    if (Sense.events.lastKnown) Run.LastKnown = Transform.TransformPosition(ToLocal(*Sense.events.lastKnown));
    if (Sense.events.listenPoint) Run.ListenPoint = Transform.TransformPosition(ToLocal(*Sense.events.listenPoint));
    if (Sense.events.restartFullSearch)
    {
        BeginRelaySearch(At, false);
        return;
    }
    if (!Sense.events.investigate) return;

    const auto Estimate = *Sense.events.investigate;
    const FIntPoint Cell = Point(Estimate.cell);
    const auto Route = WalkRelayCells(At, 64, [this](FIntPoint A, FIntPoint B)
    {
        const auto Passage = RelayPassage(A, B);
        return std::isfinite(Passage.cost) && (Passage.kind != EdgeKind::Window || (bSashPry && Passage.cost == 0.f));
    });
    FIntPoint From = At;
    for (const FIntPoint To : TraceRelayRoute(Route, Cell))
    {
        const auto Edge = RelayPassage(From, To);
        if (Edge.kind == EdgeKind::Door && Edge.cost >= Relay::ShutOpening) Run.BreakLicenses.Add(EdgeKey(From, To));
        From = To;
    }
    Run.bCautiousSearch = Sense.cautious;
    Run.bSightSearch = false;
    SetRelayRigState(EFrontRoomsRelayRigState::Hunt);
    if (!PlanRelayRoute(Transform.TransformPosition(ToLocal(Estimate.point)), true))
        BeginRelaySearch(At, Run.bCautiousSearch);
}

int32 AFrontRoomsProceduralWorld::RelayAudioZone(FVector Feet, bool bIncludeRun) const
{
    const FIntPoint Cell = CellOf(GetActorTransform().InverseTransformPosition(Feet));
    if (Opening && Opening->Reservation.IsReserved(Grid(Cell))) return 4;
    if (bIncludeRun && IsRunRoomCell(Grid(Cell))) return 5;
    const auto* Chunk = LoadedChunkSnapshot(Cell);
    if (!Chunk) return 1;
    if (Chunk->ownZone.theme == ZoneTheme::Office) return 3;
    const float Ceiling = RelayCeiling(Cell);
    return Ceiling >= 540.f ? 2 : Ceiling <= 240.f ? 0 : 1;
}

void AFrontRoomsProceduralWorld::UpdateRelayWarningLights(float DeltaSeconds)
{
    if (!RelayRun || DeltaSeconds <= 0.f) return;
    auto& Run = *RelayRun;
    if (!Run.WarningLights) Run.WarningLights.Emplace(Seed, Rules.bSteadyLamps);
    using Fixture = FrontRoomsProceduralLighting::FFixture;
    const auto FindFixture = [this](GridCoord At) -> Fixture*
    {
        auto* Chunk = Chunks.Find(Point(MapGenerator::ChunkOf(At)));
        return Chunk ? Chunk->Lighting.Fixtures.FindByPredicate([At](const Fixture& F) { return F.Cell == Point(At); }) : nullptr;
    };
    lamps::WarningLampMap Map;
    Map.built = [this](GridCoord At) { return RelayCellLoaded(Point(At)) && !RelaySanctuary(Point(At)); };
    Map.edge = [this](GridCoord A, GridCoord B) { return TryRuntimeEdge(Point(A), Point(B)).Get(EdgeKind::Wall); };
    Map.zone = [this](GridCoord At)
    {
        const auto* Chunk = LoadedChunkSnapshot(Point(At));
        if (!Chunk) return GridCoord{};
        const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        return Chunk->zone[LocalIndex(At.x - Origin.x, At.y - Origin.y)];
    };
    Map.room = [this](GridCoord At) -> std::optional<CellRect>
    {
        if (Opening)
        {
            const auto* Layout = Opening->Floor == 1 ? &Opening->Plan.layout :
                Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;
            if (Layout && Layout->InStation(At)) return Layout->station;
        }
        const auto* Chunk = LoadedChunkSnapshot(Point(At));
        if (!Chunk) return {};
        const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        for (auto Index = Chunk->rooms.size(); Index > 0; --Index)
        {
            const auto Room = Chunk->rooms[Index - 1];
            if (Room.Contains(At.x - Origin.x, At.y - Origin.y))
                return CellRect{Origin.x + Room.x, Origin.y + Room.y, Room.w, Room.h};
        }
        return {};
    };
    Map.center = [](GridCoord At) { return ToRelay(CellCenter(Point(At))); };
    Map.lamp = [FindFixture](GridCoord At) -> std::optional<ModuleLamp>
    {
        const auto* Lamp = FindFixture(At);
        return Lamp ? std::optional<ModuleLamp>{Lamp->State.mode} : std::nullopt;
    };
    Map.ambientHold = [FindFixture](GridCoord At, bool bHold)
    {
        if (auto* Lamp = FindFixture(At)) Lamp->State.ambientHold = bHold;
    };
    Map.holdWeight = [&Run](GridCoord At)
    {
        const auto* Hold = Run.WarningHolds.Find(Point(At));
        return Hold ? (*Hold)->weight : 0.f;
    };
    Map.hold = [&Run, FindFixture](GridCoord At, ModuleLamp Look, float Seconds)
    {
        auto& Hold = Run.WarningHolds.FindOrAdd(Point(At));
        if (!Hold) Hold = MakeShared<lamps::WarningLampHold>();
        Fixture* Lamp = FindFixture(At);
        Hold->Start(Look, Seconds, FrontRoomsProceduralLighting::GetReduceFlashing(),
            Lamp ? std::optional<float>{Lamp->State.level} : std::nullopt);
        if (Lamp) Lamp->WarningHold = Hold;
    };
    Map.releaseHold = [&Run](GridCoord At, float Delay, float Seconds)
    {
        if (const auto* Hold = Run.WarningHolds.Find(Point(At))) (*Hold)->Release(Delay, Seconds);
    };
    const FTransform Transform = GetActorTransform();
    const GridCoord Player = Grid(CellOf(Transform.InverseTransformPosition(Run.Player.Feet)));
    const AFrontRoomsRelayActor* Body = Run.Actor.IsValid() ? Run.Actor.Get() : GetStagedRelay();
    const GridCoord RelayCell = Body ? Grid(CellOf(Transform.InverseTransformPosition(Body->GetActorLocation()))) : Player;
    const auto& Perception = Run.Pursuit.Read();
    auto& Lights = *Run.WarningLights;
    const int32 Stage = RelayLayer->IsReleased() && !Run.bCaught ? Perception.warning.Stage() : IsHallWarning() ? 1 : 0;
    const bool bReduced = FrontRoomsProceduralLighting::GetReduceFlashing();
    Lights.Tick(DeltaSeconds, Stage, Perception.lockedOn, bReduced, Player, RelayCell, Map);
    if (RuntimeRunRooms && Lights.Events().burst) WarnRunRoom(Player, Stage, bReduced);
    if (Lights.Events().burst && Lights.Events().burst->lampCount > 0) RelayLayer->NotifyBrownout();
    Lights.AdvanceOverrides(DeltaSeconds);
    for (auto It = Run.WarningHolds.CreateIterator(); It; ++It)
    {
        Fixture* Lamp = FindFixture(Grid(It.Key()));
        It.Value()->Advance(DeltaSeconds, Lamp ? &Lamp->State : nullptr);
        if (Lamp) Lamp->WarningHold = It.Value()->active ? It.Value() : nullptr;
        if (!It.Value()->active) It.RemoveCurrent();
    }
    for (auto& Pair : Chunks)
        for (auto& Lamp : Pair.Value.Lighting.Fixtures)
            Lamp.WarningGain = Lights.Multiplier(Grid(Lamp.Cell));
    if (auto* Audio = GetWorld()->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>())
    {
        const bool bCanWarn = !Run.Player.bInSanctuary && !Run.bCaught;
        Audio->SetWarningGroan(Lights.Bursting() && bCanWarn);
        if (bCanWarn && Lights.Events().burst)
        {
            FrontRoomsFmodRuntime::FEventInfo Info;
            if (FrontRoomsFmodRuntime::InspectEvent(TEXT("event:/Ambience/HumBed"), Info))
                FrontRoomsCaptions::Post(GetWorld(), Lights.Events().burst->lampCount > 0 && !Rules.bSteadyLamps ?
                    TEXT("[LIGHTS DIP]") : TEXT("[HUM DROPS]"), {}, 2.f);
        }
    }
}

void AFrontRoomsProceduralWorld::OnStreamedDoorCue(const AFrontRoomsStreamedDoor& Door, const FFrontRoomsDoorCue& Cue)
{
    const auto Key = Door.GetEdgeKey();
    const FVector At = RelayCrossingPoint(Key.Cell, Key.Cell + (Key.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0)));
    UFrontRoomsDoorHandles::Cue(Door, Cue);
    if (Cue.Kind == EFrontRoomsDoorCue::Locked && Cue.bPlayerAction)
    {
        // The map marks the opening centre; the Relay still hears the handle on the trier's face.
        const bool bSealedExit = ExitInteraction->IsExitDoor(Key) && !ExitInteraction->IsDoorLocked(Key);
        if (!bSealedExit) RecordPhoneLockedDoor(At);
        // The reception's own locked door costs nothing to try: the Relay is never out before it opens.
        if (!Reception->IsReceptionDoor(Key))
        {
            RelayLayer->ReportNoise(Cue.Position, Relay::NoiseKind::Rattle);
            RelayLayer->ReportDisturbance(Relay::Disturbance::Rattle, Cue.Position);
        }
        NotifyPlayerDoorLocked(Cue.Position, true);
    }
    else if (Cue.Kind == EFrontRoomsDoorCue::OpenStarted || Cue.Kind == EFrontRoomsDoorCue::ShutStarted)
    {
        const bool bFast = Cue.bPlayerAction && Cue.bFast;
        const bool bOpening = Cue.Kind == EFrontRoomsDoorCue::OpenStarted;
        if (bFast) FrontRoomsMobileHaptics::PlayNear(GetWorld(), Cue.Position,
            bOpening ? FrontRoomsMobileHaptics::FMoment::DoorBarge : FrontRoomsMobileHaptics::FMoment::DoorSlam);
        // A shoulder through the door is one shove forward.
        if (bFast && bOpening)
            UFrontRoomsCameraJolts::Kick(GetWorld(), At, UFrontRoomsCameraJolts::DoorRangeCm, .45f, .16f);
        const auto Noise = bFast ? (bOpening ? Relay::NoiseKind::Barge : Relay::NoiseKind::Slam) :
            (!Cue.bPlayerAction && bOpening ? Relay::NoiseKind::Unlock : Relay::NoiseKind::Ease);
        RelayLayer->ReportNoise(At, Noise);
        if (Cue.bPlayerAction)
            RelayLayer->ReportDisturbance(bFast ? bOpening ? Relay::Disturbance::Barge : Relay::Disturbance::Slam :
                Relay::Disturbance::EaseDoor, At);
    }
    else if (Cue.Kind == EFrontRoomsDoorCue::Latched)
    {
        FrontRoomsMobileHaptics::PlayNear(GetWorld(), Cue.Position, FrontRoomsMobileHaptics::FMoment::DoorLatch);
        UFrontRoomsCameraJolts::Shake(GetWorld(), Cue.Position, UFrontRoomsCameraJolts::DoorRangeCm, .3f, .15f);
    }
    else if (Cue.Kind == EFrontRoomsDoorCue::Handle)
        UFrontRoomsCameraJolts::Shake(GetWorld(), Cue.Position, UFrontRoomsCameraJolts::DoorRangeCm, .3f, .15f);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/Engine.h"
#include "FrontRoomsRelayTestAccess.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

const AFrontRoomsStreamedDoor* FFrontRoomsRelayBraceTestAccess::BreakingDoor(const AFrontRoomsProceduralWorld& Map)
{
    return Map.GetRelayBreakingDoor();
}

bool FFrontRoomsRelayBraceTestAccess::CanWalk(const AFrontRoomsProceduralWorld& Map, FIntPoint A, FIntPoint B)
{
    const auto Edge = Map.RelayPassage(A, B);
    return (Edge.kind == EdgeKind::Open || Edge.kind == EdgeKind::Arch) && Edge.cost == 0.f;
}

FVector FFrontRoomsRelayBraceTestAccess::Crossing(const AFrontRoomsProceduralWorld& Map, FIntPoint A, FIntPoint B)
{
    return Map.RelayCrossingPoint(A, B);
}

bool FFrontRoomsRelayBraceTestAccess::Fits(const AFrontRoomsProceduralWorld& Map, FVector Feet, bool bFurniture)
{
    return Map.RelayRun->Fits(Map, Feet, bFurniture);
}

float FFrontRoomsRelayBraceTestAccess::DepthCm(const AFrontRoomsProceduralWorld& Map, FVector Feet, FString* Into)
{
    const FVector Centre = Feet + FVector::UpVector * AFrontRoomsRelayActor::ProbeCenterCm;
    float Free = 0.f;
    for (const float Less : {0.f, .01f, .1f, .5f, 1.f, 1.5f, 2.f, 2.7f, 4.f, 8.f, 16.f, 29.f})
    {
        TArray<FOverlapResult> Found;
        const auto Body = FCollisionShape::MakeCapsule(AFrontRoomsRelayActor::ProbeRadiusCm - Less, AFrontRoomsRelayActor::ProbeHalfCm);
        if (!Map.GetWorld()->OverlapMultiByChannel(Found, Centre, FQuat::Identity, ECC_Pawn, Body, Map.RelayRun->WalkQuery())) return Free;
        Free = FMath::Max(Less, .001f);
        const auto* Part = Found.FindByPredicate([](const FOverlapResult& One) { return One.bBlockingHit; });
        if (Into && Part)
        {
            const auto* Mesh = Cast<UStaticMeshComponent>(Part->GetComponent());
            *Into = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetName() : GetNameSafe(Part->GetActor());
        }
    }
    return Free;
}

bool FFrontRoomsRelayBraceTestAccess::IsClear(const AFrontRoomsProceduralWorld& Map, FVector From, FVector To,
    bool bFurniture, FString* Blocker)
{
    FHitResult Hit;
    if (!Map.RelayRun->Meets(Map, From, To, bFurniture, Hit)) return true;
    const auto* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
    if (Blocker) *Blocker = Part && Part->GetStaticMesh() ? Part->GetStaticMesh()->GetName() : GetNameSafe(Hit.GetActor());
    return false;
}

void FFrontRoomsRelayBraceTestAccess::StageWalk(AFrontRoomsProceduralWorld& Map, AFrontRoomsRelayActor& Body, FVector Feet,
    FVector Facing)
{
    Map.RelayRun = MakeShared<AFrontRoomsProceduralWorld::FRuntimeRelay>();
    Map.RelayRun->Actor = &Body;
    Body.SetActorLocationAndRotation(Feet, Facing.Rotation());
    Body.SetState(EFrontRoomsRelayRigState::Chase);
}

bool FFrontRoomsRelayBraceTestAccess::PlanWalk(AFrontRoomsProceduralWorld& Map, FVector Goal)
{
    return Map.PlanRelayRoute(Goal, true);
}

bool FFrontRoomsRelayBraceTestAccess::Walk(AFrontRoomsProceduralWorld& Map, float SpeedCm, float Seconds)
{
    return Map.FollowRelayRoute(SpeedCm, Seconds);
}

int32 FFrontRoomsRelayBraceTestAccess::CountDetours(const AFrontRoomsProceduralWorld& Map) { return Map.RelayRun->Steering.Detours(); }
int32 FFrontRoomsRelayBraceTestAccess::CountPassesThrough(const AFrontRoomsProceduralWorld& Map) { return Map.RelayRun->Steering.Ghosts(); }
bool FFrontRoomsRelayBraceTestAccess::IsPassingThrough(const AFrontRoomsProceduralWorld& Map) { return Map.RelayRun->Steering.Ghosting(); }

void FFrontRoomsRelayBraceTestAccess::Aside(AFrontRoomsProceduralWorld& Map, TFunctionRef<void()> Act)
{
    const auto Running = Map.RelayRun;
    Act();
    Map.RelayRun = Running;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayWithdrawTest, "FrontRooms.Relay.WithdrawOneOpen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayWithdrawTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The isolated gameplay world exists"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("The original native campaign map streams"), Map)) return false;
    Map->Seed = 20656951;
    Map->ChunkRadius = 2;
    Map->bFollowPlayer = false;
    Map->bUseAuthoredModules = true;
    Map->bUseReceptionOpening = true;
    Map->bUseExitSequence = true;
    Map->BindRelay();
    if (!TestTrue(TEXT("The authored floor and its actual doors build"),
        Map->PrepareOpening() && Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;

    TArray<FFrontRoomsDoorEdgeKey> Keys;
    Map->LoadedDoors.GetKeys(Keys);
    Keys.Sort([](const FFrontRoomsDoorEdgeKey& A, const FFrontRoomsDoorEdgeKey& B)
    {
        if (A.Cell.X != B.Cell.X) return A.Cell.X < B.Cell.X;
        if (A.Cell.Y != B.Cell.Y) return A.Cell.Y < B.Cell.Y;
        return A.bNorth < B.bNorth;
    });
    FFrontRoomsDoorEdgeKey Chosen;
    FIntPoint From = FIntPoint::ZeroValue, To = FIntPoint::ZeroValue;
    AFrontRoomsStreamedDoor* Leaf = nullptr;
    for (const auto& Key : Keys)
    {
        auto* Candidate = Map->FindLoadedDoor(Key);
        if (!Candidate || !Candidate->RelayMayOpen() || Candidate->IsBroken() || Candidate->IsRelayAjar() ||
            Candidate->GetDoorOpenAngle() > .01f) continue;
        const FIntPoint Other = Key.Cell + (Key.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0));
        if (!Map->RelayCellLoaded(Key.Cell) || !Map->RelayCellLoaded(Other) ||
            Map->RelaySanctuary(Key.Cell) || Map->RelaySanctuary(Other)) continue;
        bool bInterior = true;
        for (int32 Y = -1; Y <= 1; ++Y)
            for (int32 X = -1; X <= 1; ++X)
                if (!Map->RelayCellLoaded(Other + FIntPoint(4 * X, 4 * Y))) bInterior = false;
        if (!bInterior) continue;
        const auto Open = WalkRelayCells(Key.Cell, Relay::WithdrawReach, [&](FIntPoint A, FIntPoint B)
        {
            const auto Edge = Map->RelayPassage(A, B);
            return std::isfinite(Edge.cost) && (Edge.kind == EdgeKind::Window ? Edge.cost == 0.f :
                Edge.kind != EdgeKind::Door || Edge.cost < Relay::ShutOpening);
        });
        if (Open.ContainsByPredicate([Other](const FRelayCellVisit& Visit) { return Visit.Cell == Other; })) continue;
        Leaf = Candidate;
        Chosen = Key;
        From = Key.Cell;
        To = Other;
        break;
    }
    if (!TestNotNull(TEXT("The generated level contains a legal closed door with no all-open route"), Leaf)) return false;

    // Isolate the previous-entry case. Other entry markers are covered by the portable ranking
    // cases, while the native map, collisions, actual door motion and passage queries stay live.
    for (auto& Chunk : Map->Chunks) Chunk.Value.RelayEntries.Reset();
    const FTransform Transform = Map->GetActorTransform();
    const FVector Centre = Map->RelayCrossingPoint(From, To);
    const FVector Direction = Transform.TransformVectorNoScale(CellCenter(To) - CellCenter(From)).GetSafeNormal2D();
    const FVector Stand = Centre - 45.f * Direction;
    auto* Actor = World->SpawnActor<AFrontRoomsRelayActor>();
    if (!TestNotNull(TEXT("The actual Relay body stages by the closed leaf"), Actor)) return false;
    Actor->StageAt(Stand, Direction, Map->RelayCeiling(From));
    Actor->SetState(EFrontRoomsRelayRigState::Hunt);

    auto* Runtime = Map->GetRelay();
    Runtime->ArmFloor(1, false);
    if (!TestTrue(TEXT("The actual Relay runtime owns the fixture placement"),
        Runtime->ForceCall(Stand, 0, Relay::Cause::Device, true) &&
        Runtime->CommitPlacement(Actor, Actor->RigFrame()))) return false;
    Map->RelayRun = MakeShared<AFrontRoomsProceduralWorld::FRuntimeRelay>();
    auto& Run = *Map->RelayRun;
    Run.Actor = Actor;
    Run.HunterClock = 3.f;
    Run.ArrivalFeet = Transform.TransformPosition(CellCenter(To));
    Run.Player.Feet = Stand - 3600.f * Direction;
    Run.Player.Eye = Run.Player.Feet + FVector::UpVector * 162.f;

    Map->BeginRelayWithdraw();
    if (!TestTrue(TEXT("The held return entry licenses exactly the actual closed leaf"),
        Run.Withdraw.bPicked && Run.Withdraw.Open == Chosen && Run.OpenLicenses.IsEmpty() &&
        Run.Withdraw.Reason == Relay::AwayReason::ExitReached)) return false;
    // Present an already-consumed origin so the resume assertion exercises a nonzero cursor.
    Run.Route.Insert(From, 0);
    ++Run.RouteIndex;
    const auto CheckBraceResume = [&](const TCHAR* What)
    {
        const auto Route = Run.Route;
        const auto Goal = Run.RouteGoal;
        const int32 Index = Run.RouteIndex;
        const auto Withdraw = Run.Withdraw;
        Map->BeginRelayDoorBreak(*Leaf, Centre, true);
        if (!TestTrue(TEXT("The braced leaf interrupts Withdraw with a real BreakDoor state"),
            Actor->GetState() == EFrontRoomsRelayRigState::BreakDoor && Run.BreakingDoor.Get() == Leaf)) return false;
        Run.HunterClock += .35f;
        // Exercise the resume seam without striking the same leaf used by the physical OPEN test below.
        Map->EndRelayDoorBreak();
        return TestTrue(What, Actor->GetState() == EFrontRoomsRelayRigState::Withdraw &&
            Run.Route == Route && Run.RouteIndex == Index && Run.RouteGoal == Goal &&
            Run.Withdraw.Open == Withdraw.Open && Run.Withdraw.bSpent == Withdraw.bSpent &&
            Run.Withdraw.StartedAt == Withdraw.StartedAt && Run.Withdraw.Retry == Withdraw.Retry &&
            Run.Withdraw.Seen == Withdraw.Seen && Run.Withdraw.Watched == Withdraw.Watched &&
            Run.Withdraw.Reason == Withdraw.Reason && Run.Withdraw.bPicked == Withdraw.bPicked &&
            Run.Withdraw.bRepicked == Withdraw.bRepicked && Run.Withdraw.bTerminal == Withdraw.bTerminal);
    };
    if (!CheckBraceResume(TEXT("A brace resumes the same route and its unspent OPEN reservation"))) return false;
    Map->TickRelayWithdraw(.05f, 160.f);
    if (!TestTrue(TEXT("Withdrawal opens the real leaf Ajar without a break and spends only its own OPEN"),
        Leaf->IsRelayAjar() && !Leaf->IsBroken() && Run.Withdraw.bSpent && !Run.Withdraw.Open &&
        Run.OpenLicenses.IsEmpty() && Run.BreakLicenses.IsEmpty())) return false;
    if (!CheckBraceResume(TEXT("A brace resumes the same route without replenishing a spent OPEN"))) return false;
    const float Started = Run.Withdraw.StartedAt;
    Run.HunterClock += .25f;
    Map->SetRelayRigState(EFrontRoomsRelayRigState::Search);
    Map->BeginRelayWithdraw();
    if (!TestTrue(TEXT("A temporary look does not replace the exit clock or Open budget"),
        Run.Withdraw.StartedAt == Started && Run.Withdraw.bSpent && !Run.Withdraw.Open)) return false;
    FVector LastFeet = Actor->GetActorLocation();
    for (int32 Frame = 0; Frame < 240 && Runtime->IsReleased(); ++Frame)
    {
        Leaf->AdvanceMotion(.05f);
        Run.HunterClock += .05f;
        Map->TickRelayWithdraw(.05f, 160.f);
        if (IsValid(Actor)) LastFeet = Actor->GetActorLocation();
    }
    TestTrue(TEXT("Relay clears the real doorway and parks at the original exit"),
        !Runtime->IsReleased() && !Runtime->ReadDirector().onMap &&
        CellOf(Transform.InverseTransformPosition(LastFeet)) == To && !Leaf->IsBroken());
    TestTrue(TEXT("The runtime Away event clears the one-OPEN history and old entry"),
        Run.Withdraw.StartedAt < 0.f && !Run.Withdraw.bSpent && !Run.Withdraw.Open && !Run.ArrivalFeet);
    return true;
}
#endif
