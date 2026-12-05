#include "FrontRoomsProceduralWorld.h"

#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsLostHelpComponent.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationTv.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include <cmath>
#include <limits>

namespace
{
    using namespace frontrooms::migration;
    constexpr float CellCm = MapConstants::CellSizeMeters * 100.f;
    constexpr float Infinity = std::numeric_limits<float>::infinity();
    constexpr float Diagonal = MapConstants::CellSizeMeters * 1.41421356237f;
    constexpr float Cap = 150.f;
    constexpr float AjarOpeningCost = 4.f;
    constexpr float ShutOpeningCost = 9.f;
    const FIntPoint Dirs[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

    FIntPoint At(GridCoord Cell) { return {Cell.x, Cell.y}; }
    GridCoord At(FIntPoint Cell) { return {Cell.X, Cell.Y}; }

    FIntPoint CellOf(FVector Local)
    {
        return {FMath::FloorToInt32(Local.Y / CellCm), FMath::FloorToInt32(Local.X / CellCm)};
    }

    FFrontRoomsDoorEdgeKey EdgeKey(FIntPoint A, FIntPoint B)
    {
        if (A.X > B.X || A.Y > B.Y) Swap(A, B);
        return {A, A.X == B.X};
    }

    int32 RoomIndex(const ChunkSnapshot& Chunk, FIntPoint Cell)
    {
        const auto Origin = MapGenerator::Cell(Chunk.coord, 0, 0);
        for (int32 R = static_cast<int32>(Chunk.rooms.size()) - 1; R >= 0; --R)
            if (Chunk.rooms[R].Contains(Cell.X - Origin.x, Cell.Y - Origin.y)) return R;
        return INDEX_NONE;
    }

    float Straight(FIntPoint A, FIntPoint B)
    {
        const auto Delta = A - B;
        return MapConstants::CellSizeMeters * FMath::Sqrt(float(Delta.X) * Delta.X + float(Delta.Y) * Delta.Y);
    }
}

struct AFrontRoomsProceduralWorld::FRuntimeLostHelp final : LostSheetMap
{
    struct FEntry
    {
        FIntPoint Cell;
        float Distance = Infinity;
        float Metres = Infinity;
        float Walked = 0.f;
        int32 Region = 0;
        int32 Direction = INDEX_NONE;
        bool bFrontierSeed = false;
    };

    struct FHeapEntry
    {
        float Distance;
        int32 Slot;
    };

    AFrontRoomsProceduralWorld& World;
    TArray<FEntry> Field;
    TMap<FIntPoint, int32> Slots;
    TMap<FIntPoint, int32> Directions;
    TOptional<LostGoal> Goal;
    TWeakObjectPtr<UFrontRoomsStationTvComponent> LastBeaconTv;
    uint64 FieldStamp = 0;
    uint64 LayoutStamp = 1;
    int32 Floor = 0;
    int32 FloorSeed = 0;
    PlanningChunkRecords Records;
    PlanningChunks RetiredPressure;
    struct FHeldLamp { int32 Revision; ModuleLamp Mode; };
    TMap<FIntPoint, FHeldLamp> HeldBands;

    explicit FRuntimeLostHelp(AFrontRoomsProceduralWorld& InWorld) : World(InWorld) {}

    bool Reserved(GridCoord Cell) const
    {
        if (!World.Opening) return false;
        if (World.Opening->Reservation.IsReserved(Cell)) return true;
        return World.Opening->InFirstFloorStartStrip(Cell);
    }

    bool IsBuilt(GridCoord Cell) const override { return !Reserved(Cell) && World.LoadedChunkSnapshot(At(Cell)); }

    EdgeKind Edge(GridCoord A, GridCoord B) const override
    {
        return World.TryRuntimeEdge(At(A), At(B)).Get(EdgeKind::Wall);
    }

    bool Locked(FFrontRoomsDoorEdgeKey Key) const
    {
        if (const auto* Door = World.FindLoadedDoor(Key))
            return Door->IsOpeningLocked() && !Door->IsPassable() &&
                !(World.ExitInteraction->HasStairKey() && World.ExitInteraction->IsExitDoor(Key));
        return World.Reception->IsDoorLocked(Key) ||
            (World.ExitInteraction->IsDoorLocked(Key) && !World.ExitInteraction->HasStairKey());
    }

    bool Passable(GridCoord A, GridCoord B) const override
    {
        if (!World.LoadedChunkSnapshot(At(A)) || !World.LoadedChunkSnapshot(At(B))) return false;
        switch (Edge(A, B))
        {
        case EdgeKind::Open:
        case EdgeKind::Arch: return true;
        case EdgeKind::Door:
        {
            const auto Key = EdgeKey(At(A), At(B));
            return (!World.Opening || Key != World.Opening->ExitEdge) && !Locked(Key);
        }
        default: return false;
        }
    }

    bool RoomExcluded(GridCoord Cell) const override
    {
        if (Reserved(Cell)) return true;
        if (World.Opening)
        {
            const StartGroupLayout* Layout = World.Opening->Floor == 1 ? &World.Opening->Plan.layout :
                World.Opening->FloorStation ? &World.Opening->FloorStation->layout : nullptr;
            if (Layout && Layout->InStation(Cell)) return true;
        }
        const auto* Chunk = World.LoadedChunkSnapshot(At(Cell));
        if (!Chunk) return true;
        const int32 Index = RoomIndex(*Chunk, At(Cell));
        return Index >= 0 && size_t(Index) < Chunk->roomModules.size() &&
            Chunk->roomModules[Index].libraryIndex >= 0;
    }

    std::vector<GridCoord> Room(GridCoord Cell) const override
    {
        std::vector<GridCoord> Out;
        if (!IsBuilt(Cell)) return Out;
        if (const auto* Chunk = World.LoadedChunkSnapshot(At(Cell)))
        {
            const int32 Index = RoomIndex(*Chunk, At(Cell));
            if (Index != INDEX_NONE)
            {
                const auto Rect = Chunk->rooms[Index];
                const auto Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
                for (auto Y = Rect.y; Y < Rect.y + Rect.h; ++Y)
                    for (auto X = Rect.x; X < Rect.x + Rect.w; ++X)
                        if (const GridCoord C{Origin.x + X, Origin.y + Y}; IsBuilt(C)) Out.push_back(C);
                return Out;
            }
        }
        struct FRoomStep { GridCoord Cell; int32 Depth; };
        TArray<FRoomStep, TInlineAllocator<20>> Pending{{Cell, 0}};
        TSet<FIntPoint> Seen{At(Cell)};
        const FIntPoint RoomDirs[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int32 I = 0; I < Pending.Num() && Out.size() < 9; ++I)
        {
            const auto Step = Pending[I];
            Out.push_back(Step.Cell);
            if (Step.Depth >= 2) continue;
            for (const auto Offset : RoomDirs)
            {
                const auto Next = At(Step.Cell) + Offset;
                if (Seen.Contains(Next) || !IsBuilt(At(Next)) || Edge(Step.Cell, At(Next)) != EdgeKind::Open) continue;
                Seen.Add(Next);
                Pending.Add({At(Next), Step.Depth + 1});
            }
        }
        return Out;
    }

    std::optional<SheetSpan> Opening(GridCoord A, GridCoord B) const override
    {
        switch (Edge(A, B))
        {
        case EdgeKind::Door: return SheetSpan{1.f, 2.f};
        case EdgeKind::Window: return SheetSpan{.8f, 2.2f};
        case EdgeKind::Arch:
        {
            MapCarveArch Span;
            if (const auto* Carve = World.Opening ? World.Opening->ActiveCarve() : nullptr;
                !Carve || !Carve->TryArch(A, B, Span))
            {
                const auto Key = EdgeKey(At(A), At(B));
                const uint32 Hash = MapHash::Hash(World.LoadedSeed, Key.Cell.X * 2 + int32(Key.bNorth), Key.Cell.Y, 97);
                Span.width = 1.1f + .7f * MapHash::Unit(Hash);
                const float Margin = .2f + Span.width * .5f;
                const float Along = MapHash::Unit(MapHash::Hash(std::bit_cast<int32>(Hash), 3, 7, 11));
                Span.center = Margin + (MapConstants::CellSizeMeters - Margin - Margin) * Along;
            }
            return SheetSpan{Span.center - Span.width * .5f, Span.center + Span.width * .5f};
        }
        default: return std::nullopt;
        }
    }

    std::optional<SheetPoint> Crossing(GridCoord A, GridCoord B) const override
    {
        const auto Span = Opening(A, B);
        const auto Frame = lost_sheet_detail::EdgeFrame::For(A, B);
        return Frame.start + Frame.axis * (Span ? (Span->from + Span->to) * .5f : 1.5f);
    }

    bool HingeHigh(GridCoord A, GridCoord B) const override
    {
        if (!World.bBodyDoors) return false;
        const auto Key = EdgeKey(At(A), At(B));
        const bool bOdd = ((Key.Cell.X + Key.Cell.Y) & 1) != 0;
        return Key.bNorth ? !bOdd : bOdd;
    }

    bool Routed(GridCoord Cell) const override
    {
        const int32* Index = Slots.Find(At(Cell));
        return Index && (Field[*Index].Direction != INDEX_NONE || (Goal && Goal->cell == Cell));
    }

    int32 Seed() const override { return World.LoadedSeed; }

    float Metres(FIntPoint Cell) const
    {
        const int32* Index = Slots.Find(Cell);
        return Index && Field[*Index].Region != 0 ? Field[*Index].Metres : Infinity;
    }

    float Extra(FIntPoint A, FIntPoint B) const
    {
        switch (Edge(At(A), At(B)))
        {
        case EdgeKind::Open:
        case EdgeKind::Arch: return 0.f;
        case EdgeKind::Door:
        {
            const auto Key = EdgeKey(A, B);
            if (Locked(Key)) return Infinity;
            if (const auto* Door = World.FindLoadedDoor(Key))
            {
                if (Door->IsPassable()) return 0.f;
                if (Door->GetDoorOpenAngle() > .5f) return AjarOpeningCost;
            }
            return ShutOpeningCost;
        }
        default: return Infinity;
        }
    }

    float Frontier(FIntPoint A, FIntPoint B) const
    {
        if (Slots.Contains(B) || Reserved(At(B))) return Infinity;
        const EdgeKind Kind = Edge(At(A), At(B));
        if (Kind == EdgeKind::Wall || Kind == EdgeKind::Window ||
            (Kind == EdgeKind::Door && Locked(EdgeKey(A, B)))) return Infinity;
        return Straight(B, At(Goal->cell));
    }

    void Flood(int32 Region)
    {
        TArray<FHeapEntry> Heap;
        const auto Push = [&](int32 Slot, float Value)
        {
            int32 AtIndex = Heap.AddUninitialized();
            while (AtIndex > 0)
            {
                const int32 Parent = (AtIndex - 1) / 2;
                if (Heap[Parent].Distance <= Value) break;
                Heap[AtIndex] = Heap[Parent];
                AtIndex = Parent;
            }
            Heap[AtIndex] = {Value, Slot};
        };
        const auto Reach = [&](int32 Slot, float Distance, float Metres, float Walked)
        {
            auto& Entry = Field[Slot];
            if (Entry.Region != 0 || Distance >= Entry.Distance - 1.e-4f || (Region == 2 && Walked > Cap)) return;
            Entry.Distance = Distance;
            Entry.Metres = Metres;
            Entry.Walked = Walked;
            Push(Slot, Distance);
        };
        if (Region == 1)
        {
            if (const int32* Target = Slots.Find(At(Goal->cell))) Reach(*Target, 0.f, 0.f, 0.f);
        }
        else
        {
            for (int32 Slot = 0; Slot < Field.Num(); ++Slot)
            {
                auto& E = Field[Slot];
                if (E.Region) continue;
                float Remainder = Infinity;
                for (const auto Dir : Dirs)
                {
                    const float M = Frontier(E.Cell, E.Cell + Dir);
                    if (M < Remainder - .001f) Remainder = M;
                }
                if (!FMath::IsFinite(Remainder)) continue;
                E.bFrontierSeed = true;
                Reach(Slot, Remainder, Remainder, 0.f);
            }
        }
        while (!Heap.IsEmpty())
        {
            const auto Min = Heap[0];
            const auto Last = Heap.Pop(EAllowShrinking::No);
            int32 Hole = 0;
            while (Hole * 2 + 1 < Heap.Num())
            {
                int32 Child = Hole * 2 + 1;
                if (Heap.IsValidIndex(Child + 1) && Heap[Child + 1].Distance < Heap[Child].Distance) ++Child;
                if (Heap[Child].Distance >= Last.Distance) break;
                Heap[Hole] = Heap[Child];
                Hole = Child;
            }
            if (Heap.IsValidIndex(Hole)) Heap[Hole] = Last;

            auto& E = Field[Min.Slot];
            if (E.Region || Min.Distance > E.Distance) continue;
            E.Region = Region;
            auto Candidate = [&](FIntPoint Cell) -> const int32* { return Slots.Find(Cell); };
            for (const auto Dir : Dirs)
            {
                const auto N = E.Cell + Dir;
                const int32* Slot = Candidate(N);
                if (!Slot) continue;
                const float Cost = Extra(N, E.Cell);
                if (!FMath::IsFinite(Cost)) continue;
                Reach(*Slot, E.Distance + MapConstants::CellSizeMeters + Cost, E.Metres + MapConstants::CellSizeMeters,
                    E.Walked + MapConstants::CellSizeMeters + Cost);
            }
            for (const auto Pair : {FIntPoint(1, 1), FIntPoint(1, -1), FIntPoint(-1, 1), FIntPoint(-1, -1)})
            {
                const auto N = E.Cell + Pair;
                const int32* Slot = Candidate(N);
                if (!Slot) continue;
                const auto X = E.Cell + FIntPoint(Pair.X, 0);
                const auto Y = E.Cell + FIntPoint(0, Pair.Y);
                const int32* HalfX = Candidate(X);
                const int32* HalfY = Candidate(Y);
                if (!HalfX || !HalfY ||
                    (Region == 2 && (Field[*HalfX].Region == 1 || Field[*HalfY].Region == 1))) continue;
                if (Edge(At(E.Cell), At(X)) != EdgeKind::Open || Edge(At(E.Cell), At(Y)) != EdgeKind::Open ||
                    Edge(At(X), At(N)) != EdgeKind::Open || Edge(At(Y), At(N)) != EdgeKind::Open) continue;
                Reach(*Slot, E.Distance + Diagonal, E.Metres + Diagonal, E.Walked + Diagonal);
            }
        }
    }

    void RefreshRoute(TOptional<LostGoal> NewGoal)
    {
        uint64 Stamp = LayoutStamp;
        for (const auto& Item : World.LoadedDoors)
        {
            const auto* Door = Item.Value.Get();
            if (!Door) continue;
            const uint32 Live = (Door->IsPassable() ? 2u : (Door->GetDoorOpenAngle() > .5f ? 1u : 0u)) +
                (Door->IsOpeningLocked() ? 4u : 0u);
            Stamp = HashCombineFast(GetTypeHash(Stamp), HashCombineFast(GetTypeHash(Item.Key), Live));
        }
        if (FieldStamp == Stamp && Goal == NewGoal) return;
        FieldStamp = Stamp;
        Goal = NewGoal;
        Field.Reset();
        Slots.Reset();
        if (!Goal) return;
        const FIntPoint Min = World.ActiveChunk * MapConstants::ChunkCells - FIntPoint(28, 28);
        for (int32 Slot = 0; Slot < 4096; ++Slot)
        {
            const FIntPoint Cell(Min.X + (((Slot & 63) - Min.X) & 63), Min.Y + (((Slot >> 6) - Min.Y) & 63));
            if (IsBuilt(At(Cell))) Slots.Add(Cell, Field.Add({Cell}));
        }
        Flood(1);
        Flood(2);
        TMap<FIntPoint, int32> NewDirections;
        for (auto& E : Field)
        {
            if (!E.Region || At(E.Cell) == Goal->cell) continue;
            float Best = Infinity;
            int32 BestDir = INDEX_NONE;
            float Values[4];
            for (int32 D = 0; D < 4; ++D)
            {
                const auto N = E.Cell + Dirs[D];
                const int32* Slot = Slots.Find(N);
                const float V = Slot && Field[*Slot].Region == E.Region
                    ? Field[*Slot].Distance + MapConstants::CellSizeMeters + Extra(E.Cell, N)
                    : E.Region == 2 && E.bFrontierSeed ? Frontier(E.Cell, N) : Infinity;
                Values[D] = V;
                if (V < Best - .001f) { BestDir = D; Best = V; }
            }
            if (const int32* Previous = Directions.Find(E.Cell);
                Previous && BestDir != INDEX_NONE && Values[*Previous] <= Best + .001f) BestDir = *Previous;
            E.Direction = BestDir;
            if (BestDir != INDEX_NONE) NewDirections.Add(E.Cell, BestDir);
        }
        Directions = MoveTemp(NewDirections);
    }

    TArray<FIntPoint> Route(GridCoord Begin) const
    {
        TArray<FIntPoint> Cells{At(Begin)};
        TSet<FIntPoint> Seen{At(Begin)};
        while (Cells.Num() < 64)
        {
            const auto Current = Cells.Last();
            const int32* Dir = Directions.Find(Current);
            if (!Dir) break;
            const auto Next = Current + Dirs[*Dir];
            if (Seen.Contains(Next)) break;
            Seen.Add(Next);
            Cells.Add(Next);
        }
        return Cells;
    }
};

void AFrontRoomsProceduralWorld::ResetLostHelp()
{
    LostState.Reset();
    if (LostHelp) LostHelp->ResetRun();
}

int32 AFrontRoomsProceduralWorld::LostChunkRevision(FIntPoint Chunk, int32 Fallback)
{
    if (!LostState) return Fallback;
    const auto Found = LostState->Records.find(At(Chunk));
    if (Found == LostState->Records.end()) return Fallback;
    auto& Record = Found->second;
    if (Record.droppedAt && Record.Gone(GetWorld()->GetTimeSeconds(), 30.f))
    {
        ++Record.revision;
        Record.droppedAt.reset();
        LostState->RetiredPressure.erase(At(Chunk));
    }
    return FMath::Max(Fallback, Record.revision);
}

void AFrontRoomsProceduralWorld::RecordLostChunk(FIntPoint Chunk, const ChunkSnapshot* Snapshot)
{
    if (!Opening || (!bLostSheet && !bLostReplan && !Opening->Station.Television.IsValid())) return;
    if (!LostState || LostState->Floor != LoadedFloor || LostState->FloorSeed != LoadedSeed)
    {
        LostState = MakeShared<FRuntimeLostHelp>(*this);
        LostState->Floor = LoadedFloor;
        LostState->FloorSeed = LoadedSeed;
        if (LostHelp) LostHelp->ResetFloor(LoadedFloor);
    }
    auto& Record = LostState->Records[At(Chunk)];
    if (Snapshot)
    {
        Record.built = true;
        Record.revision = Snapshot->revision;
        Record.tier = Snapshot->tier;
        Record.droppedAt.reset();
    }
    else if (Record.built)
    {
        Record.built = false;
        Record.droppedAt = GetWorld()->GetTimeSeconds();
    }
    ++LostState->LayoutStamp;
}

FFrontRoomsLostHelpCallbacks AFrontRoomsProceduralWorld::LostBindings()
{
    FFrontRoomsLostHelpCallbacks Bindings;
    Bindings.Grid = LostState.Get();
    Bindings.FindChunk = [this](GridCoord Coord) -> TOptional<FFrontRoomsLostHelpChunk>
    {
        const auto* Chunk = Chunks.Find(At(Coord));
        if (!Chunk || !Chunk->Snapshot || Chunk->Components.IsEmpty()) return {};
        return FFrontRoomsLostHelpChunk{Chunk->Components[0], Chunk->Snapshot->revision, true};
    };
    Bindings.QueryPlanCell = [this](GridCoord Coord) -> TOptional<FFrontRoomsPhoneMapCell>
    {
        const auto* Snapshot = LoadedChunkSnapshot(At(Coord));
        if (!Snapshot) return {};
        auto Room = At(Coord);
        const int32 Index = RoomIndex(*Snapshot, At(Coord));
        if (Index != INDEX_NONE)
        {
            const auto Origin = MapGenerator::Cell(Snapshot->coord, 0, 0);
            Room = At(Origin) + FIntPoint(Snapshot->rooms[Index].x, Snapshot->rooms[Index].y);
        }
        return DescribePhoneMapCell(At(Coord), Room);
    };
    Bindings.RouteFrom = [this](GridCoord Coord) { return LostState ? LostState->Route(Coord) : TArray<FIntPoint>{}; };
    Bindings.ClassifyBlocker = [this](const UPrimitiveComponent& Primitive)
    {
        const AActor* Owner = Primitive.GetOwner();
        if (!Owner || Owner->IsA<APawn>()) return EFrontRoomsSheetBlocker::Ignore;
        if (Owner->IsA<AFrontRoomsStreamedWindow>()) return EFrontRoomsSheetBlocker::Glass;
        if (Owner->IsA<AFrontRoomsStreamedDoor>() || Primitive.IsA<UInstancedStaticMeshComponent>())
            return EFrontRoomsSheetBlocker::Architecture;
        return EFrontRoomsSheetBlocker::Furnishing;
    };
    Bindings.PrepareReplan = [this](GridCoord Player, int32 Count, float OldMetres)
    {
        return PrepareLostReplan(Player, Count, OldMetres);
    };
    Bindings.FinishReplan = [this](ReplanProposal& Proposal, GridCoord Player)
    {
        return FinishLostReplan(Proposal, Player);
    };
    return Bindings;
}

void AFrontRoomsProceduralWorld::TickLostHelpForPlayer(APlayerController* Player, FVector Feet, FVector Eye,
    FVector Forward, FVector Velocity, float Seconds, float RealSeconds, bool bInspecting, bool bGlass, bool bClimb)
{
    if (!Opening || !LostState || !Player) return;
    const auto& State = *Opening;
    const FIntPoint PlayerCell = CellOf(GetActorTransform().InverseTransformPosition(Feet));
    const bool bHasExit = ExitInteraction->IsActive();
    const bool bHasLiveStation = (State.Floor == 1 || State.FloorStation.has_value()) &&
        ExitInteraction->HasFloorKeyRule() && !ExitInteraction->IsStairKeyTaken();
    TOptional<LostGoal> Goal;
    if (bHasLiveStation)
    {
        const auto& Layout = State.Floor == 1 ? State.Plan.layout : State.FloorStation->layout;
        const GridCoord Beacon = State.StationBeacon.Get(Layout.e1In);
        Goal = LostGoal{Beacon, true};
    }
    else if (bHasExit)
    {
        Goal = LostGoal{State.Reservation.exit ? State.Reservation.exit->front : State.Plan.layout.front, false};
    }
    if (UFrontRoomsStationTvComponent* Tv = State.Station.Television.Get())
    {
        if (LostState->LastBeaconTv.Get() != Tv)
        {
            LostState->LastBeaconTv = Tv;
            Tv->SetArchitectureQuery([](const UPrimitiveComponent& Primitive)
            {
                const AActor* HitActor = Primitive.GetOwner();
                if (!HitActor || HitActor->IsA<APawn>()) return false;
                if (const auto* Door = Cast<AFrontRoomsStreamedDoor>(HitActor))
                    return !Door->IsLogicallyOpen();
                return HitActor->IsA<AFrontRoomsStreamedWindow>() || Primitive.IsA<UInstancedStaticMeshComponent>();
            });
        }
        const StartGroupLayout* Layout = State.Floor == 1 ? &State.Plan.layout :
            State.FloorStation ? &State.FloorStation->layout : nullptr;
        const auto ListenerCell = CellOf(GetActorTransform().InverseTransformPosition(Eye));
        const bool bInStation = Layout && Layout->InStation(At(ListenerCell));
        float Duck = 0.f;
        if (RelayLayer && RelayLayer->IsReleased() && !RelaySanctuary(PlayerCell))
        {
            const auto& Rig = RelayLayer->ReadRigFrame();
            const auto* Audio = GetWorld()->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>();
            const bool bWarned = Rig.WarnStage >= 2 || (Audio && Audio->IsWarningGroanActive());
            Duck = Rig.State == EFrontRoomsRelayRigState::Chase ? -12.f : bWarned ? -6.f : 0.f;
        }
        FFrontRoomsStationBeaconPath Path;
        const bool bRoute = ReadStationBeacon(Eye, Path);
        Tv->SetBeaconPath(bRoute ? TOptional<FFrontRoomsStationBeaconPath>(Path) : TOptional<FFrontRoomsStationBeaconPath>(), bInStation, Duck);
    }
    if (!LostHelp || (!bLostSheet && !bLostReplan)) return;
    LostState->RefreshRoute(Goal);

    FFrontRoomsLostHelpFrame Frame;
    Frame.Floor = State.Floor;
    Frame.bLostReplan = bLostReplan;
    Frame.bLostSheet = bLostSheet;
    Frame.MapTransform = GetActorTransform();
    Frame.Feet = Feet;
    Frame.Eye = Eye;
    Frame.Forward = Forward;
    Frame.Velocity = Velocity;
    Frame.Controller = Player;
    Frame.Phone = Phone;
    Frame.PlayerCell = At(PlayerCell);
    Frame.Eligibility = {State.Floor, bLostReplan, true, bHasExit, false, bUseFoiledWindows, false, false};
    if (Goal) Frame.Play.goal = *Goal;
    Frame.Play.now = GetWorld()->GetTimeSeconds();
    Frame.Play.dt = Seconds;
    Frame.Play.playing = true;
    const auto Stair = State.Transition.Phase();
    Frame.Play.sealing = (State.Floor == 1 && !IsEntranceSealed()) || Stair != StairPhase::Approaching;
    Frame.Play.inspecting = bInspecting;
    Frame.Play.glassShot = bGlass;
    Frame.Play.key = ExitInteraction->IsUnlockInProgress() || Reception->IsUnlockInProgress();
    Frame.Play.climb = bClimb;
    Frame.Play.playerBuilt = LostState->IsBuilt(Frame.PlayerCell);
    if (RelayLayer)
    {
        const auto& Threat = RelayLayer->ReadDirector();
        Frame.Play.threatened = Threat.warningFelt || Threat.stage > 0 && Threat.onMap ||
            RelayLayer->ReadSight().bRelaySeesPlayer;
    }
    Frame.RouteMetres = LostState->Metres(PlayerCell);
    Frame.ReadDeltaSeconds = RealSeconds;
    const auto Exit = State.Reservation.exit;
    Frame.ExitCell = At(Exit ? Exit->exit : State.Plan.layout.exit);
    Frame.bExitStair = Exit.has_value();
    Frame.bExitLocked = bHasExit && !ExitInteraction->IsUnlocked();
    Frame.bStationFloor = bHasLiveStation && Frame.bExitLocked;
    if (bHasLiveStation)
    {
        const auto& Layout = State.Floor == 1 ? State.Plan.layout : State.FloorStation->layout;
        Frame.StationRoom = FIntPoint(Layout.station.x, Layout.station.y);
    }
    LostHelp->TickLostHelp(Frame, LostBindings());
}

TOptional<FFrontRoomsReadableSheet> AFrontRoomsProceduralWorld::AimLostSheet(FVector Eye, FVector Forward)
{
    if (!LostHelp || !LostState || !bLostSheet) return {};
    constexpr float InspectReachCm = 160.f;
    return LostHelp->FindReadableSheet(Eye, Forward, InspectReachCm, LostBindings());
}

struct AFrontRoomsProceduralPreviewCharacter::FLostReadView
{
    FSlateBrush Paper;
    TSharedPtr<SWidget> Widget;
    float Age = 0.f;
};

bool AFrontRoomsProceduralPreviewCharacter::ShowLostSheet(AFrontRoomsProceduralWorld& Runtime,
    FVector Eye, FVector Forward)
{
    const auto Aim = Runtime.AimLostSheet(Eye, Forward);
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    auto* Help = Runtime.GetLostHelp();
    if (!Aim || !Aim->Print || !Viewport || !Help || !Help->OpenSheet(Aim->Id)) return false;
    LostRead = MakeShared<FLostReadView>();
    LostRead->Paper.DrawAs = ESlateBrushDrawType::Image;
    LostRead->Paper.SetResourceObject(Aim->Print);
    LostRead->Paper.ImageSize = FVector2f(1600.f, 900.f);
    const TWeakObjectPtr<UFrontRoomsLostHelpComponent> Reader(Help);
    LostRead->Widget = SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder).BorderBackgroundColor(FLinearColor(.004f, .004f, .004f, .94f))
        ]
        + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill).Padding(32.f, 24.f, 32.f, 66.f)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [
                SNew(SImage).Image(&LostRead->Paper)
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(24.f)
        [
            SNew(STextBlock).Text_Lambda([Reader]
            {
                const auto* Help = Reader.Get();
                return FText::FromString(Help && Help->PhoneOffered()
                    ? TEXT("E  ·  CLOSE       PHONE  ·  MAP") : TEXT("E  ·  CLOSE"));
            })
        ];
    Viewport->AddViewportWidgetContent(LostRead->Widget.ToSharedRef(), 180);
    return true;
}

bool AFrontRoomsProceduralPreviewCharacter::CloseLostSheet(bool bForce)
{
    if (!LostRead) return false;
    if (!bForce && LostRead->Age < .2f) return true;
    if (auto* Runtime = RuntimeForPlayer())
        if (Runtime->GetLostHelp()) Runtime->GetLostHelp()->CloseSheet();
    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
        Viewport->RemoveViewportWidgetContent(LostRead->Widget.ToSharedRef());
    LostRead.Reset();
    SyncReadingPause(Cast<APlayerController>(GetController()), false);
    return true;
}

bool AFrontRoomsProceduralPreviewCharacter::TryPhoneFromLostSheet(AFrontRoomsProceduralWorld& Runtime)
{
    if (!LostRead || !Runtime.GetLostHelp() || !Runtime.GetPhone()) return false;
    if (Runtime.GetLostHelp()->RaisePhoneFromSheet(*Runtime.GetPhone(), LostRead->Age, .2f)) CloseLostSheet(true);
    return true;
}

void AFrontRoomsProceduralPreviewCharacter::TickLostSheetRead(float RealSeconds, AFrontRoomsProceduralWorld& Runtime)
{
    if (!LostRead) return;
    if (!Runtime.GetLostHelp() || !Runtime.GetLostHelp()->IsReadingSheet()) CloseLostSheet(true);
    else LostRead->Age += RealSeconds;
}

namespace
{
    ReplanFloor FloorForReplan(const FFrontRoomsOpeningState& State, const UFrontRoomsExitInteractionComponent& Gate,
        int32 Tier, int32 Radius, const PlanningChunks& RetiredPressure)
    {
        ReplanFloor Floor;
        Floor.floor = State.Floor;
        Floor.tier = FMath::Max(1, Tier);
        Floor.buildRadius = Radius;
        Floor.exit = *State.PlannedExit;
        Floor.station = State.FloorStation ? &*State.FloorStation : nullptr;
        Floor.activeBands = Floor.station && Floor.station->bands ? &*Floor.station->bands : nullptr;
        Floor.retiredPressureChunks = RetiredPressure;
        Floor.stationKeyTaken = Gate.IsStairKeyTaken();
        Floor.exitLocked = !Gate.IsUnlocked();
        Floor.planWalkableStair = State.StairExit.has_value();
        return Floor;
    }
}

ReplanProposal AFrontRoomsProceduralWorld::PrepareLostReplan(GridCoord Player, int32 Count, float Metres)
{
    if (!Opening || !Opening->PlannedExit || !LostState || !ModuleCatalog) return {};
    const auto Floor = FloorForReplan(*Opening, *ExitInteraction, GetLiveTier(), LoadedRadius, LostState->RetiredPressure);
    const MapGenerator Generator(ModuleCatalog->Settings(LoadedSeed), ModuleCatalog->Modules);
    return ReplanExitStep(Generator, Floor, Count, Player, Opening->Reservation.startArea, Metres,
        LostState->Records, GetWorld()->GetTimeSeconds());
}

bool AFrontRoomsProceduralWorld::FinishLostReplan(ReplanProposal& Proposal, GridCoord Player)
{
    if (!Opening || !Opening->PlannedExit || !LostState || !ModuleCatalog || !ShellCube) return false;
    FFrontRoomsOpeningState& State = *Opening;
    const auto Floor = FloorForReplan(State, *ExitInteraction, GetLiveTier(), LoadedRadius, LostState->RetiredPressure);
    const MapGenerator Generator(ModuleCatalog->Settings(LoadedSeed), ModuleCatalog->Modules);
    const float Now = GetWorld()->GetTimeSeconds();
    std::optional<FloorStationTemplate> Waiting, Desk;
    const auto* StationData = State.LowerStationData.GetPtrOrNull();
    if (StationData)
    {
        for (const RoomModuleData& Module : StationData->Catalog.Modules)
        {
            if (Module.theme == ZoneTheme::Office) Desk = MakeFloorStationTemplate(Module);
            else if (Module.theme == ZoneTheme::Level0) Waiting = MakeFloorStationTemplate(Module);
        }
    }
    if (!ReplanStationStep(Generator, Floor, Proposal, Player, State.Reservation.startArea,
        Waiting ? &*Waiting : nullptr, Desk ? &*Desk : nullptr, LostState->Records, Now)) return false;
    const auto Visible = [this](const PlanningChunks& Regions)
    {
        for (const auto C : Regions)
            if (Chunks.Contains(At(C))) return true;
        return false;
    };
    if (Visible(Proposal.oldChunks) || Visible(Proposal.newChunks)) return false;

    FFrontRoomsWalkableStairScene ReplacementStair;
    FFrontRoomsExitEnvironment ReplacementExit;
    FFrontRoomsStationEnvironment ReplacementStation;
    const auto DiscardDraft = [&]
    {
        ReplacementStair.Destroy(*this);
        DestroyFrontRoomsExitEnvironment(*this, ReplacementExit);
        DestroyFrontRoomsStationEnvironment(*this, ReplacementStation);
    };
    if (Proposal.moveExit)
    {
        const auto NewExit = Proposal.exit->stair.exit;
        const FTransform Threshold = FTransform(FVector(NewExit.y * CellCm, (NewExit.x + .5f) * CellCm, 0)) * GetActorTransform();
        if (!ReplacementStair.Build(*this, *SceneRoot, *ShellCube, Threshold, MapConstants::CeilingMeters(ZoneHeight::Standard)) ||
            !BuildFrontRoomsExitEnvironment(*this, *SceneRoot, {}, Threshold, Proposal.exit->corridor, ReplacementExit))
        {
            DiscardDraft();
            return false;
        }
    }
    if (Proposal.moveStation && (!StationData || !Proposal.station ||
        !BuildFrontRoomsLowerStationEnvironment(*this, *SceneRoot, *StationData, *Proposal.station, ReplacementStation)))
    {
        DiscardDraft();
        return false;
    }

    // Floor band modes already encountered stay with their revision until its
    // next revisit shift. A newly generated room uses the unbanded profile.
    if (State.FloorStation && State.FloorStation->bands && StationData)
    {
        const auto KeptExit = Proposal.moveExit ? Proposal.exit->stair.front : State.PlannedExit->stair.front;
        std::vector<GridCoord> ModeCells;
        for (const auto& [Cell, Band] : State.FloorStation->bands->cells) ModeCells.push_back(Cell);
        const auto Retired = RetireReplannedBands(ModeCells, KeptExit, LostState->Records, Now);
        const auto Strength = static_cast<FloorBandStrength>(StationData->FloorBandStrength);
        for (const auto& [Chunk, Cells] : Retired.held)
        {
            const auto Found = LostState->Records.find(Chunk);
            for (const auto Cell : Cells)
            {
                const auto Band = State.FloorStation->bands->At(Cell);
                const auto Mode = State.FloorStation->BandLampAt(LoadedSeed, Cell, State.Reservation, Strength);
                if (Mode != ModuleLamp::Auto && Found != LostState->Records.end())
                    LostState->HeldBands.Add(At(Cell), {Found->second.revision, Mode});
                if (Band == FloorBand::Pressure) LostState->RetiredPressure.insert(Chunk);
            }
        }
    }

    if (Proposal.moveExit)
    {
        State.Stair.Destroy(*this);
        DestroyFrontRoomsExitEnvironment(*this, State.ExitEnvironment);
        State.Stair = MoveTemp(ReplacementStair);
        State.ExitEnvironment = MoveTemp(ReplacementExit);
        State.PlannedExit = MoveTemp(Proposal.exit);
        State.StairExit = State.PlannedExit->stair;
        State.Reservation.exit = State.StairExit;
        State.ExitEdge = EdgeKey(At(State.StairExit->front), At(State.StairExit->exit));
        State.Transition = {};
        State.NextFloor = {};
    }
    if (Proposal.moveStation)
    {
        DestroyFrontRoomsStationEnvironment(*this, State.Station);
        State.Station = MoveTemp(ReplacementStation);
        State.FloorStation = MoveTemp(Proposal.station);
        State.StationBeacon.Reset();
        const auto& Layout = State.FloorStation->layout;
        for (const auto& Marker : State.FloorStation->module.markers)
        {
            if (Marker.kind != ModuleMarkerKind::StationBeacon) continue;
            State.StationBeacon = GridCoord{Layout.station.x + FMath::FloorToInt32(Marker.x / MapConstants::CellSizeMeters),
                Layout.station.y + FMath::FloorToInt32(Marker.z / MapConstants::CellSizeMeters)};
            break;
        }
        Phone->SetChargerPickup(State.Station.ChargerPresentation.Get(), State.Station.ChargerAimPoint);
    }
    if (State.FloorStation) State.FloorStation->bands.reset();
    ExitInteraction->RelocateExit(State.ExitEdge);
    if (State.FloorStation)
    {
        State.ExitEnvironment.StairKeyTarget = State.Station.KeyTarget;
        State.ExitEnvironment.StairKeyPresentation = State.Station.KeyPresentation;
        ExitInteraction->SetStairKeyTargets(State.Station.KeyTarget.Get(), State.Station.KeyPresentation.Get(),
            State.Station.TakePoint(GetActorLocation().Z));
    }
    ++LostState->LayoutStamp;
    UE_LOG(LogTemp, Display, TEXT("FrontRooms lost replan: floor %d, exit moved %d, station moved %d, %.1f m -> %.1f m."),
        State.Floor, Proposal.moveExit, Proposal.moveStation, Proposal.oldMetres, Proposal.newMetres);
    return true;
}

ModuleLamp AFrontRoomsProceduralWorld::RetiredLampFor(GridCoord Cell, int32 ChunkRevision) const
{
    if (!LostState) return ModuleLamp::Auto;
    const auto* Held = LostState->HeldBands.Find(At(Cell));
    return Held && Held->Revision == ChunkRevision ? Held->Mode : ModuleLamp::Auto;
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLostReplanLiveTest, "FrontRooms.LostHelp.ReplanFloor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLostReplanLiveTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Replan test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    Runtime->Seed = 20656951;
    Runtime->ChunkRadius = 2;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("The shipped opening produced its actual start group and stairs"),
        Runtime->PrepareOpening() && Runtime->Opening && Runtime->Opening->StairExit.has_value())) return false;

    auto* Pawn = World->SpawnActor<APawn>();
    auto* PawnRoot = NewObject<USceneComponent>(Pawn);
    Pawn->SetRootComponent(PawnRoot);
    PawnRoot->RegisterComponent();
    const auto Stair1 = *Runtime->Opening->StairExit;
    Runtime->Opening->NextFloor = PlanStairFloorSeed(Runtime->ModuleCatalog->Settings(Runtime->Seed),
        Runtime->ModuleCatalog->Modules, Runtime->Seed, 2, Stair1.exit, Runtime->GetLiveTier());
    Pawn->SetActorLocation(Runtime->GetActorTransform().TransformPosition(
        FVector((Stair1.exit.y + .5f) * CellCm, (Stair1.exit.x + .5f) * CellCm, 80.f)));
    Runtime->ChangeFloorFromStair(*Pawn);
    if (!TestTrue(TEXT("Real lower-floor scene supplied the retained EXIT plan"),
        Runtime->GetOpeningFloor() == 2 && Runtime->GetOpeningFloorSeed() == -1444133316 &&
        Runtime->Opening->PlannedExit && Runtime->Opening->FloorStation && Runtime->LostState)) return false;

    const GridCoord OldExit = Runtime->Opening->PlannedExit->stair.exit;
    const FFrontRoomsDoorEdgeKey OldDoor = Runtime->GetExitDoorEdge();
    const bool LockedBefore = !Runtime->ExitInteraction->IsUnlocked();
    const auto Arrival = Runtime->Opening->Reservation.startDoor;
    const auto WorldCell = [Runtime](GridCoord Cell)
    {
        return Runtime->GetActorTransform().TransformPosition(
            FVector((Cell.y + .5f) * CellCm, (Cell.x + .5f) * CellCm, 80.f));
    };
    Runtime->RefreshAtWorldLocation(WorldCell(Arrival));
    const auto Visible = Runtime->PrepareLostReplan(Arrival, 1, 240.f);
    TestTrue(TEXT("A built authored station holds Frame A"), Visible.miss == ReplanMiss::StationPieceNotGone);

    // Unity's held-floor test streams the middle cell of a chunk six rings
    // away on the side opposite the original station and EXIT.
    const auto StartChunk = MapGenerator::ChunkOf(Arrival);
    const GridCoord Player{(StartChunk.x - 6) * MapConstants::ChunkCells + 3,
        StartChunk.y * MapConstants::ChunkCells + 3};
    Pawn->SetActorLocation(WorldCell(Player));
    Runtime->RefreshAtWorldLocation(Pawn->GetActorLocation());
    const auto Recent = Runtime->PrepareLostReplan(Player, 1, 240.f);
    TestTrue(TEXT("Recently streamed station chunks still hold Frame A"), Recent.miss == ReplanMiss::StationPieceNotGone);

    // Age dropped records as after a minute of walking. Leave the live player
    // ring built, with its authored objects and their current revisions.
    const float Now = World->GetTimeSeconds();
    for (auto& Entry : Runtime->LostState->Records)
        if (Entry.second.droppedAt) Entry.second.droppedAt = Now - 60.f;
    const auto PlayerChunk = MapGenerator::ChunkOf(Player);
    if (!TestTrue(TEXT("The player still stands in a built floor chunk"),
        Runtime->IsChunkLoaded(At(PlayerChunk)))) return false;
    auto Draft = Runtime->PrepareLostReplan(Player, 1, 240.f);
    if (!TestTrue(FString::Printf(TEXT("Frame A chose a destination (miss %d)"), static_cast<int32>(Draft.miss)),
        Draft.miss == ReplanMiss::None && (Draft.moveExit || Draft.moveStation))) return false;
    TestEqual(TEXT("Frame A preserves the live door"), Runtime->GetExitDoorEdge(), OldDoor);

    const auto StationHash = Runtime->GetOpeningPlanHash();
    auto Rejected = Draft;
    Rejected.oldMetres = 0.f;
    TestFalse(TEXT("Rechecking the route can reject a no-gain draft"), Runtime->FinishLostReplan(Rejected, Player));
    TestTrue(TEXT("The rejection came from the minimum route gain"), Rejected.miss == ReplanMiss::NoGain);
    TestEqual(TEXT("A failed Frame B kept the actual live door"), Runtime->GetExitDoorEdge(), OldDoor);
    TestEqual(TEXT("A failed Frame B kept the actual authored station"), Runtime->GetOpeningPlanHash(), StationHash);

    const bool bMoveExit = Draft.moveExit;
    const bool bMoveStation = Draft.moveStation;
    const GridCoord Destination = Draft.exit ? Draft.exit->stair.exit : OldExit;
    const bool bCommitted = Runtime->FinishLostReplan(Draft, Player);
    if (!TestTrue(FString::Printf(TEXT("Frame B swaps the prepared scene (miss %d, station miss %d, %.1f m)"),
        static_cast<int32>(Draft.miss), static_cast<int32>(Draft.stationMiss), Draft.newMetres), bCommitted)) return false;
    if (bMoveExit)
    {
        TestTrue(TEXT("The replacement stair scene uses the agreed EXIT cell"),
            Runtime->Opening->StairExit && Runtime->Opening->StairExit->exit == Destination && OldExit != Destination);
        TestTrue(TEXT("The gameplay EXIT edge points to the new actual room"),
            Runtime->GetExitDoorEdge() != OldDoor && Runtime->ExitInteraction->IsExitDoor(Runtime->GetExitDoorEdge()));
    }
    if (bMoveStation)
        TestTrue(TEXT("The new authored station has a real key target and a new plan"),
            Runtime->Opening->Station.KeyTarget.IsValid() && Runtime->GetOpeningPlanHash() != StationHash);
    TestEqual(TEXT("Moving the world does not lose the floor key lock"), !Runtime->ExitInteraction->IsUnlocked(), LockedBefore);
    TestTrue(TEXT("The new layout no longer binds live floor bands"),
        !Runtime->Opening->FloorStation || !Runtime->Opening->FloorStation->bands);
    return true;
}
#endif
