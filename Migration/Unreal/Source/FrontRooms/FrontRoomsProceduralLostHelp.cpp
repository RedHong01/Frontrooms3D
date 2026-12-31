#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsMobileHapticsSubsystem.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsLostHelpComponent.h"
#include "FrontRoomsLandingReadCamera.h"
#include "FrontRoomsLandingTranscript.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsPhonePlanText.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationTv.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsLostSheetPrintGeometry.hpp"

#include <cmath>
#include <limits>

#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsLandingRead, Log, All);

namespace
{
    using namespace frontrooms::migration;

    UFrontRoomsPhoneHintOverlaySubsystem* StoredPlanPromptOwner(const APawn& Reader)
    {
        const auto* Controller = Cast<APlayerController>(Reader.GetController());
        const auto* Local = Controller ? Controller->GetLocalPlayer() : nullptr;
        return Local ? Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>() : nullptr;
    }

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

    bool PrintSide(GridCoord A, GridCoord B, lost_sheet_print::Side& Out, TSharedPtr<MapGenerator>& Frontier) const
    {
        Out = {};
        const FIntPoint PA = At(A), PB = At(B);
        if (FMath::Abs(PA.X - PB.X) + FMath::Abs(PA.Y - PB.Y) != 1) return false;
        if (!World.LoadedChunkSnapshot(PA)) return true;
        const auto Key = EdgeKey(PA, PB);
        const GridCoord Low = At(Key.Cell);
        if (World.LoadedChunkSnapshot(PB))
        {
            const auto Kind = World.TryRuntimeEdge(PA, PB);
            if (!Kind) return false;
            Out.kind = *Kind;
        }
        else
        {
            if (!Frontier)
            {
                if (World.bLoadedAuthoredModules)
                {
                    if (!World.ModuleCatalog) return false;
                    Frontier = MakeShared<MapGenerator>(World.ModuleCatalog->Settings(World.LoadedSeed), World.ModuleCatalog->Modules);
                }
                else Frontier = MakeShared<MapGenerator>(World.LoadedSeed);
                if (const auto* Carve = World.Opening ? World.Opening->ActiveCarve() : nullptr)
                    Carve->InstallBorders(*Frontier);
                World.InstallRunBorders(*Frontier);
            }
            Out.kind = Frontier->BorderEdge(Low, !Key.bNorth);
        }
        if (Out.kind == EdgeKind::Arch)
        {
            MapCarveArch Span;
            const auto* Carve = World.Opening ? World.Opening->ActiveCarve() : nullptr;
            if (!(Carve && Carve->TryArch(A, B, Span)) && !World.RunRoomArch(A, B, Span))
            {
                const uint32 Hash = MapHash::Hash(World.LoadedSeed, Low.x * 2 + int32(Key.bNorth), Low.y, 97);
                Span.width = 1.1f + .7f * MapHash::Unit(Hash);
                const float Margin = .2f + Span.width * .5f;
                const float Along = MapHash::Unit(MapHash::Hash(std::bit_cast<int32>(Hash), 3, 7, 11));
                Span.center = Margin + (MapConstants::CellSizeMeters - Margin - Margin) * Along;
            }
            if (!FMath::IsFinite(Span.center) || !FMath::IsFinite(Span.width) || Span.width <= 0.f) return false;
            Out.centre = Span.center;
            Out.span = Span.width;
        }
        else if (Out.kind == EdgeKind::Door)
        {
            const bool bExit = World.Opening && (World.LoadedFloor == 1 || World.Opening->StairExit) &&
                Key == World.Opening->ExitEdge;
            const bool bHighHinge = !bExit && HingeHigh(A, B);
            bool bIntoHigh;
            if (const auto* Door = World.FindLoadedDoor(Key))
            {
                const FVector High = World.GetActorTransform().TransformVectorNoScale(
                    Key.bNorth ? FVector::ForwardVector : FVector::RightVector);
                const double Sign = FVector::DotProduct(Door->GetActorRightVector(), High) * Door->GetLeafSwingDirection();
                if (!FMath::IsFinite(Sign) || FMath::Abs(Sign) < .5) return false;
                bIntoHigh = Sign > 0.;
            }
            else if (const auto* Rest = World.DoorRest.Find(Key))
            {
                const float Swing = Rest->SwingDirection;
                if (!FMath::IsFinite(Swing) || FMath::Abs(Swing) < .5f) return false;
                const bool bPositiveTowardHigh = Key.bNorth == bHighHinge;
                bIntoHigh = (Swing > 0.f) == bPositiveTowardHigh;
            }
            else
            {
                const uint32 Hash = MapHash::Hash(World.LoadedSeed, Low.x * 2 + int32(Key.bNorth), Low.y, 89);
                bIntoHigh = bExit ? Key.bNorth : MapHash::Unit(Hash) < .5f;
            }
            Out.doorBits = (bHighHinge ? 1u : 0u) | (bIntoHigh ? 2u : 0u);
        }
        return true;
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
        FR_STREAM_TIMER(RefreshRoute);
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

void AFrontRoomsProceduralWorld::RecordLostChunk(FIntPoint Chunk, const ChunkSnapshot* Snapshot, bool bStands)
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
    if (bStands) ++LostState->LayoutStamp;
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
    Bindings.QueryPrintSide = [this, Frontier = TSharedPtr<MapGenerator>{}](GridCoord A, GridCoord B,
        FFrontRoomsLostHelpCallbacks::FSheetSide& Side) mutable
    {
        return LostState && LostState->PrintSide(A, B, Side, Frontier);
    };
    Bindings.QueryPrintLamp = [this](FIntPoint Cell, ModuleLamp& Mode, float& Level)
    {
        const auto* Loaded = Chunks.Find(At(MapGenerator::ChunkOf(At(Cell))));
        if (!Loaded) return false;
        const auto* Lamp = Loaded->Lighting.Fixtures.FindByPredicate([Cell](const auto& Fixture)
        {
            return Fixture.Cell == Cell;
        });
        Mode = Lamp ? Lamp->State.mode : ModuleLamp::Off;
        Level = Lamp ? Lamp->LampLevel() : 0.f;
        return true;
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
    Frame.Eligibility = {State.Floor, bLostReplan, true, bHasExit, WantsRunRooms(), bUseFoiledWindows, false, false};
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
    Frame.bPrintHandheld = PLATFORM_IOS || PLATFORM_ANDROID;
    Frame.bPrintReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    Frame.bPrintCaught = IsRelayCaught();
    if (bHasLiveStation)
    {
        const auto& Layout = State.Floor == 1 ? State.Plan.layout : State.FloorStation->layout;
        Frame.StationRoom = FIntPoint(Layout.station.x, Layout.station.y);
    }
    LostHelp->TickLostHelp(Frame, LostBindings());
}

TOptional<FFrontRoomsReadableSheet> AFrontRoomsProceduralWorld::AimLostSheet(FVector Eye, FVector Forward)
{
    if (!LostHelp || !LostState || !bLostSheet || RelayInterruptsWatch()) return {};
    constexpr float InspectReachCm = 160.f;
    return LostHelp->FindReadableSheet(Eye, Forward, InspectReachCm, LostBindings());
}

UTexture* AFrontRoomsProceduralWorld::AimLandingPrint(FVector Eye, FVector Forward, const AActor* Reader, FTransform* Mount) const
{
    if (!Opening || !Opening->Landing.GetPrint() || RelayInterruptsWatch()) return nullptr;
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsLandingRead), false, Reader);
    const bool bVisible = GetWorld()->LineTraceSingleByChannel(Hit, Eye,
        Eye + Forward * AFrontRoomsStreamedDoor::Reach, ECC_Visibility, Query);
    if (!bVisible || !Opening->Landing.IsAimTarget(Hit.GetComponent())) return nullptr;
    const auto* Frame = Hit.GetComponent()->GetAttachParent();
    if (Mount)
    {
        if (!Frame) return nullptr;
        *Mount = Frame->GetComponentTransform();
    }
    return Opening->Landing.GetPrint();
}

TSharedPtr<const FFrontRoomsLandingTranscript> AFrontRoomsProceduralWorld::LandingTranscript(FVector Probe) const
{
    using namespace frontrooms::migration;
    if (!Opening || Opening->Floor != 2) return {};
    const auto* Print = Opening->Landing.GetPrintData();
    if (!Print || Print->Lines.IsEmpty()) return {};

    const auto Cell = CellOf(GetActorTransform().InverseTransformPosition(Probe));
    const auto Chunk = MapGenerator::ChunkOf({Cell.X, Cell.Y});
    const auto* Loaded = Chunks.Find(FIntPoint(Chunk.x, Chunk.y));
    const auto* Lamp = Loaded ? Loaded->Lighting.Fixtures.FindByPredicate(
        [Cell](const auto& Fixture) { return Fixture.Cell == Cell; }) : nullptr;
    const auto& Reservation = Opening->Reservation;
    const bool bStart = Reservation.IsStart({Cell.X, Cell.Y});
    const bool bGlow = landingTranscript::ShowsPhosphor(Lamp ? Lamp->Level() : -1.f, bStart);
    auto Result = MakeShared<FFrontRoomsLandingTranscript>();
    Result->Language = FrontRoomsPhoneText::Language();
    TArray<std::basic_string_view<TCHAR>, TInlineAllocator<24>> Lines;
    for (const FString& Line : Print->Lines) Lines.Emplace(*Line, static_cast<size_t>(Line.Len()));
    landingTranscript::VisitLines<TCHAR>(Lines, bGlow,
        [&Result](FFrontRoomsLandingTranscript::EKind Kind, std::basic_string_view<TCHAR> Line)
        {
            const FString Text = FrontRoomsPhoneText::Translate(FStringView(Line.data(), int32(Line.size())), Result->Language);
            Result->Lines.Add({Text, Kind});
        });
    if (Result->Lines.IsEmpty()) return {};
    return Result;
}

void AFrontRoomsProceduralWorld::ReadLandingPlacard(float Seconds, FVector Reader)
{
    if (!Opening || !Phone || !Phone->IsActive() || !Opening->Landing.AddReadTime(Seconds)) return;
    FFrontRoomsPhoneMapPlan Plan;
    Plan.Floor = Opening->Floor;
    Plan.YouAreHere = CellOf(GetActorTransform().InverseTransformPosition(Reader));
    const auto Area = Opening->Reservation.startArea;
    if (!Opening->Reservation.startAreaCleared && Area.w > 0 && Area.h > 0)
        Plan.Stairs.Emplace(Area.x, Area.y);
    // The original landing diagram is schematic. Physical cells, routes and station marks come from the map and station.
    Phone->StoreMapPlan(MoveTemp(Plan));
}

void AFrontRoomsProceduralWorld::FileLandingPlacard()
{
    if (!Opening || !Phone || !Phone->IsActive()) return;
    const auto* Print = Opening->Landing.GetPrintData();
    if (!Print || Print->Lines.IsEmpty()) return;
    const FString Language = FrontRoomsPhoneText::Language();
    const auto Translate = [&Language](FStringView Line) { return FrontRoomsPhoneText::Translate(Line, Language); };
    TArray<FString> Body;
    for (const FString& Line : Print->Lines)
        if (Line.IsEmpty() || Line[0] != TCHAR(2))
            Body.Add(Translate(Line.Replace(TEXT("\x01"), TEXT(""))));

    const int32 Floor = Opening->Floor;
    const bool bLocked = Opening->Landing.IsLockedSheet();
    FFrontRoomsPhoneDocument Document;
    Document.Id = FString::Printf(TEXT("plan:%d:landing"), Floor);
    Document.Floor = Floor;
    Document.bPlan = true;
    Document.Title = Translate(Print->Lines[0]);
    Document.Body = FString::Join(Body, TEXT("\n"));
    Document.Note = FrontRoomsPhonePlanText::NoteFor(TEXT("LEVEL ") + Print->Level, bLocked, Language);
    Document.NoteUse = bLocked ? FFrontRoomsPhoneRecords::StairKeyCondition(Floor) : FFrontRoomsPhoneRecords::StairDoorCondition(Floor);
    FrontRoomsPhonePlanText::SetRoom(Document, Phone->GetRecords().Floor(Floor));
    Phone->FilePhoneDocument(MoveTemp(Document));
}

bool AFrontRoomsProceduralWorld::MayRaiseLandingPlan() const
{
    return Opening && Phone && Phone->IsActive() && !Phone->IsDead() && Opening->Landing.HasStoredPlan();
}

struct AFrontRoomsProceduralPreviewCharacter::FLostReadView
{
    FSlateBrush Paper;
    TStrongObjectPtr<UTexture> Print;
    TSharedPtr<SWidget> Widget;
    float Age = 0.f;
    int32 LandingFloor = 0;
    TOptional<FrontRoomsLandingReadCamera::FShot> Shot;
    FrontRoomsLandingReadCamera::FView Framed;
    TOptional<FrontRoomsLandingReadCamera::FView> Full;
    bool bFullView = false;
    double ReturnRotationSeconds = 0.;
    TSharedPtr<const FFrontRoomsLandingTranscript> Transcript;
    TOptional<FrontRoomsLandingReadCamera::FView> TranscriptFrame;
    bool bShowTranscript = false;
    uint64 LastToggleFrame = TNumericLimits<uint64>::Max();

    void ShowFullView(bool bShow)
    {
        if (Widget) Widget->SetVisibility(bShow ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }

    void PrepareLandingPrint()
    {
        auto* Texture = Cast<UTexture2D>(Print.Get());
        if (!Texture || Texture->NeverStream || Texture->IsCurrentlyVirtualTextured()) return;
#if WITH_EDITOR
        if (Texture->IsCompiling()) FTextureCompilingManager::Get().FinishCompilation({Texture});
#endif
        Texture->WaitForPendingInitOrStreaming();
        if (!Texture->IsStreamable()) return;

        // Slate does not provide the world-mesh streaming bounds of a full-screen reader.
        // Use this original texture at full available resolution while any reader holds it.
        FPin& Pin = ActivePins().FindOrAdd(Texture);
        if (Pin.Readers++ == 0)
        {
            Pin.bWasForced = Texture->bForceMiplevelsToBeResident;
            Texture->bForceMiplevelsToBeResident = true;
        }
        PinnedTexture = Texture;

        const int32 Before = Texture->GetNumResidentMips();
        Texture->WaitForStreaming();
        UE_LOG(LogFrontRoomsLandingRead, Verbose, TEXT("%s: resident mips %d -> %d, %dx%d, format %d"),
            *Texture->GetName(), Before, Texture->GetNumResidentMips(),
            Texture->GetSizeX(), Texture->GetSizeY(), static_cast<int32>(Texture->GetPixelFormat()));
    }

    void AllowPausedCamera(UWorld& World)
    {
        CameraWorld = &World;
        bWasCameraMoveableWhenPaused = World.bIsCameraMoveableWhenPaused;
        // UE otherwise freezes the temporal view matrices at the pre-read camera while gameplay is paused.
        World.bIsCameraMoveableWhenPaused = true;
    }

    ~FLostReadView()
    {
        if (UWorld* World = CameraWorld.Get())
            World->bIsCameraMoveableWhenPaused = bWasCameraMoveableWhenPaused;
        if (!PinnedTexture) return;
        FPin& Pin = ActivePins().FindChecked(PinnedTexture);
        if (--Pin.Readers != 0) return;
        PinnedTexture->bForceMiplevelsToBeResident = Pin.bWasForced;
        ActivePins().Remove(PinnedTexture);
    }

private:
    struct FPin
    {
        int32 Readers = 0;
        bool bWasForced = false;
    };

    static TMap<UTexture2D*, FPin>& ActivePins()
    {
        static TMap<UTexture2D*, FPin> Pins;
        return Pins;
    }

    UTexture2D* PinnedTexture = nullptr; // Held by Print for this view's lifetime.
    TWeakObjectPtr<UWorld> CameraWorld;
    bool bWasCameraMoveableWhenPaused = false;
};

struct AFrontRoomsProceduralPreviewCharacter::FLandingReadReturn
{
    FrontRoomsLandingReadCamera::FReturn Camera;
    int32 Floor;

    FLandingReadReturn(const FLostReadView& Read, double Motion)
        : Camera(Read.Shot->At(), Read.ReturnRotationSeconds, Motion), Floor(Read.LandingFloor) {}
};

bool AFrontRoomsProceduralPreviewCharacter::ShowLostSheet(AFrontRoomsProceduralWorld& Runtime,
    FVector Eye, FVector Forward)
{
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!Viewport) return false;
    auto* Help = Runtime.GetLostHelp();
    FTransform Mount;
    auto* Paper = Runtime.AimLandingPrint(Eye, Forward, this, &Mount);
    const bool bLanding = Paper != nullptr;
    bool bBottomUp = false;
    const bool bFrameLanding = bLanding && Runtime.GetOpeningFloor() == 2;
    if (bFrameLanding)
    {
        if (LandingReadReturn || LandingReadCooldown > 0.) return true;
        const FIntPoint Size = Viewport->Viewport ? Viewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
        const double Aspect = Size.Y > 0 ? static_cast<double>(Size.X) / Size.Y : 16. / 9.;
        const FrontRoomsLandingReadCamera::FView Home{Eye, FrontRoomsCamera->GetComponentQuat(),
            FrontRoomsCamera->FieldOfView};
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsLandingReadCamera), false, this);
        const auto PathBlocked = [this, &Query](FVector From, FVector To, double Radius)
        {
            FHitResult Hit;
            return GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeSphere(Radius), Query) && Hit.Distance + .1 < FVector::Distance(From, To);
        };
        const auto SurfaceBlocked = [this, &Query](FVector At, double Radius)
        {
            return GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeSphere(Radius), Query);
        };
        const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls() && Size.X > 0 && Size.Y > 0;
        const auto Display = bHandheld ? FrontRoomsTouchDisplay::Query(FVector2D(Size)) : FrontRoomsTouchDisplay::FViewport{};
        const auto& Safe = Display.Insets;
        FVector2D SafeMin = FVector2D::ZeroVector, SafeMax(1., 1.);
        if (bHandheld)
        {
            SafeMin = FVector2D(Safe.Left / Display.Points.X, Safe.Bottom / Display.Points.Y);
            SafeMax = FVector2D(1. - Safe.Right / Display.Points.X, 1. - Safe.Top / Display.Points.Y);
        }
        const auto Framed = FrontRoomsLandingReadCamera::Solve(Mount, Home, Aspect, false,
            PathBlocked, SurfaceBlocked, SafeMin, SafeMax, bHandheld);
        if (!Framed) return false;
        const auto Full = FrontRoomsLandingReadCamera::Solve(Mount, Home, Aspect, true,
            PathBlocked, SurfaceBlocked, SafeMin, SafeMax, bHandheld);
        LostRead = MakeShared<FLostReadView>();
        LostRead->Shot.Emplace(Home);
        LostRead->Framed = Framed.GetValue();
        LostRead->ReturnRotationSeconds = FrontRoomsLandingReadCamera::RotationReturnSeconds(Home, LostRead->Framed);
        LostRead->Full = Full;
        if (bHandheld)
        {
            const auto& Bleed = Display.BleedInsets;
            const double PanelLeft = (Bleed.Left + (Display.Points.X - Bleed.Left - Bleed.Right) *
                (1. - frontrooms::migration::landingTranscript::PanelShare)) / Display.Points.X;
            const FVector2D BoundsMax(FMath::Min(SafeMax.X, PanelLeft), SafeMax.Y);
            LostRead->TranscriptFrame = FrontRoomsLandingReadCamera::Solve(Mount, Home, Aspect, false,
                PathBlocked, SurfaceBlocked, SafeMin, BoundsMax, bHandheld);
            const FVector Probe = Mount.TransformPosition(FVector(30.455, 0., 0.));
            LostRead->Transcript = Runtime.LandingTranscript(Probe);
        }
        const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        LostRead->Shot->Reframe(LostRead->Framed, Motion ? Motion->GetFloat() : 1.f);
        GetCharacterMovement()->StopMovementImmediately();
        ClearWindowUse();
    }
    if (!bLanding)
    {
        const auto Aim = Runtime.AimLostSheet(Eye, Forward);
        if (!Aim || !Aim->Print || !Help || !Help->OpenSheet(Aim->Id)) return false;
        Paper = Aim->Print;
        bBottomUp = Aim->bBottomUp;
    }
    if (!LostRead) LostRead = MakeShared<FLostReadView>();
    LostRead->LandingFloor = bLanding ? Runtime.GetOpeningFloor() : 0;
    LostRead->Print.Reset(Paper);
    if (bLanding) LostRead->PrepareLandingPrint();
    LostRead->Paper.DrawAs = ESlateBrushDrawType::Image;
    LostRead->Paper.Mirroring = bBottomUp ? ESlateBrushMirrorType::Vertical : ESlateBrushMirrorType::NoMirror;
    LostRead->Paper.SetResourceObject(LostRead->Print.Get());
    LostRead->Paper.ImageSize = bLanding ? FVector2f(1600.f, 800.f) : FVector2f(1600.f, 900.f);
    LostRead->Widget = SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor(.004f, .004f, .004f, .94f))
        ]
        + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill).Padding(32.f, 24.f, 32.f, 66.f)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [
                SNew(SImage).Image(&LostRead->Paper)
            ]
        ];
    if (bFrameLanding)
    {
        LostRead->ShowFullView(false);
        LostRead->AllowPausedCamera(*GetWorld());
    }
    Viewport->AddViewportWidgetContent(LostRead->Widget.ToSharedRef(), 180);
    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Inspect);
    return true;
}

bool AFrontRoomsProceduralPreviewCharacter::HasLandingRead() const
{
    return LostRead && LostRead->Shot.IsSet();
}

bool AFrontRoomsProceduralPreviewCharacter::IsLandingFullView() const
{
    return HasLandingRead() && LostRead->bFullView;
}

bool AFrontRoomsProceduralPreviewCharacter::ToggleLandingFullView()
{
    if (!HasLandingRead()) return false;
    if (LostRead->Age < FrontRoomsLandingReadCamera::SettleGate || !LostRead->Full ||
        LostRead->LastToggleFrame == GFrameCounter) return true;
    LostRead->LastToggleFrame = GFrameCounter;
    LostRead->bFullView = !LostRead->bFullView;
    const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const auto& Framed = LostRead->bShowTranscript ? LostRead->TranscriptFrame.Get(LostRead->Framed) : LostRead->Framed;
    LostRead->Shot->Reframe(LostRead->bFullView ? LostRead->Full.GetValue() : Framed, Motion ? Motion->GetFloat() : 1.f);
    LostRead->ShowFullView(LostRead->bFullView);
    return true;
}

bool AFrontRoomsProceduralPreviewCharacter::OffersLandingTranscript() const
{
    return FrontRoomsTouchDisplay::WantsTouchControls() && HasLandingRead() &&
        !LostRead->bFullView && LostRead->Transcript.IsValid();
}

bool AFrontRoomsProceduralPreviewCharacter::ToggleLandingTranscript()
{
    if (!OffersLandingTranscript()) return false;
    LostRead->bShowTranscript = !LostRead->bShowTranscript;
    if (LostRead->TranscriptFrame)
    {
        const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        LostRead->Shot->Reframe(LostRead->bShowTranscript ? LostRead->TranscriptFrame.GetValue() : LostRead->Framed,
            Motion ? Motion->GetFloat() : 1.f);
    }
    return true;
}

TSharedPtr<const FFrontRoomsLandingTranscript> AFrontRoomsProceduralPreviewCharacter::VisibleLandingTranscript() const
{
    return OffersLandingTranscript() && LostRead->bShowTranscript ? LostRead->Transcript : nullptr;
}

void AFrontRoomsProceduralPreviewCharacter::PressLandingFullView()
{
    ToggleLandingFullView();
}

void AFrontRoomsProceduralPreviewCharacter::PressAndroidLandingBack()
{
    if (IsLandingFullView()) ToggleLandingFullView();
    else if (HasLandingRead()) CloseLostSheet();
}

void AFrontRoomsProceduralPreviewCharacter::ApplyLandingReadCamera(FMinimalViewInfo& OutView) const
{
    if (!HasLandingRead() && (!LandingReadReturn || DoorPeek.IsOpen() || WindowGlassShot.IsActive() || IsReadingCharger()))
        return;
    if (!HasLandingRead())
    {
        const auto* Runtime = RuntimeForPlayer();
        if (!Runtime || Runtime->IsRelayCaught() || Runtime->GetOpeningFloor() != LandingReadReturn->Floor) return;
    }
    const auto Pose = HasLandingRead() ? LostRead->Shot->At() :
        LandingReadReturn->Camera.At({OutView.Location, OutView.Rotation.Quaternion(), OutView.FOV});
    OutView.Location = Pose.Position;
    OutView.Rotation = Pose.Rotation.Rotator();
    OutView.FOV = Pose.Fov;
}

bool AFrontRoomsProceduralPreviewCharacter::CloseLostSheet(bool bForce)
{
    if (!LostRead) return false;
    if (!bForce && LostRead->Age < .2f) return true;
    if (!bForce && HasLandingRead())
    {
        const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        const double Scale = Motion ? Motion->GetFloat() : 1.;
        LandingReadCooldown = FrontRoomsLandingReadCamera::Cooldown;
        if (Scale > 0.) LandingReadReturn = MakeShared<FLandingReadReturn>(*LostRead, Scale);
    }
    if (auto* Runtime = RuntimeForPlayer())
    {
        if (LostRead->LandingFloor)
        {
            if (LostRead->Age >= 1.f && Runtime->GetOpeningFloor() == LostRead->LandingFloor)
                Runtime->FileLandingPlacard();
        }
        else if (Runtime->GetLostHelp()) Runtime->GetLostHelp()->CloseSheet();
    }
    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
        Viewport->RemoveViewportWidgetContent(LostRead->Widget.ToSharedRef());
    if (auto* PromptOwner = StoredPlanPromptOwner(*this)) PromptOwner->SetStoredPlanRead(false);
    LostRead.Reset();
    SyncReadingPause(Cast<APlayerController>(GetController()), false);
    return true;
}

bool AFrontRoomsProceduralPreviewCharacter::TryPhoneFromLostSheet(AFrontRoomsProceduralWorld& Runtime)
{
    if (!LostRead || !Runtime.GetPhone()) return false;
    if (LostRead->LandingFloor)
    {
        if (LostRead->Age >= .2f && Runtime.MayRaiseLandingPlan() && Runtime.GetPhone()->RaiseOnMap(LostRead->LandingFloor))
            CloseLostSheet();
        return true;
    }
    if (!Runtime.GetLostHelp()) return false;
    if (Runtime.GetLostHelp()->RaisePhoneFromSheet(*Runtime.GetPhone(), LostRead->Age, .2f)) CloseLostSheet(true);
    return true;
}

void AFrontRoomsProceduralPreviewCharacter::TickLostSheetRead(float RealSeconds, AFrontRoomsProceduralWorld& Runtime)
{
    LandingReadCooldown = FMath::Max(0., LandingReadCooldown - RealSeconds);
    if (LandingReadReturn)
    {
        LandingReadReturn->Camera.Elapsed += RealSeconds;
        if (!LandingReadReturn->Camera.Active() || LandingReadReturn->Floor != Runtime.GetOpeningFloor())
            LandingReadReturn.Reset();
    }
    if (!LostRead) return;
    if (LostRead->LandingFloor)
    {
        if (Runtime.GetOpeningFloor() != LostRead->LandingFloor)
        {
            CloseLostSheet(true);
            return;
        }
        LostRead->Age += RealSeconds;
        if (LostRead->Shot) LostRead->Shot->Tick(RealSeconds);
        Runtime.ReadLandingPlacard(RealSeconds, GetActorLocation());
    }
    else
    {
        const auto* Help = Runtime.GetLostHelp();
        if (!Help || !Help->IsReadingSheet())
        {
            CloseLostSheet(true);
            return;
        }
        LostRead->Age += RealSeconds;
    }

    if (auto* PromptOwner = StoredPlanPromptOwner(*this))
    {
        const auto* Phone = Runtime.GetPhone();
        const auto* Help = Runtime.GetLostHelp();
        const bool bStored = LostRead->LandingFloor ? Runtime.MayRaiseLandingPlan() : Help && Help->PhoneOffered();
        const bool bPhoneOffered = bStored && Phone && Phone->IsActive() && !Phone->IsDead();
        PromptOwner->SetStoredPlanRead(true, LostRead->bFullView, LostRead->Full.IsSet(), bPhoneOffered);
    }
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
    const auto* StationData = State.LowerStationData.Get();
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
            if (HoldsChunk(At(C))) return true;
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
        if (!ReplacementStair.Build(*this, *SceneRoot, *ShellCube, Threshold, MapConstants::CeilingMeters(ZoneHeight::Standard), State.Floor) ||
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
                const auto Mode = State.FloorStation->BandLampAt(LoadedSeed, Cell, State.Reservation, Strength, Rules.bSteadyLamps);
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
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "FrontRoomsStairExitPlateVisual.h"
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
        int32 Signs = 0;
        const TInlineComponentArray<UStaticMeshComponent*> Parts(Runtime);
        for (const auto* Part : Parts)
            Signs += Part->ComponentHasTag(FrontRoomsStairExitPlateVisual::LandingTag) &&
                FrontRoomsStairExitPlateVisual::FloorOf(*Part).Get(0) == Runtime->GetOpeningFloor();
        TestEqual(TEXT("Both landings of the moved stair name the floor that the player is on"), Signs, 2);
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
