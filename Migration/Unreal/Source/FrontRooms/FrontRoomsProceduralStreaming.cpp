#include "FrontRoomsProceduralStreaming.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralOpening.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"

namespace
{
    using frontrooms::migration::ChunkSnapshot;
    using frontrooms::migration::MapConstants;

    constexpr double ChunkCm = MapConstants::ChunkSizeMeters * 100.;
    constexpr double WalkBudget = .0035;    // the same as Unity's FrontRoomsMapWorld.PlaySteps
    constexpr double TitleBudget = .006;    // the title waits for these rooms
    constexpr double FloorBudget = .008;    // nobody sees the next floor being built
    constexpr double FloorMost = .012;      // but steps, lamps and the view would still show a long frame
    constexpr double FrameMin = 1. / 240., FrameMax = 1. / 15.;
    constexpr double WalkSpeed = 320., TopSpeed = 800.;
    constexpr double TouchCm = 400.;        // farther than anybody gets in one frame

    // East and north in centimetres of the map.
    FBox2D AreaOf(FIntPoint Coord)
    {
        const FVector2D Corner(Coord.X * ChunkCm, Coord.Y * ChunkCm);
        return FBox2D(Corner, Corner + FVector2D(ChunkCm, ChunkCm));
    }

    FVector2D PlaceOf(const AActor& Map, FVector WorldLocation)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(WorldLocation);
        return FVector2D(Local.Y, Local.X);
    }

    double DistanceTo(FIntPoint Coord, FVector2D Place)
    {
        return FMath::Sqrt(AreaOf(Coord).ComputeSquaredDistanceToPoint(Place));
    }

    double FrameSeconds()
    {
        return FMath::Clamp(FApp::GetDeltaTime(), FrameMin, FrameMax);
    }
}

AFrontRoomsProceduralWorld::FStreamQueue& AFrontRoomsProceduralWorld::StreamQueue()
{
    if (!Stream) Stream = MakeShared<FStreamQueue>(*this);
    return *Stream;
}

bool AFrontRoomsProceduralWorld::HoldsChunk(FIntPoint Coord) const
{
    return Chunks.Contains(Coord) || (Stream && Stream->IsWaiting(Coord));
}

AFrontRoomsProceduralWorld::FStreamQueue::FGenerator& AFrontRoomsProceduralWorld::FStreamQueue::Generator()
{
    // What it remembers only ever grows, so start afresh now and then. That changes no result.
    constexpr int32 PlansPerGenerator = 2000;
    if (!Rules || RulesSeed != Map.LoadedSeed || bRulesAuthored != Map.bLoadedAuthoredModules ||
        RulesCatalog != Map.ModuleCatalog || PlansWithRules >= PlansPerGenerator)
    {
        RulesSeed = Map.LoadedSeed;
        bRulesAuthored = Map.bLoadedAuthoredModules;
        RulesCatalog = Map.ModuleCatalog;
        PlansWithRules = 0;
        if (bRulesAuthored) Rules = MakeShared<FGenerator>(RulesCatalog->Settings(RulesSeed), RulesCatalog->Modules);
        else Rules = MakeShared<FGenerator>(RulesSeed);
    }
    if (const auto* Carve = Map.Opening ? Map.Opening->ActiveCarve() : nullptr) Carve->InstallBorders(*Rules);
    else Rules->SetBorderOverrides({});
    Rules->SetRunBorderOverrides({});
    Map.InstallRunBorders(*Rules);
    return *Rules;
}

int32 AFrontRoomsProceduralWorld::FStreamQueue::FindWaiting(FIntPoint Coord) const
{
    return Waiting.IndexOfByPredicate([Coord](const auto& Chunk) { return Chunk->Coord == Coord; });
}

const ChunkSnapshot* AFrontRoomsProceduralWorld::FStreamQueue::FindPlan(FIntPoint Coord) const
{
    const int32 Index = FindWaiting(Coord);
    return Index == INDEX_NONE ? nullptr : Waiting[Index]->Shell.Snapshot.Get();
}

bool AFrontRoomsProceduralWorld::FStreamQueue::IsWanted(FIntPoint Coord) const
{
    const FIntPoint Away = Coord - Map.ActiveChunk;
    return FMath::Max(FMath::Abs(Away.X), FMath::Abs(Away.Y)) <= Map.LoadedRadius;
}

TArray<FIntPoint> AFrontRoomsProceduralWorld::FStreamQueue::ListMissing() const
{
    // The order of RefreshStream: nearest ring first.
    TArray<FIntPoint> Missing;
    for (int32 Ring = 0; Ring <= Map.LoadedRadius; ++Ring)
        for (int32 North = -Ring; North <= Ring; ++North)
            for (int32 East = -Ring; East <= Ring; ++East)
            {
                if (FMath::Max(FMath::Abs(East), FMath::Abs(North)) != Ring) continue;
                const FIntPoint Coord = Map.ActiveChunk + FIntPoint(East, North);
                if (!Map.HoldsChunk(Coord)) Missing.Add(Coord);
            }
    return Missing;
}

double AFrontRoomsProceduralWorld::FStreamQueue::Now() const
{
    return Map.GetWorld()->GetTimeSeconds();    // stands still while the game is paused
}

void AFrontRoomsProceduralWorld::FStreamQueue::Follow(FVector WorldLocation, double Start)
{
    FR_STREAM_TIMER(StreamFollow);
    const FVector2D NewPlace = PlaceOf(Map, WorldLocation);
    const double Moved = FMath::Min(FVector2D::Distance(NewPlace, Place) / FrameSeconds(), TopSpeed);
    Speed = FMath::Max(Moved, FMath::Lerp(Speed, Moved, .1));   // picks up at once and forgets slowly
    Place = NewPlace;

    for (int32 Index = Waiting.Num(); Index-- > 0;)
        if (!IsWanted(Waiting[Index]->Coord)) Drop(Index);
    const TArray<FIntPoint> Missing = ListMissing();
    int32 Planned = 0;
    while (Planned < Missing.Num() && (Planned == 0 || (FloorTier && FPlatformTime::Seconds() < Start + FloorBudget)))
        Plan(Missing[Planned++]);

    const double Deadline = Start + ReadBudget(Missing.Num() - Planned);
    Clock.Deadline = Deadline;
    Harden();
    if (FloorTier) TakeDown(false); // the old floor makes room first
    // A chunk that the player could see or reach is put up in one go. That takes no longer than building it at once.
    if (Waiting.ContainsByPredicate([this](const auto& Chunk) { return !Chunk->Work.IsDone() && IsNeededNow(*Chunk); }))
        Clock.Deadline = MAX_dbl;
    int32 Standing = 0;
    bool bWorked = false;   // at least one step a frame, however little time there is
    while (Standing < Waiting.Num())
    {
        auto& Chunk = *Waiting[Standing];
        if (!Chunk.Work.IsDone())
        {
            if (bWorked && Clock.IsOver()) break;
            PutUp(Chunk);
            bWorked = true;
            Clock.Deadline = Deadline;
            if (!Chunk.Work.IsDone()) break;
        }
        if (Chunk.bFailed)
        {
            Drop(Standing);
            break;
        }
        ++Standing;
    }

    const int32 Side = 2 * Map.LoadedRadius + 1;
    bSettled = Planned == Missing.Num() && Standing == Waiting.Num();
    if (bSettled ? Standing > 0 || Map.Chunks.Num() > Side * Side
        : MakeArrayView(Waiting.GetData(), Standing).ContainsByPredicate([this](const auto& Chunk) { return IsNeededNow(*Chunk); }))
        Join(Standing, WorldLocation);
    else if (!Map.Chunks.IsEmpty() && Map.NeedsLighting(WorldLocation)) Map.RefreshLighting(WorldLocation);
    if (bSettled) FloorTier.Reset();

    Clock.Deadline = Deadline;
    TakeDown(!bWorked);
    Clock.Deadline = MAX_dbl;
}

void AFrontRoomsProceduralWorld::FStreamQueue::Plan(FIntPoint Coord)
{
    FR_STREAM_TIMER(PlanChunk);
    auto& Chunk = *Waiting.Add_GetRef(MakeUnique<FFrontRoomsStreamedChunk>(Coord));
    Generator();
    Chunk.Rules = Rules;
    ++PlansWithRules;
    Chunk.LiveTier = FloorTier ? *FloorTier : Map.GetLiveTier();
    Chunk.bAhead = true;
    Chunk.Work = Map.BuildChunkInSteps(Chunk, *Rules, Clock);
    Chunk.Work.Advance();   // up to the point where everything in it is decided
}

void AFrontRoomsProceduralWorld::FStreamQueue::Drop(int32 Index)
{
    const auto Chunk = MoveTemp(Waiting[Index]);
    Waiting.RemoveAt(Index);
    Chunk->Work = {};
    Map.RecordLostChunk(Chunk->Coord, nullptr, false);  // its content was decided, so its 30 s begin like those of one that stood
    for (const auto& Edge : Chunk->Shell.DoorEdges)
        if (auto* Door = TakeDoor(Edge)) Door->Destroy();
    for (const auto& Edge : Chunk->Shell.WindowEdges)
        if (auto* Window = TakeWindow(Edge)) Window->Destroy();
    Discard(Chunk->Coord, MoveTemp(Chunk->Shell));
}

/** Goes on with the chunk while there is time, but at least by one step. */
void AFrontRoomsProceduralWorld::FStreamQueue::PutUp(FFrontRoomsStreamedChunk& Chunk)
{
    if (Chunk.Seconds == 0.)
        for (int32 Index = Leaving.Num(); Index-- > 0;)
        {
            if (Leaving[Index]->Coord != Chunk.Coord) continue;
            // Its last visit is still being taken down.
            FR_STREAM_TIMER(RemoveChunk);
            while (!Leaving[Index]->Work.Advance()) {}
            Leaving.RemoveAt(Index);
        }
    FR_STREAM_TIMER(BuildChunk);
    const double Start = FPlatformTime::Seconds();
    while (!Chunk.Work.Advance() && !Clock.IsOver()) {}
    Chunk.Seconds += FPlatformTime::Seconds() - Start;
    if (Chunk.Work.IsDone()) ChunkSeconds += .25 * (Chunk.Seconds - ChunkSeconds);
}

int32 AFrontRoomsProceduralWorld::FStreamQueue::RemoveLeft()
{
    TArray<FIntPoint> Retired;
    for (const auto& Entry : Map.Chunks)
        if (!IsWanted(Entry.Key)) Retired.Add(Entry.Key);
    for (const FIntPoint& Coord : Retired) Map.RemoveChunk(Coord);
    return Retired.Num();
}

void AFrontRoomsProceduralWorld::FStreamQueue::LetGo()
{
    // Such rooms only stand while the map follows the player, so its tick will take them down bit by bit.
    const TGuardValue<bool> InTick(bInTick, true);
    if (RemoveLeft() > 0) Map.RefreshAround(Generator(), Map.LastFocus);
}

void AFrontRoomsProceduralWorld::FStreamQueue::Join(int32 Count, FVector WorldLocation)
{
    FR_STREAM_TIMER(StreamJoin);
    const int32 Retired = RemoveLeft();
    for (int32 Index = 0; Index < Count; ++Index) Map.JoinChunk(*Waiting[Index]);
    Waiting.RemoveAt(0, Count);
    Map.RefreshAround(Generator(), WorldLocation);
    if (Waiting.IsEmpty()) DropDoorsAhead();
    UE_LOG(LogTemp, Display, TEXT("FrontRooms procedural preview: seed %d revision %d tier %d, chunk %s, %d active (%d loaded, %d retired)"),
        Map.LoadedSeed, Map.LoadedRevision, Map.LoadedTier, *Map.ActiveChunk.ToString(), Map.Chunks.Num(), Count, Retired);
}

void AFrontRoomsProceduralWorld::FStreamQueue::Finish(FVector WorldLocation)
{
    if (IsIdle()) return;
    FR_STREAM_TIMER(StreamFinish);
    Clock.Deadline = MAX_dbl;
    Harden();
    TakeDown(false);
    for (int32 Index = 0; Index < Waiting.Num();)
    {
        if (!Waiting[Index]->Work.IsDone()) PutUp(*Waiting[Index]);
        if (Waiting[Index]->bFailed) Drop(Index);
        else ++Index;
    }
    if (!Waiting.IsEmpty()) Join(Waiting.Num(), WorldLocation);
    TakeDown(false);
    FloorTier.Reset();
    bSettled = true;
}

void AFrontRoomsProceduralWorld::FStreamQueue::Clear()
{
    while (!Waiting.IsEmpty()) Drop(Waiting.Num() - 1);
    DropDoorsAhead();
    Hollow.Reset();
    FloorTier.Reset();
    bSettled = true;
    if (bInTick) return;
    Clock.Deadline = MAX_dbl;
    TakeDown(false);
}

void AFrontRoomsProceduralWorld::FStreamQueue::StartFloor()
{
    FloorTier = Map.GetLiveTier();
    FloorDue = Now() + 1.5;     // walking down the stair takes two to three seconds
    FloorLimit = MAX_dbl;
    bSettled = false;
}

void AFrontRoomsProceduralWorld::FStreamQueue::HurryFloor()
{
    if (!FloorTier) return;
    // The far door waits for the floor, but for three seconds at most. Half a second is hardly noticed.
    FloorDue = FMath::Min(FloorDue, Now() + .5);
    FloorLimit = FMath::Min(FloorLimit, Now() + 2.5);
}

void AFrontRoomsProceduralWorld::FStreamQueue::Discard(FIntPoint Coord, FFrontRoomsProceduralChunkShell&& Shell)
{
    auto Remains = MakeUnique<FRemains>();
    Remains->Coord = Coord;
    Remains->Shell = MoveTemp(Shell);
    Remains->Work = Map.TakeDownChunk(Remains->Shell, Clock);
    if (!bInTick)
    {
        const TGuardValue<double> Whole(Clock.Deadline, MAX_dbl);
        while (!Remains->Work.Advance()) {}
        return;
    }
    // Lamps and outlets near the player go now. They come first in the work.
    if (DistanceTo(Coord, PlaceOf(Map, Map.LastFocus)) < ChunkCm)
    {
        const TGuardValue<double> Brief(Clock.Deadline, 0.);
        Remains->Work.Advance();
    }
    Leaving.Add(MoveTemp(Remains));
}

void AFrontRoomsProceduralWorld::FStreamQueue::Discard(const FFrontRoomsDoorEdgeKey& Edge, AActor& DoorOrWindow)
{
    constexpr double ReachCm = 1000.;
    if (!bInTick || FVector::DistSquaredXY(DoorOrWindow.GetActorLocation(), Map.LastFocus) < FMath::Square(ReachCm))
    {
        DoorOrWindow.Destroy();
        return;
    }
    DoorOrWindow.SetActorTickEnabled(false);
    LeavingActors.Add({Edge, &DoorOrWindow});
}

void AFrontRoomsProceduralWorld::FStreamQueue::MakeRoomFor(const FFrontRoomsDoorEdgeKey& Edge)
{
    for (int32 Index = LeavingActors.Num(); Index-- > 0;)
    {
        if (LeavingActors[Index].Edge != Edge) continue;
        if (auto* Actor = LeavingActors[Index].Actor.Get()) Actor->Destroy();
        LeavingActors.RemoveAtSwap(Index);
    }
}

void AFrontRoomsProceduralWorld::FStreamQueue::TakeDown(bool bAtLeastOnce)
{
    for (; bAtLeastOnce || !Clock.IsOver(); bAtLeastOnce = false)
    {
        if (!Leaving.IsEmpty())
        {
            FR_STREAM_TIMER(RemoveChunk);
            if (Leaving[0]->Work.Advance()) Leaving.RemoveAt(0);
        }
        else if (!LeavingActors.IsEmpty())
        {
            FR_STREAM_TIMER(RemoveDoor);
            if (auto* Actor = LeavingActors.Pop().Actor.Get()) Actor->Destroy();
        }
        else return;
    }
}

/** Collision for what was put up behind the title, nearest first. What the player could touch next has it in the first frame. */
void AFrontRoomsProceduralWorld::FStreamQueue::Harden()
{
    if (Map.bPreparingTitleSlot || Hollow.IsEmpty()) return;
    FR_STREAM_TIMER(HardenShell);
    Hollow.Sort([this](const auto& A, const auto& B) { return DistanceTo(A.Key, Place) > DistanceTo(B.Key, Place); });
    do
    {
        const auto Next = Hollow.Pop();
        const auto* Chunk = Map.Chunks.Find(Next.Key);
        auto* Part = Next.Value.Get();
        if (!Chunk || !Part) continue;
        // An outer wall is gone while there is a chunk behind it.
        const bool bGone = !Part->IsVisible() && (Chunk->WestPerimeter.Contains(Part) || Chunk->SouthPerimeter.Contains(Part));
        if (!bGone) Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    }
    while (!Hollow.IsEmpty() && (!Clock.IsOver() || DistanceTo(Hollow.Last().Key, Place) < TouchCm));
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::FStreamQueue::TakeDoor(const FFrontRoomsDoorEdgeKey& Edge)
{
    TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
    DoorsAhead.RemoveAndCopyValue(Edge, Door);
    return Door.Get();
}

AFrontRoomsStreamedWindow* AFrontRoomsProceduralWorld::FStreamQueue::TakeWindow(const FFrontRoomsDoorEdgeKey& Edge)
{
    TWeakObjectPtr<AFrontRoomsStreamedWindow> Window;
    WindowsAhead.RemoveAndCopyValue(Edge, Window);
    return Window.Get();
}

void AFrontRoomsProceduralWorld::FStreamQueue::DropDoorsAhead()
{
    for (const auto& Entry : DoorsAhead)
        if (auto* Door = Entry.Value.Get()) Door->Destroy();
    for (const auto& Entry : WindowsAhead)
        if (auto* Window = Entry.Value.Get()) Window->Destroy();
    DoorsAhead.Reset();
    WindowsAhead.Reset();
}

/** How long this frame may work on rooms. */
double AFrontRoomsProceduralWorld::FStreamQueue::ReadBudget(int32 Unplanned) const
{
    if (FixedBudget) return *FixedBudget;
    if (Map.bPreparingTitleSlot) return TitleBudget;
    double Work = Unplanned * ChunkSeconds;
    double Left = MAX_dbl;
    for (const auto& Chunk : Waiting)
    {
        if (Chunk->Work.IsDone()) continue;
        Work += FMath::Max(ChunkSeconds - Chunk->Seconds, .1 * ChunkSeconds);
        Left = FMath::Min(Left, NeededWithin(Chunk->Coord));
    }
    if (FloorTier)
    {
        Work += .3 * ChunkSeconds * Leaving.Num();
        Left = FloorDue - Now();
    }
    constexpr double Reserve = 1.25;
    const double Frame = FrameSeconds();
    const double Needed = Reserve * Work * Frame / FMath::Max(Left, Frame);
    if (!FloorTier) return FMath::Max(WalkBudget, Needed);
    // A late floor takes more frames, not longer ones, until the far door is about to open whatever stands behind it.
    return Now() < FloorLimit ? FMath::Clamp(Needed, FloorBudget, FloorMost) : MAX_dbl;
}

bool AFrontRoomsProceduralWorld::FStreamQueue::IsNeededNow(const FFrontRoomsStreamedChunk& Chunk) const
{
    return !FloorTier && !Map.bPreparingTitleSlot && !FixedBudget && NeededWithin(Chunk.Coord) <= 0.;
}

/** Seconds until the player could see or reach the chunk. */
double AFrontRoomsProceduralWorld::FStreamQueue::NeededWithin(FIntPoint Coord) const
{
    // In the open the Relay sees as far as this too.
    const double Sight = Map.LoadedRadius * ChunkCm - 200.;
    const double Limit = IsInView(AreaOf(Coord)) ? FMath::Max(Sight, ChunkCm) : ChunkCm;
    return (DistanceTo(Coord, Place) - Limit) / FMath::Max(Speed, WalkSpeed);
}

bool AFrontRoomsProceduralWorld::FStreamQueue::IsInView(const FBox2D& Area) const
{
    const auto* Controller = Map.GetWorld()->GetFirstPlayerController();
    const auto* Camera = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
    if (!Camera) return true;
    const FMinimalViewInfo& View = Camera->GetCameraCacheView();
    const FVector Ahead = Map.GetActorTransform().InverseTransformVectorNoScale(View.Rotation.Vector());
    const FVector2D Eye = PlaceOf(Map, View.Location), Forward = FVector2D(Ahead.Y, Ahead.X).GetSafeNormal();
    // Unity grows the chunk by 3 m. Up and down do not count, so looking at the floor changes nothing.
    constexpr double Step = 300.;
    const FBox2D Grown = Area.ExpandBy(Step);
    if (Forward.IsZero() || Grown.IsInside(Eye)) return true;
    const double Widest = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(View.FOV * .5 + 5., 45., 85.)));
    const auto Sees = [&](double East, double North)
    {
        return FVector2D::DotProduct((FVector2D(East, North) - Eye).GetSafeNormal(), Forward) >= Widest;
    };
    for (double Along = 0.; Along <= Grown.GetSize().X; Along += Step)
        if (Sees(Grown.Min.X + Along, Grown.Min.Y) || Sees(Grown.Min.X + Along, Grown.Max.Y) ||
            Sees(Grown.Min.X, Grown.Min.Y + Along) || Sees(Grown.Max.X, Grown.Min.Y + Along)) return true;
    return false;
}
