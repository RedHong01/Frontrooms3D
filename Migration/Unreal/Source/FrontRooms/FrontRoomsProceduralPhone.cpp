#include "FrontRoomsProceduralWorld.h"

#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "../../../UnrealCore/FrontRoomsTitleStartStrip.hpp"

namespace
{
    using namespace frontrooms::migration;
    constexpr double TileCm = MapConstants::CellSizeMeters * 100.0;

    FIntPoint MapCell(FVector Local)
    {
        return FIntPoint(FMath::FloorToInt32(Local.Y / TileCm), FMath::FloorToInt32(Local.X / TileCm));
    }

    FIntPoint Point(GridCoord Cell) { return FIntPoint(Cell.x, Cell.y); }
    GridCoord Grid(FIntPoint Cell) { return {Cell.X, Cell.Y}; }
    const FIntPoint Neighbours[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};


}

const frontrooms::migration::ChunkSnapshot* AFrontRoomsProceduralWorld::LoadedChunkSnapshot(FIntPoint Cell) const
{
    const FFrontRoomsProceduralChunkShell* Chunk = Chunks.Find(Point(MapGenerator::ChunkOf(Grid(Cell))));
    return Chunk ? Chunk->Snapshot.Get() : nullptr;
}

TOptional<frontrooms::migration::EdgeKind> AFrontRoomsProceduralWorld::TryRuntimeEdge(FIntPoint A, FIntPoint B) const
{
    const bool bNorth = A.X == B.X;
    if (FMath::Abs(B.X - A.X) + FMath::Abs(B.Y - A.Y) != 1) return {};
    if (A.X > B.X || A.Y > B.Y) Swap(A, B);
    if (Opening)
    {
        const auto& Stairs = Opening->Reservation;
        if (Stairs.IsReserved(Grid(A)) || Stairs.IsReserved(Grid(B))) return Stairs.EffectiveEdge(Grid(A), Grid(B), EdgeKind::Wall);
        if (Opening->Floor == 1)
        {
            if (Opening->Entry == FFrontRoomsDoorEdgeKey{A, bNorth})
                return Opening->bTitleStartAreaReturned ? EdgeKind::Wall : EdgeKind::Door;
            const bool bA = Opening->InFirstFloorStartStrip(Grid(A)), bB = Opening->InFirstFloorStartStrip(Grid(B));
            if (bA || bB)
            {
                if (TitleEntrance)
                    return frontrooms::title_start_strip::Edge(Opening->Plan.layout.strip, Grid(A), Grid(B), EdgeKind::Wall).kind;
                return bA == bB ? EdgeKind::Open : EdgeKind::Wall;
            }
        }
    }
    if (const auto* Chunk = LoadedChunkSnapshot(A))
    {
        const GridCoord Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        const int32 Index = LocalIndex(A.X - Origin.x, A.Y - Origin.y);
        return bNorth ? Chunk->north[Index] : Chunk->east[Index];
    }
    if (const auto* Chunk = LoadedChunkSnapshot(B))
    {
        const GridCoord Origin = MapGenerator::Cell(Chunk->coord, 0, 0);
        return bNorth ? Chunk->south[B.X - Origin.x] : Chunk->west[B.Y - Origin.y];
    }
    return {};
}

FFrontRoomsPhoneMapCell AFrontRoomsProceduralWorld::DescribePhoneMapCell(FIntPoint At, FIntPoint Room) const
{
    const auto Edge = [&](FIntPoint Next)
    {
        if (Opening)
        {
            const auto& Stairs = Opening->Reservation;
            const GridCoord Door = Stairs.startDoor;
            if ((Grid(At) == Door && Stairs.IsStart(Grid(Next))) || (Grid(Next) == Door && Stairs.IsStart(Grid(At))))
                return EFrontRoomsPhoneMapEdge::Door;
        }
        return static_cast<EFrontRoomsPhoneMapEdge>(TryRuntimeEdge(At, Next).Get(EdgeKind::Wall));
    };
    return {At, Room, Edge(At + Neighbours[0]), Edge(At + Neighbours[1]), Edge(At + Neighbours[2]), Edge(At + Neighbours[3])};
}

void AFrontRoomsProceduralWorld::PhoneStairKeyTaken(FVector TakePoint)
{
    ReportRelayStationTake(TakePoint);
    Phone->MarkStairKeyTaken(GetOpeningFloor());
}

void AFrontRoomsProceduralWorld::FileReadStationPlan()
{
    if (!Opening) return;
    const StartGroupLayout* Layout = Opening->Floor == 1 ? &Opening->Plan.layout :
        Opening->FloorStation ? &Opening->FloorStation->layout : nullptr;
    if (!Layout) return;
    TArray<FFrontRoomsPhoneMapCell, TInlineAllocator<16>> Map;
    const CellRect Area = Layout->station;
    const FIntPoint Room(Area.x, Area.y);
    for (int32 Y = Area.y; Y < Area.y + Area.h; ++Y)
        for (int32 X = Area.x; X < Area.x + Area.w; ++X)
            Map.Add(DescribePhoneMapCell(FIntPoint(X, Y), Room));

    TArray<FIntPoint, TInlineAllocator<3>> Route;
    TOptional<FIntPoint> Reader;
    if (Opening->Station.PlacardTarget.IsValid())
    {
        const FIntPoint Candidate = MapCell(GetActorTransform().InverseTransformPosition(Opening->Station.PlacardPose.GetLocation()));
        if (Area.Contains(Candidate.X, Candidate.Y))
        {
            Reader = Candidate;
            if (Candidate != Point(Layout->e1In)) Route.Add(Candidate);
        }
    }
    Route.Add(Point(Layout->e1In));
    Route.Add(Point(Layout->e1Out));
    Phone->StoreStationPlan(Opening->Floor, ExitInteraction->HasFloorKeyRule() && !ExitInteraction->IsUnlocked(),
        MakeArrayView(Map), MakeArrayView(Route), Reader, false);
    Phone->AddMapMark(Opening->Floor, EFrontRoomsPhoneMapMark::Station, Room);
}

ModuleLamp AFrontRoomsProceduralWorld::PhoneLampModeAt(FIntPoint Cell) const
{
    const GridCoord At = Grid(Cell);
    const FIntPoint ChunkCoord = Point(MapGenerator::ChunkOf(At));
    if (const auto* Chunk = Chunks.Find(ChunkCoord); Chunk && Chunk->Snapshot)
    {
        const auto& Data = *Chunk->Snapshot;
        const GridCoord Origin = MapGenerator::Cell(Data.coord, 0, 0);
        const ModuleLamp Authored = Data.lamp[LocalIndex(At.x - Origin.x, At.y - Origin.y)];
        if (Authored == ModuleLamp::Off) return ModuleLamp::Off;
        if (const auto* Fixture = Chunk->Lighting.Fixtures.FindByPredicate(
            [Cell](const FrontRoomsProceduralLighting::FFixture& Light) { return Light.Cell == Cell; }))
            return Fixture->State.mode;
        return lamps::Roll(LoadedSeed, At, Data.tier, Authored).mode;
    }
    const int32* FirstTier = ChunkGenerationTiers.Find(ChunkCoord);
    return lamps::Roll(LoadedSeed, At, FirstTier ? *FirstTier : GetLiveTier(), ModuleLamp::Auto).mode;
}

void AFrontRoomsProceduralWorld::PhoneDockedLighting(const FFrontRoomsPhoneDockPose&)
{
    UpdatePhoneRoomLighting(LastFocus, 0.f, true);
}

void AFrontRoomsProceduralWorld::PhoneUndockedLighting(bool)
{
    UpdatePhoneRoomLighting(PlayerWorldLocation(LastFocus), 0.f, true);
}

void AFrontRoomsProceduralWorld::UpdatePhoneRoomLighting(FVector HeldAt, float WorldSeconds, bool bForce)
{
    if (!Opening || !Phone->IsActive())
    {
        PhoneLampSurvey = {};
        return;
    }

    auto& Survey = PhoneLampSurvey;
    const bool bDocked = Phone->IsDocked();
    const auto& Dock = Phone->GetDockPose();
    // The outlet sits on the room boundary. Unity samples 30 cm into its accessible side.
    const FVector AtWorld = bDocked ? Dock.Point + Dock.Normal * 30. : HeldAt;
    const FIntPoint At = MapCell(GetActorTransform().InverseTransformPosition(AtWorld));
    const FIntPoint MapIdentity(Opening->Floor, LoadedSeed);
    const auto* Chunk = LoadedChunkSnapshot(At);
    const int32 RoomRevision = Chunk ? Chunk->revision : INDEX_NONE;
    const bool bLocationKindChanged = Survey.bDocked != bDocked || Survey.MapIdentity != MapIdentity;
    const auto StationLayout = Opening->StreamingStationLayout();
    const auto* Layout = StationLayout.GetPtrOrNull();
    const auto& Stairs = Opening->Reservation;

    bool bEnteredRoom = bLocationKindChanged;
    if (!Survey.Anchor || *Survey.Anchor != At || Survey.Revision != RoomRevision || bLocationKindChanged || bForce)
    {
        Survey.Anchor = At;
        Survey.Revision = RoomRevision;
        Survey.MapIdentity = MapIdentity;
        Survey.bDocked = bDocked;
        Survey.Cells.Reset();
        TOptional<FIntPoint> Room;
        if (Layout && Layout->InStation(Grid(At)))
        {
            const auto& Station = Layout->station;
            Room = FIntPoint(Station.x, Station.y);
            for (int32 Y = Station.y; Y < Station.y + Station.h; ++Y)
                for (int32 X = Station.x; X < Station.x + Station.w; ++X)
                    if (Layout->InStation({X, Y})) Survey.Cells.Emplace(X, Y);
        }
        else if (Chunk && !Stairs.IsReserved(Grid(At)) && !(Layout && Layout->InStrip(Grid(At))))
            if (auto Space = DescribeFrontRoomsPhoneSpace(*Chunk, At, Layout, &Stairs))
            {
                Room = Space->Id;
                Survey.Cells = MoveTemp(Space->Cells);
            }
        bEnteredRoom |= Survey.Room != Room;
        Survey.Room = Room;
    }

    // Recheck authored modes once per second of running world time, independent of immediate app and dock updates.
    Survey.SecondsToPoll -= FMath::Max(0.f, WorldSeconds);
    const bool bPoll = Survey.SecondsToPoll <= 0.f;
    if (bPoll) Survey.SecondsToPoll = 1.f;
    if (!bPoll && !bEnteredRoom && !bForce) return;

    TArray<EFrontRoomsPhoneRoomLamp, TInlineAllocator<64>> Lamps;
    for (const FIntPoint Cell : Survey.Cells)
    {
        if (Stairs.IsReserved(Grid(Cell)) || (Layout && Layout->InStrip(Grid(Cell)))) continue;
        const ModuleLamp Mode = PhoneLampModeAt(Cell);
        Lamps.Add(Mode == ModuleLamp::Off ? EFrontRoomsPhoneRoomLamp::Off :
            Mode == ModuleLamp::Dead ? EFrontRoomsPhoneRoomLamp::Dead : EFrontRoomsPhoneRoomLamp::Lit);
    }
    if (bDocked) Phone->SetDockRoomLamps(MakeArrayView(Lamps));
    else Phone->SetHeldRoomLamps(MakeArrayView(Lamps));
}

void AFrontRoomsProceduralWorld::TrackPhoneLocation(FVector Focus, float WorldSeconds)
{
    UpdatePhoneRoomLighting(Focus, WorldSeconds);
    if (!Opening || !Phone->IsActive()) return;
    const FIntPoint At = MapCell(GetActorTransform().InverseTransformPosition(Focus));
    const auto* Chunk = LoadedChunkSnapshot(At);
    if (!Chunk || (LastPhoneCell && *LastPhoneCell == At && LastPhoneRevision == Chunk->revision)) return;
    LastPhoneCell = At;
    LastPhoneRevision = Chunk->revision;

    const auto StationLayout = Opening->StreamingStationLayout();
    const auto* Layout = StationLayout.GetPtrOrNull();
    const auto& Stairs = Opening->Reservation;
    const auto PhoneRoom = DescribeFrontRoomsPhoneSpace(*Chunk, At, Layout, &Stairs);
    if (!PhoneRoom) return;
    const auto& Cells = PhoneRoom->Cells;
    const FIntPoint Room = PhoneRoom->Id;
    using roomMarkers::SpaceKind;
    FString Name;
    switch (PhoneRoom->Kind)
    {
    case SpaceKind::Station: Name = TEXT("SECURITY DESK"); break;
    case SpaceKind::Stair: Name = Stairs.IsStart(Grid(At)) ? TEXT("LANDING") : TEXT("STAIR A"); break;
    case SpaceKind::Hall: Name = Chunk->ownZone.theme == ZoneTheme::Office ? TEXT("CORRIDOR") : TEXT("HALL"); break;
    default: Name = Chunk->ownZone.theme == ZoneTheme::Office ? TEXT("OFFICE") : TEXT("ROOM"); break;
    }
    const int32 Floor = GetOpeningFloor();
    TArray<FFrontRoomsPhoneMapCell> Space;
    Space.Reserve(Cells.Num());
    for (const FIntPoint Cell : Cells) Space.Add(DescribePhoneMapCell(Cell, Room));
    const bool bContainsExitFront = Stairs.exit && Cells.Contains(Point(Stairs.exit->front));
    Phone->EnterMapRoom(Floor, Room, At, Space, MoveTemp(Name), bContainsExitFront);
    if (Layout && Layout->InStation(Grid(At))) Phone->AddMapMark(Floor, EFrontRoomsPhoneMapMark::Station, Room);
}
