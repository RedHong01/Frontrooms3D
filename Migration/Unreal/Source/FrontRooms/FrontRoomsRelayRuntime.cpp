#include "FrontRoomsRelayRuntime.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"

namespace
{
    using namespace frontrooms::migration;
    namespace Relay = frontrooms::migration::relay;

    constexpr double CmPerMetre = 100.0;
    constexpr double CellCm = MapConstants::CellSizeMeters * CmPerMetre;
    constexpr double EyeHeightCm = 160.0;
    constexpr double RelayHighPointCm = 195.0;
    constexpr double ChaseSightCm = 1500.0;
    constexpr double ReferenceNearCm = 6.0;
    constexpr double RelayLitDistanceCm = 1600.0;
    constexpr float RelayLitLevel = .15f;
    constexpr float PlayerSightPeriod = .1f;
    constexpr float QueuedRetrySeconds = 10.f;
    constexpr int32 MaxPassedLites = 3;
    const FIntPoint Neighbors[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    GridCoord Grid(FIntPoint Point) { return {Point.X, Point.Y}; }
    FIntPoint Point(GridCoord Cell) { return {Cell.x, Cell.y}; }

    bool Released(EFrontRoomsRelayRigState State)
    {
        return State != EFrontRoomsRelayRigState::Dormant && State != EFrontRoomsRelayRigState::Away &&
            State != EFrontRoomsRelayRigState::Arrive;
    }

    bool HasValidPose(const FFrontRoomsRelayRigFrame& Frame)
    {
        return !Frame.Feet.ContainsNaN() && !Frame.HeadForward.ContainsNaN() && !Frame.BodyForward.ContainsNaN() &&
            FMath::IsFinite(Frame.Spotting);
    }

    void IgnoreActorTree(FCollisionQueryParams& Query, AActor* Actor)
    {
        if (!IsValid(Actor)) return;
        Query.AddIgnoredActor(Actor);
        TArray<AActor*> Attached;
        Actor->GetAttachedActors(Attached, true, true);
        Query.AddIgnoredActors(Attached);
    }
}

UFrontRoomsRelayRuntimeComponent::UFrontRoomsRelayRuntimeComponent()
{
    // The world calls Advance after its current streamed geometry and rig pose are ready.
    PrimaryComponentTick.bCanEverTick = false;
    Director.SetEventSink([this](const Relay::Event& Event)
    {
        if (Event.kind == Relay::EventKind::PendingDropped) QueuedRetryAge = 0.f;
        OnPolicyEvent.Broadcast(Event);
    });
}

void UFrontRoomsRelayRuntimeComponent::BindMap(AActor* Origin, FFrontRoomsRelayMapQueries Queries)
{
    Park();
    MapOrigin = Origin;
    Map = MoveTemp(Queries);
}

void UFrontRoomsRelayRuntimeComponent::BeginRun(Relay::PaceRules Rules)
{
    Park();
    Pace.Begin(Director, Rules);
}

Relay::PaceFrame UFrontRoomsRelayRuntimeComponent::ReadPaceFrame() const
{
    Relay::PaceFrame Frame;
    Frame.released = IsReleased();
    Frame.chasing = RigFrame.State == EFrontRoomsRelayRigState::Chase;
    Frame.breakingDoor = RigFrame.State == EFrontRoomsRelayRigState::BreakDoor;
    Frame.lockedOn = RigFrame.bLockedOn;
    Frame.perceived = Sight.IsPerceived();
    Frame.warningStage = RigFrame.WarnStage;
    Frame.spotting = RigFrame.Spotting;
    return Frame;
}

void UFrontRoomsRelayRuntimeComponent::AdvanceRun(float GameDelta)
{
    if (FMath::IsFinite(GameDelta)) Pace.Tick(Director, GameDelta, ReadPaceFrame());
}

void UFrontRoomsRelayRuntimeComponent::ArmFloor(int32 Tier, bool bHoldFirstCall)
{
    if (!MapOrigin.IsValid() || !Map.IsLoaded || !Map.Passage || Director.Read().armed) return;
    Director.SetTier(Tier);
    Director.HoldFirstCall(bHoldFirstCall);
    Director.Arm();
}

void UFrontRoomsRelayRuntimeComponent::HoldFirstCall(bool bHold)
{
    Director.HoldFirstCall(bHold);
}

void UFrontRoomsRelayRuntimeComponent::Park()
{
    Director.Disarm();
    ReleaseRig();
    QueuedRetryAge = 0.f;
    PlayerFrame = {};
}

void UFrontRoomsRelayRuntimeComponent::Advance(float GameDelta, int32 Tier, const FFrontRoomsRelayPlayerFrame& Player)
{
    if (!Director.Read().armed || !FMath::IsFinite(GameDelta) || GameDelta <= 0.f) return;
    if (!MapOrigin.IsValid())
    {
        Park();
        return;
    }

    PlayerFrame = Player;
    if (bBoundRig && !Rig.IsValid()) NotifyAway(Relay::AwayReason::UnbuiltCell);
    Director.SetTier(Tier);
    Director.SetSanctuary(PlayerFrame.bInSanctuary);
    const bool bPresent = Rig.IsValid() && (Released(RigFrame.State) || RigFrame.State == EFrontRoomsRelayRigState::Arrive);
    Director.SetOnMap(bPresent);
    Sight.bRelaySeesPlayer = RelaySeesPlayer();

    PlayerSightTime -= GameDelta;
    if (!IsReleased())
    {
        Sight = {};
        PlayerSightTime = 0.f;
    }
    else if (PlayerSightTime <= 0.f)
    {
        RefreshPlayerSight();
        PlayerSightTime = PlayerSightPeriod;
    }

    Pace.Observe(Director, ReadPaceFrame());
    EncounterTiming.Advance(GameDelta, bPresent, Pace.Chasing(), Director.Numbers().At(Director.Read().tier));
    const auto& State = Director.Read();
    if (!bPresent && State.hasQueuedDevice && !State.firstCallHeld &&
        (State.phase == Relay::Phase::Relax || State.phase == Relay::Phase::BuildUp))
    {
        QueuedRetryAge += GameDelta;
        if (QueuedRetryAge >= QueuedRetrySeconds && Director.ReleaseQueued()) QueuedRetryAge = 0.f;
    }
    Director.Tick(GameDelta);
}

bool UFrontRoomsRelayRuntimeComponent::CommitPlacement(AActor* Actor, const FFrontRoomsRelayRigFrame& Frame,
    TOptional<FVector> Estimate, int32 EstimateErrorCells)
{
    if (!MapOrigin.IsValid() || !Map.IsLoaded || !IsValid(Actor) || Actor == MapOrigin.Get() || Actor->GetWorld() != GetWorld()
        || bBoundRig || !Director.Read().pending || !HasValidPose(Frame) || (Estimate && Estimate->ContainsNaN()))
        return false;
    if ((!Released(Frame.State) && Frame.State != EFrontRoomsRelayRigState::Arrive) || !Map.IsLoaded(CellOf(Frame.Feet)))
        return false;

    Rig = Actor;
    bBoundRig = true;
    RigFrame = Frame;
    UpdateRigVisibility();
    // Dispatch consumes the real scene placement here, before the director's synchronous events.
    Director.SetOnMap(true);
    if (!Director.ResolvePending(true, Estimate ? PolicyPoint(*Estimate) : Relay::Point{}, EstimateErrorCells)) return false;
    Pace.Placed(Director);
    return true;
}

bool UFrontRoomsRelayRuntimeComponent::UpdateRig(const FFrontRoomsRelayRigFrame& Frame)
{
    if (!Rig.IsValid() || !HasValidPose(Frame)) return false;
    const bool bOldReleased = IsReleased();
    const bool bOldBodyCollision = RigFrame.bEnableBodyCollision;
    RigFrame = Frame;
    if (bOldReleased != IsReleased())
    {
        Sight = {};
        PlayerSightTime = 0.f;
    }
    if (bOldReleased != IsReleased() || bOldBodyCollision != Frame.bEnableBodyCollision) UpdateRigVisibility();
    return true;
}

void UFrontRoomsRelayRuntimeComponent::NotifyAway(Relay::AwayReason Reason)
{
    const bool bHadHunter = bBoundRig;
    ReleaseRig();
    Director.NotifyAway(Reason);
    if (bHadHunter) OnWentAway.Broadcast();
}

void UFrontRoomsRelayRuntimeComponent::NotifyTargetAcquired()
{
    if (IsReleased()) Director.NotifyTargetAcquired();
}

void UFrontRoomsRelayRuntimeComponent::NotifyWayOutLook()
{
    if (IsReleased()) Director.NotifyWayOutLook();
}

void UFrontRoomsRelayRuntimeComponent::NotifyGaveUp()
{
    if (IsReleased()) Director.NotifyGaveUp();
}

void UFrontRoomsRelayRuntimeComponent::NotifyBrownout()
{
    if (IsReleased() && Director.Guarantee()) Director.NotePerceived(Relay::Noticed::Brownout);
}

void UFrontRoomsRelayRuntimeComponent::ReportDisturbance(Relay::Disturbance Kind, FVector Position, Relay::Source Source,
    TOptional<bool> PlayerInSanctuary)
{
    if (!MapOrigin.IsValid() || Position.ContainsNaN()) return;
    Director.Disturb(Kind, PolicyPoint(Position), Source, PlayerInSanctuary.Get(PlayerFrame.bInSanctuary));
}

bool UFrontRoomsRelayRuntimeComponent::ReportDevice(FVector Position, const FString& Id)
{
    if (!MapOrigin.IsValid() || Position.ContainsNaN()) return false;
    const Relay::Point Point = PolicyPoint(Position);
    const auto& State = Director.Read();
    if (State.armed && !State.firstCallHeld && IsReleased() && Map.DeviceRedirect)
    {
        const auto Kind = Map.DeviceRedirect(Position);
        if ((Kind == Relay::DeviceRedirect::Walk || Kind == Relay::DeviceRedirect::Handoff) &&
            Director.CanRedispatch())
        {
            // The new placement is tried before the call reports its actual cause. Failure redirects on foot.
            const bool bHandoff = Kind == Relay::DeviceRedirect::Handoff && Map.HandoffDevice &&
                Map.HandoffDevice({Point, 0, Relay::Cause::Handoff, true, false, State.attention});
            if (const auto Call = Director.RedispatchDevice(Point, bHandoff))
            {
                if (!bHandoff && Map.WalkToDevice) Map.WalkToDevice(*Call);
                OnRedispatched.Broadcast(*Call);
                return true;
            }
        }
    }
    return Director.DeviceTrigger(Point, TCHAR_TO_UTF8(*Id));
}

bool UFrontRoomsRelayRuntimeComponent::ForceCall(FVector Position, int32 ErrorCells, Relay::Cause Cause, bool bExplicit)
{
    return MapOrigin.IsValid() && !Position.ContainsNaN() &&
        Director.ForceCall(PolicyPoint(Position), ErrorCells, Cause, bExplicit);
}

FFrontRoomsRelayNoise UFrontRoomsRelayRuntimeComponent::ReportNoise(FVector Position, Relay::NoiseKind Kind)
{
    return ReportNoise(Position, Relay::Loudness(Kind));
}

FFrontRoomsRelayNoise UFrontRoomsRelayRuntimeComponent::ReportNoise(FVector Position, float LoudnessMetres)
{
    FFrontRoomsRelayNoise Result;
    Result.Position = Position;
    if (!IsReleased() || !MapOrigin.IsValid() || !Map.IsLoaded || !Map.Passage || Position.ContainsNaN()
        || !FMath::IsFinite(LoudnessMetres)) return Result;

    Relay::HearingContext Input;
    Input.sourceCell = Grid(CellOf(Position));
    Input.listener = Grid(CellOf(RigFrame.Feet));
    Input.loudness = LoudnessMetres;
    Input.hearing = Director.Numbers().At(Director.Read().tier).hearing;
    Input.released = true;
    Input.lockingOn = RigFrame.bLockingOn;
    Input.chasing = RigFrame.State == EFrontRoomsRelayRigState::Chase;
    Input.seesPlayer = Input.chasing && Sight.bRelaySeesPlayer && RelaySeesPlayer();
    Input.breaking = RigFrame.State == EFrontRoomsRelayRigState::BreakDoor;
    Input.withdrawing = RigFrame.State == EFrontRoomsRelayRigState::Withdraw;
    Input.fading = RigFrame.bFading;
    Input.cautiousLookUsed = RigFrame.bCautiousLookUsed;

    const FIntPoint Source = Point(Input.sourceCell);
    const TOptional<FFrontRoomsRelayExitLine> Exit = Map.ExitLine ? Map.ExitLine(Source) : TOptional<FFrontRoomsRelayExitLine>{};
    if (Exit)
    {
        const FVector IntoStair = Exit->IntoStair.GetSafeNormal2D();
        if (IntoStair.IsNearlyZero() || IntoStair.ContainsNaN() || Exit->Threshold.ContainsNaN()) return Result;
        Input.exitFront = Grid(Exit->ApproachCell);
        Input.metresIntoExit = static_cast<float>(FVector::DotProduct(Position - Exit->Threshold, IntoStair) / CmPerMetre);
    }
    else if (Map.IsLoaded(Source))
    {
        double BestDistanceSquared = TNumericLimits<double>::Max();
        for (const FIntPoint Step : Neighbors)
        {
            const FIntPoint Other = Source + Step;
            if (!Map.IsLoaded(Other)) continue;
            const auto Edge = Map.Passage(Source, Other).kind;
            if (Edge != EdgeKind::Door && Edge != EdgeKind::Window) continue;
            const double DistanceSquared = FVector::DistSquaredXY(CrossingPoint(Source, Other), Position);
            if (DistanceSquared >= BestDistanceSquared) continue;
            BestDistanceSquared = DistanceSquared;
            Input.otherSideOfOpening = Grid(Other);
        }
        if (Input.otherSideOfOpening)
            Input.metresFromOpening = static_cast<float>(FMath::Sqrt(BestDistanceSquared) / CmPerMetre);
    }

    Result.Hearing = Relay::MeasureHearing(Input, SourceField,
        [this](GridCoord Cell) { return Map.IsLoaded(Point(Cell)); },
        [this](GridCoord A, GridCoord B) { return Map.Passage(Point(A), Point(B)); });
    if (Result.Hearing.result == Relay::Hearing::Heard)
    {
        Result.bDeferDuringBreak = Input.breaking;
        OnNoiseHeard.Broadcast(Result);
    }
    OnNoiseReported.Broadcast(Result);
    return Result;
}

bool UFrontRoomsRelayRuntimeComponent::IsReleased() const
{
    return Rig.IsValid() && Released(RigFrame.State);
}

TOptional<FVector> UFrontRoomsRelayRuntimeComponent::WorldPoint(Relay::Point Estimate) const
{
    if (!MapOrigin.IsValid()) return {};
    const FVector Local(Estimate.z * CmPerMetre, Estimate.x * CmPerMetre, Estimate.y * CmPerMetre);
    if (Local.ContainsNaN()) return {};
    return MapOrigin->GetActorTransform().TransformPosition(Local);
}

void UFrontRoomsRelayRuntimeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Park();
    Map = {};
    MapOrigin.Reset();
    Super::EndPlay(EndPlayReason);
}

FIntPoint UFrontRoomsRelayRuntimeComponent::CellOf(FVector Position) const
{
    const FVector Local = MapOrigin->GetActorTransform().InverseTransformPosition(Position);
    return {FMath::FloorToInt32(Local.Y / CellCm), FMath::FloorToInt32(Local.X / CellCm)};
}

Relay::Point UFrontRoomsRelayRuntimeComponent::PolicyPoint(FVector Position) const
{
    const FVector LocalMetres = MapOrigin->GetActorTransform().InverseTransformPosition(Position) / CmPerMetre;
    return {static_cast<float>(LocalMetres.Y), static_cast<float>(LocalMetres.Z), static_cast<float>(LocalMetres.X)};
}

FVector UFrontRoomsRelayRuntimeComponent::CrossingPoint(FIntPoint A, FIntPoint B) const
{
    if (Map.CrossingPoint) return Map.CrossingPoint(A, B);
    const FVector Local((static_cast<double>(A.Y) + B.Y + 1.0) * (CellCm * .5),
        (static_cast<double>(A.X) + B.X + 1.0) * (CellCm * .5), 0.0);
    return MapOrigin->GetActorTransform().TransformPosition(Local);
}

void UFrontRoomsRelayRuntimeComponent::ReleaseRig()
{
    AActor* Actor = Rig.Get();
    Rig.Reset();
    RigFrame = {};
    bBoundRig = false;
    Pace.EndVisit();
    EncounterTiming = {};
    Sight = {};
    PlayerSightTime = 0.f;
    if (Actor)
    {
        Actor->SetActorHiddenInGame(true);
        Actor->SetActorEnableCollision(false);
        OnRigParked.Broadcast(Actor);
    }
}

void UFrontRoomsRelayRuntimeComponent::UpdateRigVisibility()
{
    if (AActor* Actor = Rig.Get())
    {
        const bool bReleased = IsReleased();
        Actor->SetActorHiddenInGame(!bReleased);
        Actor->SetActorEnableCollision(bReleased && RigFrame.bEnableBodyCollision);
    }
}

bool UFrontRoomsRelayRuntimeComponent::RelaySeesPlayer() const
{
    if (!IsReleased() || !PlayerFrame.Actor.IsValid() || PlayerFrame.bInSanctuary || CalmRangeCm <= 0.f
        || PlayerFrame.Eye.ContainsNaN()) return false;
    const bool bChase = RigFrame.State == EFrontRoomsRelayRigState::Chase;
    const FVector Eye = RigFrame.Feet + FVector::UpVector * EyeHeightCm;
    const FVector To = PlayerFrame.Eye - Eye;
    const double Range = bChase ? ChaseSightCm : Pace.ReadRules().encounterPace ?
        FMath::Max(double(CalmRangeCm), Pace.ReadRules().CalmSightMetres() * CmPerMetre) : CalmRangeCm;
    if (To.SizeSquared() > FMath::Square(Range)) return false;

    const double FlatLengthSquared = To.SizeSquared2D();
    const FVector Heading = (bChase ? RigFrame.BodyForward : RigFrame.HeadForward).GetSafeNormal2D();
    if (FlatLengthSquared > .01 && !Heading.IsNearlyZero() &&
        FVector::DotProduct(Heading, To) / FMath::Sqrt(FlatLengthSquared) < FMath::Cos(FMath::DegreesToRadians(bChase ? 110.0 : 60.0)))
        return false;
    if (!bChase && FMath::Abs(FMath::Atan2(To.Z, FMath::Sqrt(FlatLengthSquared))) > FMath::DegreesToRadians(40.0))
        return false;
    if (!IsClearSight(Eye, PlayerFrame.Eye, false)) return false;
    return !Map.RelaySightBlockedByLeaf || !Map.RelaySightBlockedByLeaf(Eye, PlayerFrame.Eye);
}

bool UFrontRoomsRelayRuntimeComponent::PlayerSeesRelay() const
{
    if (!IsReleased() || !PlayerFrame.Actor.IsValid() || !FMath::IsFinite(PlayerFrame.ReferenceFarCm) || PlayerFrame.ReferenceFarCm <= ReferenceNearCm
        || PlayerFrame.Eye.ContainsNaN() || PlayerFrame.Forward.ContainsNaN())
        return false;
    const FVector Forward = PlayerFrame.Forward.SizeSquared2D() > 1e-8 ? PlayerFrame.Forward : FVector::ForwardVector;
    const FMatrix View = FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector);
    const auto InFrustum = [&](FVector WorldPoint)
    {
        const FVector Local = View.InverseTransformVector(WorldPoint - PlayerFrame.Eye);
        if (Local.X <= ReferenceNearCm || Local.X > PlayerFrame.ReferenceFarCm) return false;
        const double HalfHeight = FMath::Tan(FMath::DegreesToRadians(38.0)) * Local.X;
        return FMath::Abs(Local.Z) <= HalfHeight && FMath::Abs(Local.Y) <= HalfHeight * (16.0 / 9.0);
    };
    const auto See = [&](FVector WorldPoint)
    {
        if (IsClearSight(PlayerFrame.Eye, WorldPoint, true)) return true;
        return PlayerFrame.PeekEye && !PlayerFrame.PeekEye->ContainsNaN()
            && FVector::DistSquared(*PlayerFrame.PeekEye, PlayerFrame.Eye) < FMath::Square(200.0)
            && IsClearSight(*PlayerFrame.PeekEye, WorldPoint, true);
    };
    const FVector Low = RigFrame.Feet + FVector::UpVector * EyeHeightCm;
    const FVector High = RigFrame.Feet + FVector::UpVector * RelayHighPointCm;
    return InFrustum(Low) && InFrustum(High) && See(Low) && See(High);
}

bool UFrontRoomsRelayRuntimeComponent::IsClearSight(FVector Start, FVector Target, bool bPlayerViewer) const
{
    UWorld* World = GetWorld();
    if (!World) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelaySight), false);
    IgnoreActorTree(Query, PlayerFrame.Actor.Get());
    IgnoreActorTree(Query, Rig.Get());

    int32 Lites = 0;
    for (int32 QueryCount = 0; QueryCount < 24; ++QueryCount)
    {
        const FVector Travel = Target - Start;
        if (Travel.SizeSquared() < 1.0) return true;

        FHitResult Hit;
        if (!World->LineTraceSingleByChannel(Hit, Start, Target, SightChannel, Query)) return true;
        if (Hit.GetComponent() && Map.IsNonPhysicalCollider && Map.IsNonPhysicalCollider(Hit))
        {
            Query.AddIgnoredComponent(Hit.GetComponent());
            continue;
        }
        if (!bPlayerViewer || Lites == MaxPassedLites || !Map.IsPlayerSightLite || !Map.IsPlayerSightLite(Hit))
            return false;

        ++Lites;
        Start = Hit.ImpactPoint + Travel.GetSafeNormal() * 6.0;
    }
    return false;
}

void UFrontRoomsRelayRuntimeComponent::RefreshPlayerSight()
{
    Sight.bPlayerSeesRelay = PlayerSeesRelay();
    Sight.bRelayLit = false;
    if (!MapOrigin.IsValid() || !Map.LampLevel || !PlayerFrame.Actor.IsValid() || PlayerFrame.Feet.ContainsNaN() ||
        FVector::DistSquaredXY(PlayerFrame.Feet, RigFrame.Feet) > FMath::Square(RelayLitDistanceCm)) return;

    const FIntPoint Cell = CellOf(RigFrame.Feet);
    float Nearby = 0.f;
    for (const FIntPoint Step : Neighbors) Nearby += FMath::Max(0.f, Map.LampLevel(Cell + Step));
    const float W = FMath::Min(1.f, FMath::Max(0.f, Map.LampLevel(Cell)) + .02f * Nearby);
    Sight.bRelayLit = W >= RelayLitLevel;
}
