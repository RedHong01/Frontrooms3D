// FrontRooms.Run.Preview [cells] puts a Run! corridor of 7, 9, 12 or 14 cells into the map at once and says where it stands, for pictures.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsProceduralRun.h"
#include "FrontRoomsProceduralWorld.h"

#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace FrontRoomsRunPreview
{
    namespace Run = frontrooms::migration::run_rooms;

    // An explicit instantiation may name private members, so the map's header stays as it is.
    template <typename Tag, typename Tag::Type Member>
    struct TReach { friend typename Tag::Type Reach(Tag) { return Member; } };

#define FRONTROOMS_REACH(Name, ...) \
    struct F##Name { using Type = __VA_ARGS__; friend Type Reach(F##Name); }; \
    template struct TReach<F##Name, &AFrontRoomsProceduralWorld::Name>;
    FRONTROOMS_REACH(bUseRunRooms, bool AFrontRoomsProceduralWorld::*)
    FRONTROOMS_REACH(RuntimeRunRooms, TSharedPtr<FFrontRoomsProceduralRun> AFrontRoomsProceduralWorld::*)
    FRONTROOMS_REACH(PrepareRunRooms, void (AFrontRoomsProceduralWorld::*)(bool))
    FRONTROOMS_REACH(LatchRunRoomFirstSend, void (AFrontRoomsProceduralWorld::*)(bool))
    FRONTROOMS_REACH(MeetRunZone, int32 (AFrontRoomsProceduralWorld::*)(frontrooms::migration::GridCoord, int32))
#undef FRONTROOMS_REACH

    static void Deal(AFrontRoomsProceduralWorld& Map, int32 Cells)
    {
        Map.*Reach(FbUseRunRooms{}) = true;
        (Map.*Reach(FPrepareRunRooms{}))(true);
        (Map.*Reach(FLatchRunRoomFirstSend{}))(true);
        auto& Rooms = *(Map.*Reach(FRuntimeRunRooms{}));
        // The first corridor of a game has seven cells, the later ones follow the tier.
        if (Cells != Run::FirstCells) Rooms.Deck.MarkMet();
        int32 Tier = 2;
        while (Tier < 5 && Rooms.Deck.Peek(Tier) != Cells) ++Tier;
        auto& Planner = Rooms.Floor->Planner;
        for (int32 Ring = 4; Ring < 40 && !Planner.Room(); ++Ring)
            for (int32 Y = -Ring; Y <= Ring && !Planner.Room(); ++Y)
                for (int32 X = -Ring; X <= Ring && !Planner.Room(); ++X)
                    if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) == Ring)
                        (Map.*Reach(FMeetRunZone{}))({X, Y}, Tier);
        const auto* Room = Planner.Room();
        if (!Room)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms Run! preview: no zone could take a corridor of %d cells."), Rooms.Deck.Peek(Tier));
            return;
        }
        const Run::PlainRoomFrame Frame(*Room);
        const auto At = [&](float Along)
        {
            const Run::AlarmPoint P = Frame.ToMap({0.f, 0.f, Along});
            return Map.GetActorTransform().TransformPosition(FVector(P.z, P.x, P.y) * 100.);
        };
        const FVector Entrance = At(0.f);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms Run! preview: %d cells, entrance %s, yaw %.0f."), int32(Room->cells.size()),
            *Entrance.ToCompactString(), (At(1.f) - Entrance).Rotation().Yaw);
    }

    static FAutoConsoleCommandWithWorldAndArgs Preview(TEXT("FrontRooms.Run.Preview"),
        TEXT("Puts a Run! corridor of 7, 9, 12 or 14 cells into the map and logs where it stands."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            for (TActorIterator<AFrontRoomsProceduralWorld> It(World); It; ++It)
                Deal(**It, Args.IsEmpty() ? 7 : FCString::Atoi(*Args[0]));
        }));
}

#endif
