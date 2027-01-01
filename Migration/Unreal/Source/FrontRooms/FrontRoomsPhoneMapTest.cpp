#include "FrontRoomsPhoneMapLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/StringConv.h"
#include "FrontRoomsPhonePlanText.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

namespace
{
    namespace Map = frontrooms::migration::phone_map;

    /** Where the walk so far shows on the glass: the dots it alone sets, in cells of this map. */
    TArray<FVector2D> TrailOnGlass(const FFrontRoomsPhoneFloorRecord& Record)
    {
        const frontrooms::migration::CellRect Glass{0, 28, Map::Width, 120};
        auto Floor = FrontRoomsPhoneMap::Read(Record);
        Map::Dots With, Without;
        Map::Look Look;
        Look.here = false;
        const auto Drawn = Map::Draw(With, Floor, Glass, Look, {});
        Floor.trail.clear();
        Map::Draw(Without, Floor, Glass, Look, {});
        TArray<FVector2D> Trail;
        for (int32 Y = 0; Y < Map::Height; ++Y)
            for (int32 X = 0; X < Map::Width; ++X)
                if (With.At(X, Y) != Without.At(X, Y))   // It runs two dots right of and below the middle of its way.
                    Trail.Add(FVector2D(X - 2 - Drawn.view->originX, Drawn.view->originY - (Y - 2)) / Drawn.view->cell);
        return Trail;
    }
}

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
    const auto Trail = TrailOnGlass(Floor);
    if (TestTrue(TEXT("Known door joins both room visits"), !Trail.IsEmpty()))
    {
        double East = 0.;
        for (const FVector2D At : Trail) East = FMath::Max(East, At.X);
        TestEqual(TEXT("Trail stops at the real doorway"), East, 2., 1. / 8.);
    }

    Second.West = EFrontRoomsPhoneMapEdge::Wall;
    Records.EnterMapRoom(1, RoomB, Second.Cell, MakeArrayView(&Second, 1), TEXT("HALL"));
    TestTrue(TEXT("A conflicting authoritative wall breaks the trail"), TrailOnGlass(Floor).IsEmpty());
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

    const auto View = Map::Stand(FrontRoomsPhoneMap::Read(Floor), {0, 28, Map::Width, 120}, {});
    if (!TestTrue(TEXT("The known cells stand on the glass"), View.has_value())) return false;
    const auto Beyond = View->CellAt(View->originX + View->cell, View->originY - View->cell);
    TestTrue(TEXT("A shared wall dot belongs to the cell right of and below it"), FIntPoint(Beyond.x, Beyond.y) == Printed.Cell);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneLocalizedPlanTest, "FrontRooms.Phone.Records.LocalizedPlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneLocalizedPlanTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("The in-memory settings cache is available"), GConfig)) return false;
    constexpr const TCHAR* Section = TEXT("FrontRooms");
    constexpr const TCHAR* Key = TEXT("Language");
    FString PreviousLanguage;
    const bool bHadLanguage = GConfig->GetString(Section, Key, PreviousLanguage, GGameUserSettingsIni);
    const auto* PreviousConfig = GConfig->FindConfigFile(GGameUserSettingsIni);
    const bool bWasDirty = PreviousConfig && PreviousConfig->Dirty;
    ON_SCOPE_EXIT
    {
        if (bHadLanguage) GConfig->SetString(Section, Key, *PreviousLanguage, GGameUserSettingsIni);
        else GConfig->RemoveKey(Section, Key, GGameUserSettingsIni);
        if (auto* File = GConfig->FindConfigFile(GGameUserSettingsIni)) File->Dirty = bWasDirty;
    };
    GConfig->SetString(Section, Key, TEXT("zh-Hans"), GGameUserSettingsIni);
    if (!TestEqual(TEXT("The fixture uses Simplified Chinese"), FrontRoomsPhoneText::Language(), FString(TEXT("zh-Hans"))))
        return false;

    // Original Unity station transcripts at c6fbf18f after DocumentBody strips heads and glow markup.
    struct FCase
    {
        bool bLocked;
        const TCHAR* BodyHash;
        const TCHAR* Note;
        const TCHAR* CappedNote;
        const TCHAR* Condition;
    };
    const FCase Cases[] = {
        {true, TEXT("D720964AA6A292F4BD15F9E670197777D16B404A"),
            TEXT("第 0 层 · 楼梯门已上锁。钥匙在保安台。"), TEXT("第 B10+ 层 · 楼梯门已上锁。钥匙在保安台。"), TEXT("key:stair:1")},
        {false, TEXT("2FA73BEB0232104D5FB8D91512BE477E8AABB002"),
            TEXT("第 0 层 · 走楼梯撤离，下一层。"), TEXT("第 B10+ 层 · 走楼梯撤离，下一层。"), TEXT("stairdoor:1")}
    };
    const FIntPoint Room(5, -3);
    const FIntPoint Route[] = {Room, Room + FIntPoint(1, 0)};
    FFrontRoomsPhoneMapCell Cell;
    Cell.Cell = Cell.Room = Room;

    for (const FCase& Case : Cases)
    {
        FFrontRoomsPhoneRecords Records;
        Records.EnterMapRoom(1, Room, Room, MakeArrayView(&Cell, 1), TEXT("SECURITY DESK"));
        Records.StoreStationPlan(1, Case.bLocked, MakeArrayView(&Cell, 1), Route, Room, false);
        Records.FileStationPlan(1, Case.bLocked);
        const auto* Document = Records.FindDocument(TEXT("plan:1:station"));
        if (!TestNotNull(TEXT("Station filing uses the original document ID"), Document)) return false;
        TestTrue(TEXT("Filing retains the actual floor and room on the plan"),
            Document->bPlan && Document->Floor == 1 && Document->SourceRoom == Room &&
            Document->RoomName == TEXT("SECURITY DESK"));
        TestEqual(TEXT("The filing uses the authored title"), Document->Title, FString(TEXT("疏散平面图 · 第 0 层")));
        TestEqual(TEXT("The note uses the authored instruction without its number"), Document->Note, FString(Case.Note));
        const FTCHARToUTF8 Body(*Document->Body);
        uint8 Hash[20];
        FSHA1::HashBuffer(Body.Get(), Body.Length(), Hash);
        TestEqual(TEXT("The complete filed body matches Unity's transcript"), BytesToHex(Hash, UE_ARRAY_COUNT(Hash)), FString(Case.BodyHash));
        TestEqual(TEXT("The original state-specific note condition remains"), Document->NoteUse, FName(Case.Condition));
        TestFalse(TEXT("The note remains unstruck before its condition happens"), Records.IsNoteUsed(*Document));
        Records.Happened(FName(Case.Condition));
        TestTrue(TEXT("The original condition strikes the note"), Records.IsNoteUsed(*Document));

        const auto* Map = Records.Floor(1);
        const FFrontRoomsPhoneMapMark StationMark{EFrontRoomsPhoneMapMark::Station, Room};
        TestTrue(TEXT("Filing preserves the stored route and station marker"),
            Map && Map->bHasPlan && Map->bRouteContinues && Map->YouAreHere == Room && Map->Route.Num() == 2 &&
            Map->Route[0] == Route[0] && Map->Route[1] == Route[1] && Map->Marks.Num() == 1 && Map->Marks[0] == StationMark);
        TestEqual(TEXT("Lost-help uses the authored capped floor and current instruction"),
            FrontRoomsPhonePlanText::NoteFor(TEXT("LEVEL B10+"), Case.bLocked, TEXT("zh-Hans")), FString(Case.CappedNote));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneSpotRowsTest, "FrontRooms.Phone.Map.SpotMarkRows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneSpotRowsTest::RunTest(const FString&)
{
    // Three marks at one cell, in the order they were made. Each picture is a solid block of a size of its own.
    const FIntPoint Cell(-2, 1);
    FFrontRoomsPhoneFloorRecord Record;
    Record.Marks = {{EFrontRoomsPhoneMapMark::Exit, Cell},
        {EFrontRoomsPhoneMapMark::LockedDoor, Cell},
        {EFrontRoomsPhoneMapMark::Exit, Cell},
        {EFrontRoomsPhoneMapMark::StairDoor, Cell}};
    using enum EFrontRoomsPhoneMapEdge;
    for (const int32 X : {-3, -2, -1}) Record.PutCell({{X, 1}, {X, 1}, Open, Open, Open, Open});
    Map::Icons Icons;
    Icons.marks = {{{5, 7, {31, 31, 31, 31, 31, 31, 31}}, {7, 5, {127, 127, 127, 127, 127}}, {5, 5, {31, 31, 31, 31, 31}}}};
    Map::Look Look;
    Look.cell = 11;
    Map::Dots Dots;
    FIntPoint Middle = FIntPoint::ZeroValue;
    const auto Draw = [&]
    {
        Dots = {};
        const auto Drawn = Map::Draw(Dots, FrontRoomsPhoneMap::Read(Record), {0, 28, Map::Width, 120}, Look, Icons);
        Middle = {FMath::FloorToInt32(Drawn.view->originX + (Cell.X + .5) * 11), FMath::FloorToInt32(Drawn.view->originY - (Cell.Y + .5) * 11)};
    };
    // The inked columns of a dot row, left of or right of the cell's middle, as pairs of first and last.
    const auto Runs = [&](int32 Row)
    {
        TArray<FIntPoint> Found;
        for (int32 X = 0; X < Map::Width; ++X)
            if (Dots.At(X, Middle.Y + Row) != Map::Clear)
            {
                if (Found.IsEmpty() || Found.Last().Y != X - Middle.X - 1) Found.Add({X - Middle.X, X - Middle.X});
                else Found.Last().Y = X - Middle.X;
            }
        return Found;
    };
    Draw();
    TestTrue(TEXT("One of each mark stands in a row round the cell's middle, in the order they were made, three dots apart"),
        Runs(0) == TArray<FIntPoint>{{-11, -5}, {-1, 3}, {7, 11}});
    TestTrue(TEXT("Only the tallest of them reaches three dots above the middle"), Runs(-3) == TArray<FIntPoint>{{-1, 3}});

    // The plan's own pictures are left blank here: what counts is that they take the marks' places.
    Record.Exits.Add(Cell + FIntPoint(0, 1));
    Record.Stairs.Add(Cell);
    Icons.marks[int32(Map::Mark::StairDoor)] = {};
    Icons.marks[int32(Map::Mark::Exit)] = {};
    Draw();
    TestTrue(TEXT("A nearby plan glyph covers that observation while the lock remains independently visible"),
        Runs(0) == TArray<FIntPoint>{{-2, 2}});
    return !HasAnyErrors();
}

#endif
