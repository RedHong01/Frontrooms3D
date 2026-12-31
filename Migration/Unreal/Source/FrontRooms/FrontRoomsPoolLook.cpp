#include "FrontRoomsPoolLook.h"

#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsRoomAmbient.h"

#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

namespace
{
    using FrontRoomsGrade::EZone;
    using frontrooms::migration::ZoneTheme;

    constexpr double BelowFloor = 3., AboveCeiling = .2, StandardCeiling = 2.9, TallCeiling = 5.4;
    constexpr double Cell = frontrooms::migration::pool::CellMeters;
    constexpr int32 Side = frontrooms::migration::MapConstants::ChunkCells;
    const FName PoolLookTag(TEXT("FrontRooms.PoolLook"));

    TAutoConsoleVariable<bool> RoomLooks(TEXT("FrontRooms.Pool.RoomLooks"), true,
        TEXT("Off shows the display pools' own grade instead of the looks of their rooms."),
        FConsoleVariableDelegate::CreateLambda([](IConsoleVariable* Variable)
        {
            for (TObjectIterator<UFrontRoomsGradeVolume> It; It; ++It)
                if (It->IsRegistered() && It->ComponentHasTag(PoolLookTag)) It->SetVisibility(Variable->GetBool());
        }));

    // Where two looks blend, the deeper zone lies on top.
    float Priority(EZone Zone)
    {
        switch (Zone)
        {
        case EZone::PoolHall: return 1.05f;
        case EZone::PoolLevel: return 1.1f;
        case EZone::PoolDark: return 1.15f;
        default: return 1.f;
        }
    }

    UFrontRoomsGradeVolume* Box(AActor& Owner, USceneComponent& Parent, EZone Zone, const FrontRoomsPoolLook::FRoom& Room, bool bDisplay)
    {
        const FBox Extent(FVector(Room.Z0, Room.X0, Room.Floor - BelowFloor) * 100., FVector(Room.Z1, Room.X1, Room.Ceiling + AboveCeiling) * 100.);
        auto* Volume = UFrontRoomsGradeVolume::Attach(Owner, Parent, TEXT("PoolLook"), Zone, FTransform(Extent.GetCenter()), Extent.GetExtent(),
            250.f, Priority(Zone));
        Volume->ComponentTags.Add(PoolLookTag);
        Volume->SetVisibility(FrontRoomsPoolLook::RoomLooksOn());
        FrontRoomsRoomAmbient::AddRoom(*Volume, Zone, bDisplay);
        return Volume;
    }

    const FrontRoomsPoolRoute::FRoom* RoomAt(const FrontRoomsPoolRoute::FPlan& Plan, FIntPoint At)
    {
        const auto* Found = Plan.FindCell(At);
        return Found ? Plan.FindRoom(Found->Room) : nullptr;
    }

    // The source counts the empty cells between the pool rooms as the level's, so its look reaches round the rooms beside them.
    // In the maze before the entrance Office cells have their grade, except round the arrival.
    TOptional<EZone> LookOf(const FrontRoomsPoolRoute::FPlan& Plan, FIntPoint At)
    {
        if (Plan.Exit && Plan.Exit->Area.Contains(At)) return {};
        if (const auto* Outside = Plan.FindOutsideCell(At))
        {
            const FIntPoint Away = At - Plan.ArrivalCell;
            const bool bByArrival = FMath::Max(FMath::Abs(Away.X), FMath::Abs(Away.Y)) <= 1;
            return Outside->Theme == ZoneTheme::Office && !bByArrival ? EZone::Office : TOptional<EZone>();
        }
        const auto* Room = RoomAt(Plan, At);
        if (!Room) return EZone::PoolLevel;
        switch (Room->Theme)
        {
        case ZoneTheme::PoolClub: return Room->CeilingY < TallCeiling ? EZone::PoolClub : EZone::PoolHall;
        case ZoneTheme::PoolLevel: return EZone::PoolLevel;
        case ZoneTheme::PoolDark: return EZone::PoolDark;
        default: return {};
        }
    }
}

bool FrontRoomsPoolLook::RoomLooksOn()
{
    return RoomLooks.GetValueOnGameThread();
}

UFrontRoomsGradeVolume* FrontRoomsPoolLook::Hang(AActor& Owner, USceneComponent& Parent, EZone Zone, const FRoom& Room)
{
    return Box(Owner, Parent, Zone, Room, true);
}

void FrontRoomsPoolLook::HangRoute(AActor& Owner, USceneComponent& Parent, const FrontRoomsPoolRoute::FPlan& Plan)
{
    TArray<UFrontRoomsGradeVolume*> Old;
    Owner.GetComponents(Old);
    for (auto* Volume : Old) UFrontRoomsGradeVolume::Remove(Volume);

    TArray<FIntPoint> Chunks;
    const auto Cover = [&Chunks](FIntPoint At) { Chunks.AddUnique({FMath::FloorToInt32(double(At.X) / Side), FMath::FloorToInt32(double(At.Y) / Side)}); };
    for (const auto& At : Plan.Cells) Cover(At.Coord);
    for (const auto& At : Plan.OutsideCells) Cover(At.Coord);

    // One box for each rectangle of cells with the same look. As in the source none crosses into the next chunk: outside two
    // boxes their looks add up, so the cut shows in how far they blend.
    for (const FIntPoint Chunk : Chunks)
    {
        const FIntPoint Origin = Chunk * Side;
        TOptional<EZone> Looks[Side][Side];
        for (int32 Y = 0; Y < Side; ++Y)
            for (int32 X = 0; X < Side; ++X) Looks[Y][X] = LookOf(Plan, Origin + FIntPoint(X, Y));

        for (int32 Y = 0; Y < Side; ++Y)
            for (int32 X = 0; X < Side; ++X)
            {
                const auto Zone = Looks[Y][X];
                if (!Zone) continue;
                const auto RowIsSame = [&](int32 Row, int32 East)
                {
                    for (int32 At = X; At < East; ++At) if (Looks[Row][At] != Zone) return false;
                    return true;
                };
                FIntPoint To(X + 1, Y + 1);
                while (To.X < Side && Looks[Y][To.X] == Zone) ++To.X;
                while (To.Y < Side && RowIsSame(To.Y, To.X)) ++To.Y;
                for (int32 Row = Y; Row < To.Y; ++Row)
                    for (int32 At = X; At < To.X; ++At) Looks[Row][At].Reset();

                const FIntPoint From = Origin + FIntPoint(X, Y);
                To += Origin;
                if (*Zone != EZone::Office)
                {
                    Box(Owner, Parent, *Zone, {From.X * Cell, From.Y * Cell, To.X * Cell, To.Y * Cell, 0., TallCeiling}, false);
                    continue;
                }
                const FBox Extent(FVector(From.Y * Cell, From.X * Cell, 0.) * 100., FVector(To.Y * Cell, To.X * Cell, StandardCeiling) * 100.);
                UFrontRoomsGradeVolume::Attach(Owner, Parent, TEXT("OfficeGrade"), *Zone, FTransform(Extent.GetCenter()), Extent.GetExtent(),
                    250.f, Priority(*Zone));
            }
    }
}

EZone FrontRoomsPoolLook::OwnLook(const FrontRoomsPoolRoute::FPlan& Plan, const FVector& Feet)
{
    const FIntPoint At(FMath::FloorToInt32(Feet.Y / (Cell * 100.)), FMath::FloorToInt32(Feet.X / (Cell * 100.)));
    const auto* Room = RoomAt(Plan, At);
    switch (Room ? Room->Theme : At == Plan.ExitCell ? ZoneTheme::PoolLevel : ZoneTheme::Level0)
    {
    case ZoneTheme::PoolClub:
    case ZoneTheme::PoolLevel: return EZone::DisplayPool;
    case ZoneTheme::PoolDark: return EZone::DisplayPoolDark;
    default: return EZone::Level0;
    }
}
