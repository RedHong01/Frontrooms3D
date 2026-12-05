#include "FrontRoomsPhoneMapLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneKnownTrailTest, "FrontRooms.Phone.Map.KnownTrail",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneKnownTrailTest::RunTest(const FString& Parameters)
{
    const FIntPoint RoomA(0, 0), RoomB(2, 0);
    FFrontRoomsPhoneMapCell First;
    First.Cell = RoomA;
    First.Room = RoomA;
    First.East = EFrontRoomsPhoneMapEdge::Open;

    FFrontRoomsPhoneMapCell Threshold;
    Threshold.Cell = FIntPoint(1, 0);
    Threshold.Room = RoomA;
    Threshold.West = EFrontRoomsPhoneMapEdge::Open;
    Threshold.East = EFrontRoomsPhoneMapEdge::Door;

    FFrontRoomsPhoneMapCell Second;
    Second.Cell = RoomB;
    Second.Room = RoomB;
    Second.West = EFrontRoomsPhoneMapEdge::Door;

    FFrontRoomsPhoneRecords Records;
    const FFrontRoomsPhoneMapCell FirstRoom[] = { First, Threshold };
    const FFrontRoomsPhoneMapCell SecondRoom[] = { Second };
    Records.EnterMapRoom(1, RoomA, First.Cell, FirstRoom, TEXT("ROOM"));
    Records.EnterMapRoom(1, RoomA, Threshold.Cell, FirstRoom, TEXT("ROOM"));
    Records.EnterMapRoom(1, RoomB, Second.Cell, SecondRoom, TEXT("HALL"));
    const FFrontRoomsPhoneFloorRecord& Floor = *Records.Floor(1);
    TestEqual(TEXT("Walking inside one room does not add a trail entry"), Floor.Trail.Num(), 2);
    const auto Legs = FFrontRoomsPhoneMapLayout::TrailLegs(Floor);
    if (TestEqual(TEXT("Known door joins both room visits"), Legs.Num(), 1))
        TestTrue(TEXT("Trail stops at the real doorway"), Legs[0].Last().Equals(FVector2D(2.0, 0.5)));

    Second.West = EFrontRoomsPhoneMapEdge::Wall;
    Records.EnterMapRoom(1, RoomB, Second.Cell, MakeArrayView(&Second, 1), TEXT("HALL"));
    TestTrue(TEXT("A conflicting authoritative wall breaks the trail"), FFrontRoomsPhoneMapLayout::TrailLegs(Floor).IsEmpty());
    TestTrue(TEXT("Stamp toggles a known room"), Records.ToggleMapStamp(1, RoomA, EFrontRoomsPhoneMapStamp::Door));
    TestTrue(TEXT("First original stamp uses the Door bit"), Floor.Stamps.FindRef(RoomA) == 1);
    Records.ToggleMapStamp(1, RoomA, EFrontRoomsPhoneMapStamp::Door);
    TestFalse(TEXT("Same stamp removes its previous mark"), Floor.Stamps.Contains(RoomA));
    TestFalse(TEXT("Unknown rooms cannot receive a stamp"), Records.ToggleMapStamp(1, FIntPoint(99, 99), EFrontRoomsPhoneMapStamp::Key));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhonePlanEvidenceTest, "FrontRooms.Phone.Map.PlanEvidence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhonePlanEvidenceTest::RunTest(const FString& Parameters)
{
    const FIntPoint Room(0, 0);
    FFrontRoomsPhoneMapCell Printed;
    Printed.Cell = FIntPoint(1, 0);
    Printed.Room = Room;
    Printed.West = EFrontRoomsPhoneMapEdge::Wall;
    FFrontRoomsPhoneMapCell Walked = Printed;
    Walked.West = EFrontRoomsPhoneMapEdge::Open;
    FFrontRoomsPhoneMapCell Occupied;
    Occupied.Room = Room;

    FFrontRoomsPhoneRecords Records;
    const FFrontRoomsPhoneMapCell OriginalRoom[] = { Occupied, Walked };
    Records.EnterMapRoom(1, Room, Occupied.Cell, OriginalRoom, TEXT("ROOM"));
    FFrontRoomsPhoneMapPlan Plan;
    Plan.Cells.Add(Printed);
    Plan.Route = { Occupied.Cell, Printed.Cell };
    Plan.YouAreHere = Occupied.Cell;
    Plan.bRouteContinues = true;
    Records.StoreMapPlan(MoveTemp(Plan));

    const FFrontRoomsPhoneFloorRecord& Floor = *Records.Floor(1);
    TestTrue(TEXT("Printed geometry never overrides walked geometry"), Floor.Cells.FindChecked(Printed.Cell) == Walked);
    Records.EnterMapRoom(1, Room, Occupied.Cell, MakeArrayView(&Occupied, 1), TEXT("ROOM"));
    TestTrue(TEXT("A cell removed from a real room falls back to the printed evidence"), Floor.Cells.FindChecked(Printed.Cell) == Printed);
    TestFalse(TEXT("Relinquished cell is no longer walked"), Floor.WalkedCells.Contains(Printed.Cell));
    FFrontRoomsPhoneMapPlan Schematic;
    Schematic.Stairs.Add(FIntPoint(-1, 0));
    Records.StoreMapPlan(MoveTemp(Schematic));
    TestTrue(TEXT("A schematic without a route keeps the earlier route"), Floor.Route.Num() == 2 && Floor.bRouteContinues);

    const auto Layout = FFrontRoomsPhoneMapLayout::Make(Floor, 28, 1, true, {});
    const FIntPoint Boundary = Layout.At(FVector2D(1.0, 1.0));
    TestTrue(TEXT("A shared wall dot belongs to the cell right of and below it"), Layout.CellAt(Boundary) == Printed.Cell);
    return true;
}

#endif
